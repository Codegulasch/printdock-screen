#include "gview.h"
#include <errno.h>
#include <math.h>
#include <pthread.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/resource.h>
#include <sys/stat.h>
#include <sys/syscall.h>
#include <time.h>
#include <unistd.h>
#include "cJSON.h"
#include "http.h"
#include "moonraker.h"
#include "state.h"

#define LAYER_MAX_BYTES (32u << 20)
#define BG 0xF5F6F4u
#define GRID 0xDDE0DBu

// ---------------------------------------------------------------- G-Code lesen
enum { T_OTHER, T_OUTER, T_WALL, T_INFILL, T_SOLID, T_SUPPORT, T_TOWER, T_CUSTOM };

typedef struct {
  double x, y, z, e;
  bool rel_xy, rel_e;
  uint8_t tool, type;
} pst_t;

typedef struct {
  long off;      // Anfang im G-Code
  int number;
  float z;
  int16_t rest;  // Minuten bis zum Ende laut Slicer (M73 R), -1 unbekannt
  uint8_t main;  // Filament mit dem meisten Material in dieser Schicht
  pst_t st;      // Zustand am Anfang
} layer_t;

typedef struct {
  float x0, y0, x1, y1;
  uint32_t end;  // Dateiposition hinter der Zeile, ab Schichtanfang
  uint8_t tool, type;
} seg_t;

static struct {
  char path[160];          // relativ
  time_t mtime;
  long size;
  layer_t *l;
  int n, cap;
  float bx0, by0, bx1, by1; // Bauteile ohne Startcode
  float sx0, sy0, sx1, sy1; // nur das Teil, ohne Turm und Rand
  uint32_t color[16];
  int ncolor;
} F;

static struct {
  int idx;                 // geladene Schicht, -1 keine
  seg_t *s;
  int n, cap;
} L = { .idx = -1 };

static pthread_mutex_t lk = PTHREAD_MUTEX_INITIALIZER;
static pthread_cond_t cv = PTHREAD_COND_INITIALIZER;
static bool started;
// Wünsche der Oberfläche (unter lk)
static struct {
  char path[160];
  uint32_t gen;            // steigt mit gv_open/gv_close
  bool open, live, dirty, mesh;
  int idx;
  bool zoom;
  float zx, zy;            // Mitte der Lupe in mm
} R;
static struct {            // Wunsch der Startseite
  char path[160];
  int number;
  bool fertig, dirty, ruhe, dunkel;
  int waerme;
  uint32_t gen;            // steigt mit jeder neuen Datei
} Z;
static gv_info_t I;        // unter lk
static int *nums;          // Schichtnummern für die Oberfläche (unter lk)
static int nnums;
static struct { int number, rest; } *zeiten; // für sz_minuten (unter lk)
static int nzeiten;
static struct { float cx, cy, sc; } V = { GV_BED / 2, GV_BED / 2, GV_PX / GV_BED }; // Ausschnitt (unter lk geschrieben)
static uint32_t pub[GV_PX * GV_PX]; // unter lk
static uint32_t img[GV_PX * GV_PX]; // nur im Thread
static bool mesh_new;
static mesh_t mesh_pub;
static int sim_no = -1;
static float sim_pos;

static double fnum(const char **pp) { // schneller als strtod, reicht für G-Code
  const char *p = *pp;
  bool neg = false;
  if (*p == '-') neg = true, p++;
  else if (*p == '+') p++;
  double v = 0;
  while (*p >= '0' && *p <= '9') v = v * 10 + (*p++ - '0');
  if (*p == '.') {
    double f = 0.1;
    for (p++; *p >= '0' && *p <= '9'; f *= 0.1) v += (*p++ - '0') * f;
  }
  *pp = p;
  return neg ? -v : v;
}

static uint8_t type_of(const char *s) {
  if (!strncasecmp(s, "Outer", 5) || !strncasecmp(s, "External", 8)) return T_OUTER;
  if (!strncasecmp(s, "Inner", 5) || !strncasecmp(s, "Perimeter", 9) || !strncasecmp(s, "Overhang", 8)) return T_WALL;
  if (!strncasecmp(s, "Sparse", 6) || !strncasecmp(s, "Gap", 3)) return T_INFILL;
  if (!strncasecmp(s, "Support", 7)) return T_SUPPORT;
  if (!strncasecmp(s, "Skirt", 5) || !strncasecmp(s, "Brim", 4) || !strncasecmp(s, "Prime", 5) || !strncasecmp(s, "Wipe", 4)) return T_TOWER;
  if (!strncasecmp(s, "Custom", 6)) return T_CUSTOM;
  return T_SOLID;
}

typedef void (*emit_t)(const pst_t *from, double x, double y);

// Eine Zeile verarbeiten (nullterminiert); emit bekommt jede Strecke, auf der Material kommt
static void gline(pst_t *s, const char *p, emit_t emit) {
  while (*p == ' ' || *p == '\t') p++;
  if (*p == 'G' && (p[1] >= '0' && p[1] <= '3') && (p[2] == ' ' || p[2] == 0)) {
    int g = p[1] - '0';
    double x = s->x, y = s->y, z = s->z, e = 0, ci = 0, cj = 0;
    bool he = false;
    p += 2;
    while (*p && *p != ';') {
      char c = *p++;
      if (c == ' ') continue;
      if (c < 'A' || c > 'Z') continue;
      double v = fnum(&p);
      if (c == 'X') x = s->rel_xy ? s->x + v : v;
      else if (c == 'Y') y = s->rel_xy ? s->y + v : v;
      else if (c == 'Z') z = s->rel_xy ? s->z + v : v;
      else if (c == 'E') e = v, he = true;
      else if (c == 'I') ci = v;
      else if (c == 'J') cj = v;
    }
    double de = he ? (s->rel_e ? e : e - s->e) : 0;
    if (he) s->e = s->rel_e ? s->e + e : e;
    s->z = z;
    if (de > 0 && (fabs(x - s->x) > 1e-4 || fabs(y - s->y) > 1e-4 || g >= 2)) {
      if (g >= 2 && (ci != 0 || cj != 0)) { // Bogen in kurze Strecken teilen
        double cx = s->x + ci, cy = s->y + cj, r = hypot(ci, cj);
        double a0 = atan2(s->y - cy, s->x - cx), a1 = atan2(y - cy, x - cx), da = a1 - a0;
        if (g == 2 && da >= -1e-9) da -= 2 * M_PI;
        if (g == 3 && da <= 1e-9) da += 2 * M_PI;
        int n = (int)ceil(fabs(da) * r / 0.8);
        n = n < 2 ? 2 : n > 256 ? 256 : n;
        for (int i = 1; i <= n; i++) {
          double a = a0 + da * i / n, nx = i == n ? x : cx + r * cos(a), ny = i == n ? y : cy + r * sin(a);
          emit(s, nx, ny);
          s->x = nx, s->y = ny;
        }
      } else emit(s, x, y);
    }
    s->x = x, s->y = y;
    return;
  }
  if (*p == ';') {
    if (!strncmp(p, ";TYPE:", 6)) s->type = type_of(p + 6);
    return;
  }
  if (*p == 'T' && p[1] >= '0' && p[1] <= '9') {
    int t = atoi(p + 1);
    if (t >= 0 && t < 16) s->tool = (uint8_t)t;
    return;
  }
  if (*p == 'M' && p[1] == '8' && (p[2] == '2' || p[2] == '3') && (p[3] < '0' || p[3] > '9')) s->rel_e = p[2] == '3';
  else if (*p == 'G' && p[1] == '9') {
    if (p[2] == '0' && (p[3] < '0' || p[3] > '9')) s->rel_xy = false;
    else if (p[2] == '1' && (p[3] < '0' || p[3] > '9')) s->rel_xy = true;
    else if (p[2] == '2' && (p[3] == ' ' || p[3] == 0)) {
      const char *q = strchr(p, 'E');
      if (q) q++, s->e = fnum(&q);
      else if (!p[3]) s->e = 0;
    }
  }
}

static bool sz_laeuft;      // der Thread arbeitet gerade für das räumliche Bild (nur im Thread)
static bool cancelled(uint32_t gen) {
  pthread_mutex_lock(&lk);
  bool r = sz_laeuft ? R.open || Z.gen != gen : R.gen != gen || !R.open;
  pthread_mutex_unlock(&lk);
  return r;
}

static bool full_path(const char *rel, char *out, size_t n) {
  static char root[200];
  const char *env = getenv("PDS_GCODES");
  if (env) snprintf(root, sizeof root, "%s", env);
  if (!root[0]) { // Moonraker fragen, wo die Dateien liegen
    char url[200];
    snprintf(url, sizeof url, "%s/server/files/roots", mr_base());
    http_res_t r = http_request("GET", url, NULL, NULL, 4000);
    cJSON *o = r.status == 200 ? cJSON_Parse(r.body) : NULL, *it;
    http_free(&r);
    cJSON_ArrayForEach(it, cJSON_GetObjectItem(o, "result")) {
      cJSON *nm = cJSON_GetObjectItem(it, "name"), *p = cJSON_GetObjectItem(it, "path");
      if (cJSON_IsString(nm) && cJSON_IsString(p) && !strcmp(nm->valuestring, "gcodes")) snprintf(root, sizeof root, "%s", p->valuestring);
    }
    cJSON_Delete(o);
  }
  snprintf(out, n, "%s/%s", root[0] ? root : "/home/lava/printer_data/gcodes", rel);
  return true;
}

static int m73 = -1; // letzte Restzeit aus M73
static layer_t *cur_l; // Schicht, die der Leser gerade füllt
static float len_t[16]; // Weg je Filament in cur_l
static uint16_t raster[SZ_RASTER * SZ_RASTER];      // zur Datei in F, nur im Thread
static uint16_t raster_pub[SZ_RASTER * SZ_RASTER];  // zum Bild der Startseite, unter lk
static void raster_strecke(double x0, double y0, double x1, double y1, double z) {
  uint16_t h = (uint16_t)(z <= 0 ? 0 : z > 6000 ? 60000 : z * 10 + 0.5);
  int n = (int)(hypot(x1 - x0, y1 - y0) / (SZ_FELD / 2)) + 1;
  for (int i = 0; i <= n; i++) {
    int cx = (int)floor((x0 + (x1 - x0) * i / n) / SZ_FELD), cy = (int)floor((y0 + (y1 - y0) * i / n) / SZ_FELD);
    if (cx < 0 || cy < 0 || cx >= SZ_RASTER || cy >= SZ_RASTER) continue;
    uint16_t *r = &raster[cy * SZ_RASTER + cx];
    if (h > *r) *r = h;
  }
}
static void emit_index(const pst_t *s, double x, double y) {
  if (!cur_l || s->type == T_CUSTOM) return;
  if (cur_l->z < 0) cur_l->z = (float)s->z;
  raster_strecke(s->x, s->y, x, y, s->z);
  float ax = (float)fmin(s->x, x), bx = (float)fmax(s->x, x), ay = (float)fmin(s->y, y), by = (float)fmax(s->y, y);
  if (ax < F.bx0) F.bx0 = ax;
  if (ay < F.by0) F.by0 = ay;
  if (bx > F.bx1) F.bx1 = bx;
  if (by > F.by1) F.by1 = by;
  if (s->type == T_TOWER) return;
  if (ax < F.sx0) F.sx0 = ax;
  if (ay < F.sy0) F.sy0 = ay;
  if (bx > F.sx1) F.sx1 = bx;
  if (by > F.sy1) F.sy1 = by;
  int t = s->tool & 15;
  len_t[t] += (float)(bx - ax + by - ay);
  if (len_t[t] >= len_t[cur_l->main]) cur_l->main = (uint8_t)t;
}
static void add_layer(long off, int number, const pst_t *st) {
  if (F.n == F.cap) {
    int cap = F.cap ? F.cap * 2 : 512;
    layer_t *q = realloc(F.l, (size_t)cap * sizeof *q);
    if (!q) return;
    F.l = q;
    F.cap = cap;
  }
  F.l[F.n] = (layer_t){ .off = off, .number = number, .z = -1, .rest = (int16_t)m73, .main = st->tool & 15, .st = *st };
  memset(len_t, 0, sizeof len_t);
  cur_l = &F.l[F.n++];
}
static void read_colors(const char *p) {
  F.ncolor = 0;
  while ((p = strchr(p, '#')) && F.ncolor < 16) {
    F.color[F.ncolor++] = (uint32_t)strtoul(p + 1, NULL, 16) & 0xFFFFFF;
    p++;
  }
}

static void set_err(const char *m) {
  pthread_mutex_lock(&lk);
  I.state = -1;
  snprintf(I.err, sizeof I.err, "%s", m);
  pthread_mutex_unlock(&lk);
}

// Ganze Datei einmal durchgehen: Schichtgrenzen, Zustand, Farben, Ausdehnung
static bool index_file(const char *rel, uint32_t gen) {
  char path[420];
  full_path(rel, path, sizeof path);
  struct stat sb;
  FILE *f = fopen(path, "rb");
  if (!f || fstat(fileno(f), &sb)) {
    if (f) fclose(f);
    set_err("Die Datei lässt sich auf dem Drucker nicht öffnen.");
    return false;
  }
  if (F.n && !strcmp(F.path, rel) && F.mtime == sb.st_mtime && F.size == sb.st_size) {
    fclose(f);
    return true;
  }
  snprintf(F.path, sizeof F.path, "%s", rel);
  F.mtime = sb.st_mtime;
  F.size = sb.st_size;
  F.n = 0;
  F.ncolor = 0;
  F.bx0 = F.by0 = 1e9f;
  F.bx1 = F.by1 = F.sx1 = F.sy1 = -1e9f;
  F.sx0 = F.sy0 = 1e9f;
  memset(raster, 0, sizeof raster);
  L.idx = -1;
  cur_l = NULL;
  m73 = -1;
  static char buf[1 << 18];
  size_t have = 0;
  long base = 0;          // Dateiposition von buf[0]
  long change = -1;       // letztes ;LAYER_CHANGE
  float zc = -1;          // Höhe aus „;Z:“ danach
  pst_t at_change = { 0 }, st = { 0 };
  bool macro = false;     // Schichtnummern kommen über SET_PRINT_STATS_INFO
  int count = 0, tick = 0;
  bool ok = true;
  for (;;) {
    size_t got = fread(buf + have, 1, sizeof buf - 1 - have, f);
    have += got;
    if (!have) break;
    bool eof = got == 0;
    char *p = buf, *end = buf + have;
    while (p < end) {
      char *nl = memchr(p, '\n', (size_t)(end - p));
      if (!nl) {
        if (!eof && p > buf) break;       // Rest der Zeile kommt mit dem nächsten Block
        if (!eof && have < sizeof buf - 1) break;
        nl = end;
      }
      *nl = 0;
      long off = base + (p - buf);
      if (*p == ';') {
        if (!strncmp(p, ";LAYER_CHANGE", 13)) {
          change = off;
          zc = -1;
          at_change = st;
          count++;
          if (!macro) add_layer(off, count, &st);
        } else if (!strncmp(p, ";Z:", 3)) {
          const char *q = p + 3;
          zc = (float)fnum(&q);
          if (!macro && cur_l) cur_l->z = zc;
        } else if (!strncmp(p, "; filament_colour =", 19) || (!F.ncolor && !strncmp(p, "; extruder_colour =", 19))) read_colors(p);
      } else if (*p == 'M' && !strncmp(p, "M73 ", 4)) {
        const char *q = strstr(p, " R");
        if (q) m73 = atoi(q + 2);
        if (cur_l && cur_l->rest < 0) cur_l->rest = (int16_t)(m73 > 32000 ? 32000 : m73);
      } else if (*p == 'S') {
        const char *q = !strncmp(p, "SET_PRINT_STATS_INFO", 20) ? strstr(p, "CURRENT_LAYER=") : NULL;
        if (q) {
          int no = atoi(q + 14);
          if (!macro) macro = true, F.n = 0, cur_l = NULL;
          if (!F.n || F.l[F.n - 1].number != no) {
            // die Schicht beginnt schon beim Schichtwechsel davor, wenn der kurz vorher kam
            if (change >= 0 && off - change < 4096 && (!F.n || change > F.l[F.n - 1].off)) add_layer(change, no, &at_change);
            else add_layer(off, no, &st);
            if (cur_l && zc >= 0) cur_l->z = zc;
          }
          change = -1;
        }
      }
      gline(&st, p, emit_index);
      p = nl + 1;
    }
    if (p > end) p = end;
    have = (size_t)(end - p);
    memmove(buf, p, have);
    base += p - buf;
    if (eof) break;
    if (++tick % 8 == 0) {
      if (cancelled(gen)) {
        ok = false;
        break;
      }
      pthread_mutex_lock(&lk);
      I.pct = F.size > 0 ? (int)(base * 100 / F.size) : 0;
      pthread_mutex_unlock(&lk);
    }
  }
  fclose(f);
  if (!ok) {
    F.n = 0;
    F.path[0] = 0;
    return false;
  }
  if (!F.n) {
    F.path[0] = 0;
    set_err("In dieser Datei stehen keine Schichtwechsel, darum gibt es keine Ansicht.");
    return false;
  }
  if (F.bx0 > F.bx1) F.bx0 = F.by0 = 0, F.bx1 = F.by1 = GV_BED;
  if (F.sx0 > F.sx1) F.sx0 = F.bx0, F.sy0 = F.by0, F.sx1 = F.bx1, F.sy1 = F.by1;
  float zl = 0;
  for (int i = 0; i < F.n; i++) {
    if (F.l[i].z < 0) F.l[i].z = zl;
    zl = F.l[i].z;
  }
  return true;
}

static long seg_base, seg_off;
static void emit_seg(const pst_t *s, double x, double y) {
  if (s->type == T_CUSTOM) return;
  if (L.n == L.cap) {
    int cap = L.cap ? L.cap * 2 : 8192;
    seg_t *q = realloc(L.s, (size_t)cap * sizeof *q);
    if (!q) return;
    L.s = q;
    L.cap = cap;
  }
  L.s[L.n++] = (seg_t){ (float)s->x, (float)s->y, (float)x, (float)y, (uint32_t)(seg_off - seg_base), s->tool, s->type };
}
static bool load_layer(int idx) {
  if (L.idx == idx) return true;
  L.idx = -1;
  L.n = 0;
  if (idx < 0 || idx >= F.n) return false;
  long a = F.l[idx].off, b = idx + 1 < F.n ? F.l[idx + 1].off : F.size;
  size_t len = b > a ? (size_t)(b - a) : 0;
  if (len > LAYER_MAX_BYTES) len = LAYER_MAX_BYTES;
  char path[420];
  full_path(F.path, path, sizeof path);
  char *buf = malloc(len + 1);
  FILE *f = buf ? fopen(path, "rb") : NULL;
  if (!f || fseek(f, a, SEEK_SET)) {
    if (f) fclose(f);
    free(buf);
    return false;
  }
  len = fread(buf, 1, len, f);
  fclose(f);
  buf[len] = 0;
  pst_t st = F.l[idx].st;
  seg_base = a;
  for (char *p = buf, *end = buf + len; p < end;) {
    char *nl = memchr(p, '\n', (size_t)(end - p));
    if (!nl) nl = end;
    *nl = 0;
    seg_off = a + (nl - buf) + 1;
    gline(&st, p, emit_seg);
    p = nl + 1;
  }
  free(buf);
  L.idx = idx;
  return true;
}

// ---------------------------------------------------------------- Zeichnen
static uint32_t mix(uint32_t a, uint32_t b, int t) { // t: 0 = a … 256 = b
  uint32_t rb = ((a & 0xFF00FF) * (256 - t) + (b & 0xFF00FF) * t) >> 8, g = ((a & 0xFF00) * (256 - t) + (b & 0xFF00) * t) >> 8;
  return (rb & 0xFF00FF) | (g & 0xFF00);
}
static int lum(uint32_t c) { return (int)(((c >> 16 & 255) * 54 + (c >> 8 & 255) * 183 + (c & 255) * 19) >> 8); }

static uint32_t seg_color(int tool, int type, bool ghost) {
  static const uint32_t def[4] = { 0x2F7D45, 0x1565C0, 0xE0607A, 0xF2B705 };
  uint32_t c = tool < F.ncolor ? F.color[tool] : def[tool & 3];
  int l = lum(c);
  if (l > 200) c = mix(c, 0x3A2E26, (l - 200) * 3 / 2); // Weiß und helles Gelb heben sich sonst nicht ab
  if (type == T_OUTER) c = l < 50 ? mix(c, 0xFFFFFF, 10) : mix(c, 0x000000, 70);
  else if (type == T_INFILL) c = mix(c, BG, 95);
  else if (type == T_SOLID) c = mix(c, BG, 45);
  else if (type == T_SUPPORT || type == T_TOWER) c = mix(c, 0xA99C8F, 170);
  else if (l < 50) c = mix(c, 0xFFFFFF, 40);
  return ghost ? mix(c, BG, 205) : c;
}

static uint32_t *ziel = img; // wohin line() zeichnet
static int zw = GV_PX, zh = GV_PX;
static uint16_t *zmark, zschicht; // gesetzt: nicht malen, sondern die oberste Schicht je Bildpunkt merken
static uint8_t *zton, zhell;
static inline void put(int x, int y, uint32_t c, float cov) {
  if ((unsigned)x >= (unsigned)zw || (unsigned)y >= (unsigned)zh || cov <= 0) return;
  if (zmark) {
    if (cov > 0.4f) zmark[y * zw + x] = zschicht, zton[y * zw + x] = zhell;
    return;
  }
  uint32_t *p = &ziel[y * zw + x];
  *p = cov >= 0.99f ? c : mix(*p, c, (int)(cov * 256));
}
static void line(float x0, float y0, float x1, float y1, float hw, uint32_t c) {
  float limx = zw + 4, limy = zh + 4;
  if ((x0 < -4 && x1 < -4) || (y0 < -4 && y1 < -4) || (x0 > limx && x1 > limx) || (y0 > limy && y1 > limy)) return;
  float dx = x1 - x0, dy = y1 - y0;
  bool steep = fabsf(dy) > fabsf(dx);
  if (steep) { float t; t = x0, x0 = y0, y0 = t; t = x1, x1 = y1, y1 = t; }
  if (x0 > x1) { float t; t = x0, x0 = x1, x1 = t; t = y0, y0 = y1, y1 = t; }
  float len = x1 - x0, m = len > 1e-5f ? (y1 - y0) / len : 0;
  float k = 1.0f / sqrtf(1 + m * m), ext = hw * k;       // senkrechter Abstand = |dy| * k
  float a = x0 - ext, b = x1 + ext;
  int ia = (int)floorf(a), ib = (int)ceilf(b), r = (int)ceilf((hw + 0.5f) / k);
  if (ia < 0) ia = 0;
  if (ib > (steep ? zh : zw)) ib = steep ? zh : zw;
  for (int x = ia; x < ib; x++) {
    float cov_x = fminf(x + 1, b) - fmaxf(x, a);
    if (cov_x <= 0) continue;
    if (cov_x > 1) cov_x = 1;
    float yc = y0 + (x + 0.5f - x0) * m;
    int iy = (int)floorf(yc);
    for (int y = iy - r; y <= iy + r; y++) {
      float cov = hw + 0.5f - fabsf(y + 0.5f - yc) * k;
      if (cov > 2 * hw) cov = 2 * hw;
      if (cov <= 0) continue;
      if (cov > 1) cov = 1;
      if (steep) put(y, x, c, cov * cov_x);
      else put(x, y, c, cov * cov_x);
    }
  }
}
static float px(float x) { return (x - V.cx) * V.sc + GV_PX / 2.0f; }
static float py(float y) { return (V.cy - y) * V.sc + GV_PX / 2.0f; }
static float half_width(void) {
  float h = 0.42f * V.sc / 2;
  return h < 0.45f ? 0.45f : h;
}
static void draw_segs(int from, int to, bool ghost) {
  float hw = half_width();
  int lt = -1, ly = -1;
  uint32_t c = 0;
  for (int i = from; i < to; i++) {
    const seg_t *s = &L.s[i];
    if (s->tool != lt || s->type != ly) c = seg_color(lt = s->tool, ly = s->type, ghost);
    line(px(s->x0), py(s->y0), px(s->x1), py(s->y1), hw, c);
  }
}
static void clear_img(void) {
  for (int i = 0; i < GV_PX * GV_PX; i++) img[i] = 0xFFFFFF;
  int x0 = (int)px(0), x1 = (int)px(GV_BED), y0 = (int)py(GV_BED), y1 = (int)py(0);
  for (int y = y0 < 0 ? 0 : y0; y < y1 && y < GV_PX; y++)
    for (int x = x0 < 0 ? 0 : x0; x < x1 && x < GV_PX; x++) img[y * GV_PX + x] = BG;
  int step = V.sc > 4 ? 10 : V.sc > 1.6f ? 20 : 50; // Raster in mm
  for (int g = 0; g <= (int)GV_BED; g += step) {
    int gx = (int)px((float)g), gy = (int)py((float)g);
    if (gx >= 0 && gx < GV_PX)
      for (int y = y0 < 0 ? 0 : y0; y < y1 && y < GV_PX; y++) img[y * GV_PX + gx] = GRID;
    if (gy >= 0 && gy < GV_PX)
      for (int x = x0 < 0 ? 0 : x0; x < x1 && x < GV_PX; x++) img[gy * GV_PX + x] = GRID;
  }
}
static void set_view(bool zoom, float cx, float cy) {
  float w = F.bx1 - F.bx0, h = F.by1 - F.by0, m = (w > h ? w : h) * 1.08f + 2;
  if (m < 20) m = 20;
  if (m > GV_BED) m = GV_BED;
  pthread_mutex_lock(&lk);
  V.sc = GV_PX / m * (zoom ? 4 : 1);
  V.cx = zoom ? cx : (F.bx0 + F.bx1) / 2;
  V.cy = zoom ? cy : (F.by0 + F.by1) / 2;
  pthread_mutex_unlock(&lk);
}
static void publish(int idx, bool live, bool ok, float x, float y) {
  pthread_mutex_lock(&lk);
  memcpy(pub, img, sizeof pub);
  I.idx = idx;
  I.number = F.l[idx].number;
  I.z = F.l[idx].z;
  I.live = live;
  I.live_ok = ok;
  I.dot_x = px(x);
  I.dot_y = py(y);
  I.seq++;
  pthread_mutex_unlock(&lk);
}

// ---------------------------------------------------------------- Live
typedef struct { bool ok; long pos; float x, y; } live_t;
static double arr(cJSON *o, const char *k, int i) {
  cJSON *v = cJSON_GetArrayItem(cJSON_GetObjectItem(o, k), i);
  return cJSON_IsNumber(v) ? v->valuedouble : 0;
}
static live_t live_get(void) {
  live_t v = { 0 };
  if (sim_no >= 0) { // Simulator
    for (int i = 0; i < F.n; i++)
      if (F.l[i].number == sim_no && load_layer(i) && L.n) {
        int k = (int)(sim_pos * (L.n - 1));
        v = (live_t){ true, F.l[i].off + L.s[k].end + 400, (L.s[k].x0 + L.s[k].x1) / 2, (L.s[k].y0 + L.s[k].y1) / 2 };
      }
    return v;
  }
  char url[300];
  snprintf(url, sizeof url, "%s/printer/objects/query?motion_report=live_position&virtual_sdcard=file_position,is_active&gcode_move=homing_origin", mr_base());
  http_res_t r = http_request("GET", url, NULL, NULL, 2000);
  cJSON *o = r.status == 200 ? cJSON_Parse(r.body) : NULL;
  http_free(&r);
  cJSON *st = cJSON_GetObjectItem(cJSON_GetObjectItem(o, "result"), "status");
  cJSON *mr = cJSON_GetObjectItem(st, "motion_report"), *sd = cJSON_GetObjectItem(st, "virtual_sdcard"), *gm = cJSON_GetObjectItem(st, "gcode_move");
  cJSON *fp = cJSON_GetObjectItem(sd, "file_position");
  if (mr && cJSON_IsNumber(fp)) {
    v.ok = true;
    v.pos = (long)fp->valuedouble;
    // Kopfversatz herausrechnen: im G-Code stehen Positionen ohne ihn
    v.x = (float)(arr(mr, "live_position", 0) - arr(gm, "homing_origin", 0));
    v.y = (float)(arr(mr, "live_position", 1) - arr(gm, "homing_origin", 1));
  }
  cJSON_Delete(o);
  return v;
}
static float seg_dist(const seg_t *s, float x, float y, float *t) {
  float dx = s->x1 - s->x0, dy = s->y1 - s->y0, l2 = dx * dx + dy * dy;
  float u = l2 > 0 ? ((x - s->x0) * dx + (y - s->y0) * dy) / l2 : 0;
  u = u < 0 ? 0 : u > 1 ? 1 : u;
  *t = u;
  return hypotf(x - s->x0 - u * dx, y - s->y0 - u * dy);
}

static int live_cur, live_miss;
static bool live_step(bool redraw, bool zoom, float zx, float zy) {
  static float lx, ly;
  live_t v = live_get();
  if (!v.ok) {
    pthread_mutex_lock(&lk);
    I.live_ok = false;
    pthread_mutex_unlock(&lk);
    return false;
  }
  int idx = 0, hi = F.n - 1;
  while (idx < hi) { // letzte Schicht, die vor der Leseposition beginnt
    int m = (idx + hi + 1) / 2;
    if (F.l[m].off <= v.pos) idx = m;
    else hi = m - 1;
  }
  bool fresh = L.idx != idx || redraw;
  if (L.idx != idx) live_cur = live_miss = 0;
  if (!load_layer(idx)) return false;
  // bis hierhin hat Klipper gelesen; die Düse ist etwas dahinter
  uint32_t rel = v.pos > F.l[idx].off ? (uint32_t)(v.pos - F.l[idx].off) : 0;
  int a = 0, b = L.n;
  while (a < b) {
    int m = (a + b) / 2;
    if (L.s[m].end <= rel) a = m + 1;
    else b = m;
  }
  int lim = a;
  if (live_cur > lim) live_cur = lim;
  if (redraw && live_cur == 0 && lim > 3000) live_cur = lim - 3000; // mitten in der Schicht eingestiegen
  // die Strecke suchen, auf der die Düse steht: die erste passende ab der letzten bekannten Stelle
  int best = -1;
  float bd = 0.6f, bt = 0;
  for (int i = live_cur; i < lim; i++) {
    float t, d = seg_dist(&L.s[i], v.x, v.y, &t);
    if (d < bd - 0.05f) bd = d, best = i, bt = t;
  }
  int before = live_cur;
  if (best >= 0) live_cur = best, live_miss = 0;
  else if (++live_miss > 12) live_cur = lim; // Leerfahrt, Kopfwechsel oder Pause: aufschließen
  if (zoom && fresh) lx = zx, ly = zy;
  if (zoom && (fabsf(px(v.x) - GV_PX / 2.0f) > GV_PX * 0.32f || fabsf(py(v.y) - GV_PX / 2.0f) > GV_PX * 0.32f)) lx = v.x, ly = v.y, fresh = true;
  if (fresh) {
    set_view(zoom, lx, ly);
    clear_img();
    draw_segs(0, L.n, true);
    before = 0;
  }
  draw_segs(before, live_cur, false);
  if (best >= 0 && bt > 0) {
    const seg_t *s = &L.s[best];
    line(px(s->x0), py(s->y0), px(s->x0 + (s->x1 - s->x0) * bt), py(s->y0 + (s->y1 - s->y0) * bt), half_width(), seg_color(s->tool, s->type, false));
  }
  publish(idx, true, true, v.x, v.y);
  return true;
}

// ---------------------------------------------------------------- Höhenkarte
static void mesh_stats(mesh_t *m) {
  double s = 0;
  m->lo = 1e9f, m->hi = -1e9f;
  for (int y = 0; y < m->ny; y++)
    for (int x = 0; x < m->nx; x++) {
      float z = m->z[y][x];
      s += z;
      if (z < m->lo) m->lo = z;
      if (z > m->hi) m->hi = z;
    }
  m->mean = (float)(s / (m->nx * m->ny));
}
static bool mesh_rows(mesh_t *m, cJSON *rows) {
  int ny = cJSON_GetArraySize(rows), nx = cJSON_GetArraySize(cJSON_GetArrayItem(rows, 0));
  if (nx < 2 || ny < 2 || nx > MESH_MAX || ny > MESH_MAX) return false;
  cJSON *r, *v;
  int y = 0;
  cJSON_ArrayForEach(r, rows) {
    int x = 0;
    cJSON_ArrayForEach(v, r) if (x < nx) m->z[y][x++] = (float)v->valuedouble;
    if (x != nx) return false;
    y++;
  }
  m->nx = nx;
  m->ny = ny;
  return true;
}
static void mesh_get(mesh_t *m) {
  memset(m, 0, sizeof *m);
  char url[200];
  snprintf(url, sizeof url, "%s/printer/objects/query?bed_mesh", mr_base());
  http_res_t r = http_request("GET", url, NULL, NULL, 5000);
  cJSON *o = r.status == 200 ? cJSON_Parse(r.body) : NULL;
  http_free(&r);
  cJSON *bm = cJSON_GetObjectItem(cJSON_GetObjectItem(cJSON_GetObjectItem(o, "result"), "status"), "bed_mesh");
  if (!bm) snprintf(m->err, sizeof m->err, "Der Drucker antwortet gerade nicht.");
  else if (mesh_rows(m, cJSON_GetObjectItem(bm, "probed_matrix"))) {
    m->x0 = (float)arr(bm, "mesh_min", 0), m->y0 = (float)arr(bm, "mesh_min", 1);
    m->x1 = (float)arr(bm, "mesh_max", 0), m->y1 = (float)arr(bm, "mesh_max", 1);
    cJSON *n = cJSON_GetObjectItem(bm, "profile_name");
    snprintf(m->name, sizeof m->name, "%s", cJSON_IsString(n) ? n->valuestring : "");
    m->ok = true;
  } else { // keine Karte geladen: die gespeicherte nehmen
    cJSON *pr = cJSON_GetObjectItem(bm, "profiles"), *p = cJSON_GetObjectItem(pr, "default");
    if (!p && pr) p = pr->child;
    if (p && mesh_rows(m, cJSON_GetObjectItem(p, "points"))) {
      cJSON *mp = cJSON_GetObjectItem(p, "mesh_params");
      const char *k[4] = { "min_x", "min_y", "max_x", "max_y" };
      float *d[4] = { &m->x0, &m->y0, &m->x1, &m->y1 };
      for (int i = 0; i < 4; i++) {
        cJSON *v = cJSON_GetObjectItem(mp, k[i]);
        *d[i] = cJSON_IsNumber(v) ? (float)v->valuedouble : i < 2 ? 0 : GV_BED;
      }
      snprintf(m->name, sizeof m->name, "%s", p->string ? p->string : "");
      m->ok = true;
    } else snprintf(m->err, sizeof m->err, "Es gibt noch keine Höhenkarte. Erst „Bett vermessen“ starten.");
  }
  cJSON_Delete(o);
  if (m->ok) mesh_stats(m);
}
uint32_t mesh_color(const mesh_t *m, float z) {
  float span = fmaxf(fmaxf(m->hi - m->mean, m->mean - m->lo), 0.05f), t = (z - m->mean) / span;
  t = t < -1 ? -1 : t > 1 ? 1 : t;
  return t < 0 ? mix(0xF7F2EA, 0x2B6CB0, (int)(-t * 256)) : mix(0xF7F2EA, 0xC8452E, (int)(t * 256));
}
void mesh_draw(const mesh_t *m, uint32_t *out, int size) {
  for (int py_ = 0; py_ < size; py_++) {
    float gy = (1 - (py_ + 0.5f) / size) * (m->ny - 1);
    int iy = (int)gy;
    if (iy > m->ny - 2) iy = m->ny - 2;
    float fy = gy - iy;
    for (int px_ = 0; px_ < size; px_++) {
      float gx = (px_ + 0.5f) / size * (m->nx - 1);
      int ix = (int)gx;
      if (ix > m->nx - 2) ix = m->nx - 2;
      float fx = gx - ix;
      float z = (m->z[iy][ix] * (1 - fx) + m->z[iy][ix + 1] * fx) * (1 - fy) + (m->z[iy + 1][ix] * (1 - fx) + m->z[iy + 1][ix + 1] * fx) * fy;
      out[py_ * size + px_] = 0xFF000000u | mesh_color(m, z);
    }
  }
}

// ---------------------------------------------------------------- Räumliches Bild für die Startseite
// Die Schichten werden von unten nach oben übereinander gezeichnet, dadurch verdecken sie sich von selbst richtig.
// „fest“ enthält alles bis zur aktuellen Schicht und wächst mit, „oben“ merkt sich je Bildpunkt die oberste Schicht
// des ganzen Teils: Was darüber liegt, ist noch nicht gedruckt und erscheint blass. Es wird doppelt so groß gezeichnet.
#define SW (SZ_W * 2)
#define SH_ (SZ_H * 2)
#define KOPF_PLATZ 16             // Platz für den Druckkopf über dem Teil
#define C30 0.8660254f
static struct {
  uint32_t gen;                   // Datei, zu der das Bild gehört
  bool ok, dunkel;
  int waerme;
  uint32_t *fest, *neu;
  uint16_t *oben;
  uint8_t *ton;
  float s, ox, oy, m, hoch;       // Bildpunkte je mm, Ursprung, Rand der Platte, Schrittweite in mm
  int bis;                        // bis zu dieser Schicht steckt alles in „fest“
  int *stufe, nstufe;             // Schichten, die gezeichnet werden
} B;
static sz_info_t SI_;             // unter lk
static uint32_t spub[SZ_W * SZ_H];

static float sx(float x, float y) { return B.ox + ((x - F.sx0) - (F.sy1 - y)) * C30 * B.s; }
static float sy(float x, float y, float z) { return B.oy + ((x - F.sx0) + (F.sy1 - y)) * 0.5f * B.s - z * B.s; }

static void viereck(const float (*p)[2], uint32_t c) { // geglättet nur in x, das Bild wird ohnehin halbiert
  float y0 = 1e9f, y1 = -1e9f;
  for (int i = 0; i < 4; i++) y0 = fminf(y0, p[i][1]), y1 = fmaxf(y1, p[i][1]);
  for (int y = (int)floorf(y0); y <= (int)y1; y++) {
    float a = 1e9f, b = -1e9f, m = y + 0.5f;
    for (int i = 0, j = 3; i < 4; j = i++) {
      if ((p[i][1] > m) == (p[j][1] > m)) continue;
      float x = p[i][0] + (m - p[i][1]) * (p[j][0] - p[i][0]) / (p[j][1] - p[i][1]);
      a = fminf(a, x), b = fmaxf(b, x);
    }
    for (int x = (int)floorf(a); x < b; x++) put(x, y, c, fminf(x + 1, b) - fmaxf(x, a));
  }
}
static void platte(void) {
  float a = F.sx0 - B.m, b = F.sx1 + B.m, c = F.sy0 - B.m, d = F.sy1 + B.m, h = 7; // Dicke in Bildpunkten
  const float o[4][2] = { { sx(a, d), sy(a, d, 0) }, { sx(b, d), sy(b, d, 0) }, { sx(b, c), sy(b, c, 0) }, { sx(a, c), sy(a, c, 0) } };
  const float l[4][2] = { { o[3][0], o[3][1] }, { o[2][0], o[2][1] }, { o[2][0], o[2][1] + h }, { o[3][0], o[3][1] + h } };
  const float r[4][2] = { { o[2][0], o[2][1] }, { o[1][0], o[1][1] }, { o[1][0], o[1][1] + h }, { o[2][0], o[2][1] + h } };
  int w8 = B.waerme * 24;
  viereck(l, mix(0x3A3F3C, 0x9A4A22, w8));
  viereck(r, mix(0x282B29, 0x6E3216, w8));
  viereck(o, mix(0x6D716E, 0xC4622D, w8));
  float w = fmaxf(b - a, d - c), st = w > 120 ? 20 : w > 50 ? 10 : 5; // Raster in mm
  for (float x = a + st; x < b; x += st) line(sx(x, c), sy(x, c, 0), sx(x, d), sy(x, d, 0), 0.5f, mix(0x7B7F7C, 0xD28A63, w8));
  for (float y = c + st; y < d; y += st) line(sx(a, y), sy(a, y, 0), sx(b, y), sy(b, y, 0), 0.5f, mix(0x7B7F7C, 0xD28A63, w8));
}
static uint32_t ton_farbe(uint32_t c, float seite, bool deck) { // Deckfläche heller, rechte Seite dunkler
  int l = lum(c);
  if (l < 60) c = mix(c, 0xFFFFFF, 34); // Schwarz bleibt auf der dunklen Platte erkennbar
  if (deck) return mix(c, 0xFFFFFF, 58);
  return mix(c, 0x000000, 18 + (int)(74 * seite));
}
// Die geladene Schicht zeichnen; alles = auch die Füllung (nur für die oberste)
static void stapel(int idx, bool alles) {
  float z = F.l[idx].z, hw = fmaxf(0.45f * B.s / 2, B.hoch * B.s / 2 + 0.35f);
  static const uint32_t def[4] = { 0x2F7D45, 0x1565C0, 0xE0607A, 0xF2B705 };
  for (int k = 0; k < 2; k++) // erst die Flächen, dann die Wände
    for (int i = 0; i < L.n; i++) {
      const seg_t *g = &L.s[i];
      bool wand = g->type == T_OUTER || g->type == T_WALL || g->type == T_OTHER;
      if (g->type == T_TOWER || wand != (k == 1) || (g->type == T_INFILL && !alles)) continue;
      float dx = g->x1 - g->x0, dy = g->y1 - g->y0, q = dx * dx + dy * dy, seite = q > 0 ? dy * dy / q : 0;
      bool deck = !wand || g->type == T_WALL;
      uint32_t c = g->tool < F.ncolor ? F.color[g->tool] : def[g->tool & 3];
      if (g->type == T_SUPPORT) c = mix(c, 0xB9BDB8, 150);
      c = ton_farbe(c, seite, deck);
      zhell = (uint8_t)(deck ? 214 : 176 - (int)(46 * seite));
      line(sx(g->x0, g->y0), sy(g->x0, g->y0, z), sx(g->x1, g->y1), sy(g->x1, g->y1, z), hw, c);
    }
}
static void sz_streifen(sz_info_t *o) { // Farbe je Bildpunkt des Zeitstrahls
  for (int x = 0; x < SZ_STREIFEN; x++) {
    int m = F.l[(int)((x + 0.5f) * F.n / SZ_STREIFEN)].main;
    o->filament[x] = (uint8_t)m;
  }
  for (int i = 0; i < 16; i++) o->farbe[i] = i < F.ncolor ? F.color[i] : 0x9AA09B;
}
static bool sz_abbruch(uint32_t gen) {
  sz_laeuft = true;
  bool r = cancelled(gen);
  sz_laeuft = false;
  return r;
}
static bool sz_lesen(const char *path, uint32_t gen) {
  sz_laeuft = true;
  bool r = index_file(path, gen);
  sz_laeuft = false;
  return r;
}
static void sz_grund(void) { // Hintergrund, oben heller, und Platte
  for (int y = 0; y < SH_; y++) {
    uint32_t c = B.dunkel ? 0x0E0C0B : mix(0xFAFBF9, 0xDDE0DB, y * 256 / SH_);
    for (int x = 0; x < SW; x++) B.fest[y * SW + x] = c;
  }
  ziel = B.fest;
  platte();
}
static bool sz_anfang(void) {
  if (!B.fest) {
    B.fest = malloc(SW * SH_ * 4);
    B.neu = malloc(SW * SH_ * 4);
    B.oben = malloc(SW * SH_ * 2);
    B.ton = malloc(SW * SH_);
  }
  free(B.stufe);
  B.stufe = malloc((size_t)F.n * sizeof *B.stufe);
  if (!B.fest || !B.neu || !B.oben || !B.ton || !B.stufe) return false;
  float w = F.sx1 - F.sx0, d = F.sy1 - F.sy0, top = 0;
  for (int i = 0; i < F.n; i++) top = fmaxf(top, F.l[i].z);
  B.m = fmaxf(5, fmaxf(w, d) * 0.1f);
  float bw = (w + d + 4 * B.m) * C30, bh = (w + d + 4 * B.m) * 0.5f, rand = B.m; // hinten verschwindet das Teil vor der Plattenkante
  float hb = fmaxf(bh, bh - rand + top);
  float f = fminf((SW - 24) / bw, (SH_ - 24 - KOPF_PLATZ) / hb);
  B.s = f;
  B.ox = SW / 2.f - (w - d) / 2 * C30 * f;
  B.oy = SH_ - 16 - (w + d + 2 * B.m) * 0.5f * f;
  if (hb * f < SH_ - 24 - KOPF_PLATZ) B.oy -= (SH_ - 24 - KOPF_PLATZ - hb * f) / 2; // flache Teile in die Mitte
  B.nstufe = 0;
  B.hoch = 0;
  float letzte = -1e9f, schritt = 0.95f / f;
  for (int i = 0; i < F.n; i++)
    if (F.l[i].z - letzte >= schritt || i == F.n - 1) {
      if (B.nstufe) B.hoch = fmaxf(B.hoch, fminf(F.l[i].z - letzte, 3 * schritt));
      B.stufe[B.nstufe++] = i, letzte = F.l[i].z;
    }
  memset(B.oben, 0, SW * SH_ * 2);
  sz_grund();
  B.bis = -1;
  return true;
}
static void sz_raus(int idx, bool fertig) {
  static uint32_t aus[SZ_W * SZ_H];
  for (int i = 0; i < SW * SH_; i++)
    if (B.oben[i] > idx + 1 && !fertig) {
      int t = B.ton[i];
      B.neu[i] = mix(B.neu[i], (uint32_t)(t << 16 | t << 8 | t), 105);
    }
  for (int y = 0; y < SZ_H; y++)
    for (int x = 0; x < SZ_W; x++) {
      const uint32_t *p = &B.neu[2 * y * SW + 2 * x];
      uint32_t a = p[0], b = p[1], c = p[SW], d = p[SW + 1], v = 0;
      for (int k = 0; k <= 16; k += 8) v |= (((a >> k & 255) + (b >> k & 255) + (c >> k & 255) + (d >> k & 255) + 2) / 4) << k;
      aus[y * SZ_W + x] = 0xFF000000u | v;
    }
  pthread_mutex_lock(&lk);
  memcpy(spub, aus, sizeof spub);
  memcpy(raster_pub, raster, sizeof raster_pub);
  sz_streifen(&SI_);
  SI_.x0 = F.sx0, SI_.y0 = F.sy0, SI_.x1 = F.sx1, SI_.y1 = F.sy1;
  SI_.gx0 = F.bx0, SI_.gy0 = F.by0, SI_.gx1 = F.bx1, SI_.gy1 = F.by1;
  SI_.hoehe = 0;
  for (int i = 0; i < F.n; i++) SI_.hoehe = fmaxf(SI_.hoehe, F.l[i].z);
  if (nzeiten != F.n || !zeiten || zeiten[0].rest != F.l[0].rest || zeiten[F.n - 1].rest != F.l[F.n - 1].rest) {
    free(zeiten);
    zeiten = malloc((size_t)F.n * sizeof *zeiten);
    nzeiten = zeiten ? F.n : 0;
    for (int i = 0; i < nzeiten; i++) zeiten[i].number = F.l[i].number, zeiten[i].rest = F.l[i].rest;
  }
  SI_.ok = true;
  SI_.dunkel = B.dunkel;
  SI_.n = F.n;
  SI_.idx = idx;
  // nächster Farbwechsel
  SI_.wechsel = 0;
  for (int i = idx + 1; i < F.n && !SI_.wechsel; i++)
    if (F.l[i].main != F.l[idx < 0 ? 0 : idx].main) SI_.wechsel = F.l[i].number, SI_.wechsel_filament = F.l[i].main;
  SI_.seq++;
  pthread_mutex_unlock(&lk);
}
// Auf den Stand der Schicht „number“ bringen; false = abgebrochen oder nicht möglich
static bool sz_zeichnen(const char *path, uint32_t gen, int number, bool fertig, int waerme, bool dunkel) {
  bool neu = !B.ok || B.gen != gen || B.dunkel != dunkel;
  if (!sz_lesen(path, gen)) return false;
  int idx = 0;
  for (int i = 0; i < F.n; i++)
    if (F.l[i].number <= number) idx = i;
  bool leer = number <= 0 && !fertig; // noch keine Schicht gedruckt
  if (fertig) idx = F.n - 1;
  if (leer) idx = -1;
  bool ok = true;
  zw = SW, zh = SH_;
  if (idx >= 0) waerme = 0; // sobald gedruckt wird, bleibt die Platte dunkel
  bool warm = waerme != B.waerme;
  B.waerme = waerme;
  B.dunkel = dunkel;
  if (warm && !neu && idx < 0 && B.bis < 0) sz_grund();
  else if (warm) neu = true;
  if (neu || idx < B.bis) {
    B.ok = false;
    if (!sz_anfang()) ok = false;
    zmark = B.oben, zton = B.ton;
    for (int k = 0; ok && k < B.nstufe; k++) {
      if (sz_abbruch(gen)) ok = false;
      else if (load_layer(B.stufe[k])) zschicht = (uint16_t)(B.stufe[k] + 1), stapel(B.stufe[k], false);
    }
    zmark = NULL;
    B.ok = ok;
    B.gen = gen;
  }
  ziel = B.fest;
  for (int k = 0; ok && k < B.nstufe && B.stufe[k] <= idx; k++) {
    if (B.stufe[k] <= B.bis) continue;
    if (sz_abbruch(gen)) ok = false;
    else if (load_layer(B.stufe[k])) stapel(B.stufe[k], false), B.bis = B.stufe[k];
  }
  if (ok) {
    memcpy(B.neu, B.fest, SW * SH_ * 4);
    ziel = B.neu;
    if (idx >= 0 && load_layer(idx)) stapel(idx, !fertig);
    sz_raus(idx < 0 ? -1 : idx, fertig);
  }
  ziel = img;
  zw = zh = GV_PX;
  return ok;
}
static void sz_duese(void) { // Düse über dem Teil, nur alle paar hundert ms
  live_t v = live_get();
  float z = 0;
  pthread_mutex_lock(&lk);
  int idx = SI_.idx;
  pthread_mutex_unlock(&lk);
  bool da = v.ok && idx >= 0 && idx < F.n && v.x > F.sx0 - B.m && v.x < F.sx1 + B.m && v.y > F.sy0 - B.m && v.y < F.sy1 + B.m;
  if (da) z = F.l[idx].z;
  pthread_mutex_lock(&lk);
  SI_.duese = da;
  if (da) SI_.dx = sx(v.x, v.y) / 2, SI_.dy = sy(v.x, v.y, z) / 2;
  pthread_mutex_unlock(&lk);
}

// ---------------------------------------------------------------- Thread
static void *worker(void *arg) {
  (void)arg;
  setpriority(PRIO_PROCESS, (id_t)syscall(SYS_gettid), 10); // Klipper und die Bedienung gehen vor
  uint32_t gen = 0, kaputt = 0; // kaputt: Datei ohne lesbare Schichten, nicht bei jeder Schicht neu versuchen
  bool ready = false;
  for (;;) {
    pthread_mutex_lock(&lk);
    bool sz_an = Z.path[0] && !R.open && !Z.ruhe;
    if (!R.mesh && !R.dirty && R.gen == gen && !(sz_an && Z.dirty)) {
      if ((R.open && ready && R.live) || sz_an) {
        struct timespec ts;
        clock_gettime(CLOCK_REALTIME, &ts);
        ts.tv_nsec += sz_an ? 700000000 : 250000000;
        if (ts.tv_nsec >= 1000000000) ts.tv_sec++, ts.tv_nsec -= 1000000000;
        pthread_cond_timedwait(&cv, &lk, &ts);
      } else pthread_cond_wait(&cv, &lk);
    }
    bool want_mesh = R.mesh, open = R.open, dirty = R.dirty, live = R.live, zoom = R.zoom, newgen = R.gen != gen;
    int idx = R.idx;
    float zx = R.zx, zy = R.zy;
    char path[160];
    snprintf(path, sizeof path, "%s", R.path);
    gen = R.gen;
    R.mesh = R.dirty = false;
    char zp[160];
    snprintf(zp, sizeof zp, "%s", open || Z.ruhe ? "" : Z.path);
    int zn = Z.number;
    uint32_t zg = Z.gen;
    bool zd = Z.dirty && zp[0], zf = Z.fertig, zdk = Z.dunkel;
    int zwm = Z.waerme;
    if (zd) Z.dirty = false;
    pthread_mutex_unlock(&lk);

    if (want_mesh) {
      static mesh_t m;
      mesh_get(&m);
      pthread_mutex_lock(&lk);
      mesh_pub = m;
      mesh_new = true;
      pthread_mutex_unlock(&lk);
    }
    if (newgen) {
      ready = false;
      if (!open) { // geschlossen: Speicher der Schicht freigeben, das Verzeichnis der Schichten bleibt
        free(L.s);
        memset(&L, 0, sizeof L);
        L.idx = -1;
        if (zd) goto szene;
        continue;
      }
      L.idx = -1;
      live_cur = live_miss = 0;
      if (!index_file(path, gen)) continue;
      ready = true;
      dirty = true;
      set_view(false, 0, 0);
      pthread_mutex_lock(&lk);
      free(nums);
      nums = malloc((size_t)F.n * sizeof *nums);
      nnums = nums ? F.n : 0;
      for (int i = 0; i < nnums; i++) nums[i] = F.l[i].number;
      I.nlayers = nnums;
      I.pct = 100;
      I.state = 1;
      pthread_mutex_unlock(&lk);
    }
    if (!open) {
    szene:
      if (zd && zg != kaputt && !sz_zeichnen(zp, zg, zn, zf, zwm, zdk)) { // nur durch eine geöffnete Ansicht unterbrochen: später noch einmal
        pthread_mutex_lock(&lk);
        if (Z.gen == zg) {
          if (R.open) Z.dirty = true;
          else kaputt = zg, SI_.fehler = true, SI_.seq++;
        }
        pthread_mutex_unlock(&lk);
      }
      if (zp[0] && B.ok && B.gen == zg && !strcmp(F.path, zp) && F.n && !zf) sz_duese();
      continue;
    }
    if (!ready) continue;
    if (live) {
      if (live_step(dirty, zoom, zx, zy) || !dirty) continue;
    }
    if (!dirty) continue;
    if (idx < 0) idx = 0;
    if (idx >= F.n) idx = F.n - 1;
    if (!load_layer(idx)) {
      set_err("Die Datei lässt sich nicht mehr lesen.");
      continue;
    }
    set_view(zoom, zx, zy);
    clear_img();
    draw_segs(0, L.n, false);
    publish(idx, false, false, 0, 0);
  }
  return NULL;
}
static void start(void) { // unter lk
  if (started) return;
  pthread_t t;
  pthread_attr_t a;
  pthread_attr_init(&a);
  pthread_attr_setstacksize(&a, 512 * 1024);
  pthread_attr_setdetachstate(&a, PTHREAD_CREATE_DETACHED);
  started = pthread_create(&t, &a, worker, NULL) == 0;
  pthread_attr_destroy(&a);
}
#define READ(...)              \
  do {                         \
    pthread_mutex_lock(&lk);   \
    __VA_ARGS__;               \
    pthread_mutex_unlock(&lk); \
  } while (0)
#define LOCKED(...) READ(__VA_ARGS__; pthread_cond_signal(&cv)) // mit Wecken des Threads

void gv_open(const char *path) {
  LOCKED({
    start();
    snprintf(R.path, sizeof R.path, "%s", path);
    R.gen++;
    R.open = true;
    R.live = R.zoom = false;
    R.idx = 0;
    uint32_t s = I.seq;
    memset(&I, 0, sizeof I);
    I.seq = s;
  });
}
void gv_close(void) { LOCKED({ if (R.open) R.gen++; R.open = R.live = false; }); }
void gv_show(int idx) { LOCKED({ R.idx = idx; R.live = false; R.dirty = true; }); }
void gv_live(bool on) { LOCKED({ R.live = on; if (!on) R.idx = I.idx; R.dirty = true; }); }
void gv_zoom(float x, float y) {
  LOCKED({
    R.zoom = !R.zoom;
    R.zx = (x - GV_PX / 2.0f) / V.sc + V.cx;
    R.zy = V.cy - (y - GV_PX / 2.0f) / V.sc;
    R.dirty = true;
  });
}
void sz_zeige(const char *path, int number, bool fertig) {
  bool gleich;
  READ(gleich = !strcmp(path, Z.path) && number == Z.number && fertig == Z.fertig);
  if (gleich) return; // sonst würde der Thread bei jeder Anzeige geweckt
  LOCKED({
    if (path[0]) start();
    if (strcmp(path, Z.path)) {
      snprintf(Z.path, sizeof Z.path, "%s", path);
      Z.gen++;
      Z.dirty = true;
      SI_.ok = SI_.duese = SI_.fehler = false;
      SI_.seq++;
    }
    if (number != Z.number || fertig != Z.fertig) Z.dirty = true;
    Z.number = number;
    Z.fertig = fertig;
  });
}
void sz_bett(int waerme) {
  bool gleich;
  READ(gleich = Z.waerme == waerme);
  if (!gleich) LOCKED({ Z.waerme = waerme; if (Z.number <= 0 && !Z.fertig) Z.dirty = true; });
}
void sz_dunkel(bool an) {
  bool gleich;
  READ(gleich = Z.dunkel == an);
  if (!gleich) LOCKED({ Z.dunkel = an; Z.dirty = true; });
}
int sz_minuten(int number) {
  int r = -1;
  READ({
    int jetzt = SI_.idx < 0 ? 0 : SI_.idx;
    if (SI_.ok && jetzt < nzeiten && zeiten[jetzt].rest >= 0)
      for (int i = jetzt; i < nzeiten; i++)
        if (zeiten[i].number >= number && zeiten[i].rest >= 0) {
          r = zeiten[jetzt].rest - zeiten[i].rest;
          break;
        }
  });
  return r < 0 ? -1 : r;
}
void sz_ruhe(bool an) {
  bool gleich;
  READ(gleich = Z.ruhe == an);
  if (!gleich) LOCKED(Z.ruhe = an);
}
void sz_info(sz_info_t *o) { READ(*o = SI_); }
bool sz_raster(uint16_t *dst) {
  bool r;
  READ({ r = SI_.ok; if (r) memcpy(dst, raster_pub, sizeof raster_pub); });
  return r;
}
bool sz_bild(uint32_t *dst) {
  bool r;
  READ({ r = SI_.ok; if (r) memcpy(dst, spub, sizeof spub); });
  return r;
}
void gv_info(gv_info_t *o) { READ(*o = I); }
int gv_find(int number) {
  int r = 0;
  READ({
    for (int i = 0; i < nnums; i++)
      if (nums[i] <= number) r = i;
  });
  return r;
}
int gv_number(int idx) {
  int r = 0;
  READ({ if (idx >= 0 && idx < nnums) r = nums[idx]; });
  return r;
}
bool gv_copy(uint32_t *dst, uint32_t *seq) {
  bool r;
  READ({
    r = *seq != I.seq;
    if (r)
      for (int i = 0; i < GV_PX * GV_PX; i++) dst[i] = 0xFF000000u | pub[i];
    *seq = I.seq;
  });
  return r;
}
void mesh_want(void) { LOCKED({ start(); R.mesh = true; }); }
bool mesh_take(mesh_t *out) {
  bool r;
  READ({ r = mesh_new; if (r) *out = mesh_pub; mesh_new = false; });
  return r;
}
void gv_sim(int number, float pos) { LOCKED({ sim_no = number; sim_pos = pos; }); }
void mesh_sim(const mesh_t *m) { LOCKED({ mesh_pub = *m; mesh_stats(&mesh_pub); mesh_new = true; }); }
