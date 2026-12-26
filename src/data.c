#include "data.h"
#include <pthread.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <strings.h>
#include <sys/stat.h>
#include <sys/wait.h>
#include <time.h>
#include <unistd.h>
#include "cJSON.h"
#include "config.h"
#include "http.h"
#include "src/libs/lodepng/lodepng.h"
#include "src/libs/tjpgd/tjpgd.h"
#include "moonraker.h"
#include "state.h"

#define THUMB_PX 64      // Kantenlänge der Vorschaubilder in den Listen
#define MAX_FILES 40
#define MAX_HIST 25
#define META_CACHE 96

static pthread_mutex_t d_lock = PTHREAD_MUTEX_INITIALIZER;
static pthread_cond_t d_cond = PTHREAD_COND_INITIALIZER;
static bool want_files, want_hist, want_info, want_pd, want_ji;
static char ji_path[160];
static bool want_cam, want_con, con_ready;
static int cam_w = 448, cam_h = 252;
static camimg_t *pub_cam;
static char con_text[200];
static jobinfo_t *pub_ji;
static files_t *pub_files;
static history_t *pub_history;
static devinfo_t *pub_info;
static pd_t *pub_pd;
static bool pd_paired_s, pd_online_s;
static char pd_name_s[96], pd_msg[120];

// PrintDock-Aktionen
typedef struct { char kind; char a[48], b[48]; bool flag; } pd_act_t;
static pd_act_t acts[8];
static int nacts;

static cJSON *obj(cJSON *o, const char *k) { return o ? cJSON_GetObjectItemCaseSensitive(o, k) : NULL; }
static double num(cJSON *o, const char *k, double def) {
  cJSON *v = obj(o, k);
  return cJSON_IsNumber(v) ? v->valuedouble : def;
}
static const char *str(cJSON *o, const char *k) {
  cJSON *v = obj(o, k);
  return cJSON_IsString(v) ? v->valuestring : NULL;
}
static void scpy(char *d, size_t n, const char *s) { snprintf(d, n, "%s", s ? s : ""); }

static void kick(bool *flag) {
  pthread_mutex_lock(&d_lock);
  *flag = true;
  pthread_cond_signal(&d_cond);
  pthread_mutex_unlock(&d_lock);
}
void data_want_files(void) { kick(&want_files); }
void data_want_history(void) { kick(&want_hist); }
void data_want_info(void) { kick(&want_info); }
void data_want_pd(void) { kick(&want_pd); }
static volatile int kinpos;
int data_kinpos(void) { return kinpos; }
void data_want_jobinfo(const char *path) {
  pthread_mutex_lock(&d_lock);
  snprintf(ji_path, sizeof ji_path, "%s", path);
  want_ji = true;
  pthread_cond_signal(&d_cond);
  pthread_mutex_unlock(&d_lock);
}
void data_want_camera(int max_w, int max_h) {
  pthread_mutex_lock(&d_lock);
  cam_w = max_w;
  cam_h = max_h;
  want_cam = true;
  pthread_cond_signal(&d_cond);
  pthread_mutex_unlock(&d_lock);
}
camimg_t *data_take_camera(void) {
  pthread_mutex_lock(&d_lock);
  camimg_t *x = pub_cam;
  pub_cam = NULL;
  pthread_mutex_unlock(&d_lock);
  return x;
}
void data_free_camera(camimg_t *c) {
  if (!c) return;
  if (c->ok) free((void *)c->dsc.data);
  free(c);
}
void data_want_console(void) { kick(&want_con); }
bool data_take_console(char *out, int n) {
  pthread_mutex_lock(&d_lock);
  bool r = con_ready;
  if (r) snprintf(out, n, "%s", con_text);
  con_ready = false;
  pthread_mutex_unlock(&d_lock);
  return r;
}

jobinfo_t *data_take_jobinfo(void) {
  pthread_mutex_lock(&d_lock);
  jobinfo_t *x = pub_ji;
  pub_ji = NULL;
  pthread_mutex_unlock(&d_lock);
  return x;
}

static void push_act(char kind, const char *a, const char *b, bool flag) {
  pthread_mutex_lock(&d_lock);
  if (nacts < 8) {
    pd_act_t *x = &acts[nacts++];
    x->kind = kind;
    scpy(x->a, sizeof x->a, a);
    scpy(x->b, sizeof x->b, b);
    x->flag = flag;
  }
  want_pd = true;
  pthread_cond_signal(&d_cond);
  pthread_mutex_unlock(&d_lock);
}
void data_pd_start(const char *item_id, bool plate) { push_act('S', item_id, NULL, plate); }
void data_pd_assign(const char *key, const char *spool) { push_act('A', key, spool, false); }
void data_pd_maint_done(const char *task) { push_act('M', task, NULL, false); }
void data_pd_plate_clear(void) { push_act('P', "", NULL, true); }

// ---------------------------------------------------------------- Update über PrintDock
static int upd_state;          // 0 nichts, 1 läuft, 2 fertig, -1 Fehler
static char upd_msg[160];
static bool want_upd;
void data_pd_update(void) {
  pthread_mutex_lock(&d_lock);
  if (upd_state != 1) {
    upd_state = 1;
    snprintf(upd_msg, sizeof upd_msg, "Wird geladen …");
    want_upd = true;
    pthread_cond_signal(&d_cond);
  }
  pthread_mutex_unlock(&d_lock);
}
int data_update_state(char *msg, int n) {
  pthread_mutex_lock(&d_lock);
  int st = upd_state;
  if (msg) snprintf(msg, n, "%s", upd_msg);
  pthread_mutex_unlock(&d_lock);
  return st;
}
static void upd_set(int st, const char *m) {
  pthread_mutex_lock(&d_lock);
  upd_state = st;
  snprintf(upd_msg, sizeof upd_msg, "%s", m);
  pthread_mutex_unlock(&d_lock);
  pds_log("update: %s", m);
}

#define TAKE(type, var)                \
  type *data_take_##var(void) {        \
    pthread_mutex_lock(&d_lock);       \
    type *x = pub_##var;               \
    pub_##var = NULL;                  \
    pthread_mutex_unlock(&d_lock);     \
    return x;                          \
  }
TAKE(files_t, files)
TAKE(history_t, history)
TAKE(devinfo_t, info)
TAKE(pd_t, pd)

static void thumb_free(thumb_t *t) {
  if (t->ok) free((void *)t->dsc.data);
  t->ok = false;
}
void data_free_files(files_t *f) {
  if (!f) return;
  for (int i = 0; i < f->n; i++) thumb_free(&f->items[i].thumb);
  free(f->items);
  free(f);
}
void data_free_history(history_t *h) {
  if (!h) return;
  for (int i = 0; i < h->n; i++) thumb_free(&h->items[i].thumb);
  free(h->items);
  free(h);
}

void data_pd_status(bool *paired, bool *online, char *name, int n) {
  pthread_mutex_lock(&d_lock);
  *paired = pd_paired_s;
  *online = pd_online_s;
  if (name) snprintf(name, n, "%s", pd_name_s);
  pthread_mutex_unlock(&d_lock);
}
bool data_pd_message(char *out, int n) {
  pthread_mutex_lock(&d_lock);
  bool has = pd_msg[0] != 0;
  if (has) snprintf(out, n, "%s", pd_msg);
  pd_msg[0] = 0;
  pthread_mutex_unlock(&d_lock);
  return has;
}

// ---------------------------------------------------------------- Moonraker

static cJSON *mr_get(const char *path_and_query) {
  char url[1024];
  snprintf(url, sizeof url, "%s%s", mr_base(), path_and_query);
  http_res_t r = http_request("GET", url, NULL, NULL, 6000);
  cJSON *o = r.status == 200 ? cJSON_Parse(r.body) : NULL;
  http_free(&r);
  return o;
}

// PNG → ARGB8888, eingepasst in THUMB_PX × THUMB_PX
static void thumb_from_png(const unsigned char *png, size_t len, thumb_t *t) {
  memset(t, 0, sizeof *t);
  // Das lodepng aus LVGL liefert einen lv_draw_buf_t (RGBA in ->data), keinen nackten Puffer
  lv_draw_buf_t *db = NULL;
  unsigned w = 0, h = 0;
  if (!png || !len || lodepng_decode32((unsigned char **)&db, &w, &h, png, len) || !db || !w || !h) {
    if (db) lv_draw_buf_destroy(db);
    return;
  }
  const unsigned char *rgba = db->data;
  int tw = THUMB_PX, th = THUMB_PX;
  if (w > h) th = (int)(THUMB_PX * (float)h / w + 0.5f);
  else tw = (int)(THUMB_PX * (float)w / h + 0.5f);
  if (tw < 1) tw = 1;
  if (th < 1) th = 1;
  uint8_t *out = malloc((size_t)tw * th * 4);
  for (int y = 0; y < th; y++) {
    for (int x = 0; x < tw; x++) {
      // einfache Mittelung über den Quellbereich (sauberer als nächster Nachbar)
      unsigned x0 = (unsigned)((uint64_t)x * w / tw), x1 = (unsigned)((uint64_t)(x + 1) * w / tw);
      unsigned y0 = (unsigned)((uint64_t)y * h / th), y1 = (unsigned)((uint64_t)(y + 1) * h / th);
      if (x1 <= x0) x1 = x0 + 1;
      if (y1 <= y0) y1 = y0 + 1;
      unsigned long s[4] = { 0 }, n = 0;
      for (unsigned yy = y0; yy < y1 && yy < h; yy++)
        for (unsigned xx = x0; xx < x1 && xx < w; xx++) {
          const unsigned char *p = rgba + ((size_t)yy * w + xx) * 4;
          s[0] += p[0], s[1] += p[1], s[2] += p[2], s[3] += p[3], n++;
        }
      uint8_t *o = out + ((size_t)y * tw + x) * 4;
      if (!n) n = 1;
      o[0] = s[2] / n; // B
      o[1] = s[1] / n; // G
      o[2] = s[0] / n; // R
      o[3] = s[3] / n; // A
    }
  }
  lv_draw_buf_destroy(db);
  t->dsc.header.magic = LV_IMAGE_HEADER_MAGIC;
  t->dsc.header.cf = LV_COLOR_FORMAT_ARGB8888;
  t->dsc.header.w = tw;
  t->dsc.header.h = th;
  t->dsc.header.stride = tw * 4;
  t->dsc.data_size = (uint32_t)tw * th * 4;
  t->dsc.data = out;
  t->ok = true;
}

// Dateidaten (Metadaten + PNG) mit Zwischenspeicher, damit nicht jedes Mal alles neu geholt wird
typedef struct {
  char path[160];
  double modified;
  float est, weight, layer_h;
  char materials[48];
  unsigned char *png;
  size_t png_len;
  long used;
} meta_t;
static meta_t cache[META_CACHE];
static long cache_clock;

static void materials_from(cJSON *md, char *out, size_t n) {
  out[0] = 0;
  const char *ft = str(md, "filament_type");
  if (!ft) return;
  char tmp[128];
  scpy(tmp, sizeof tmp, ft);
  char seen[6][24];
  int ns = 0;
  for (char *tok = strtok(tmp, ";,"); tok; tok = strtok(NULL, ";,")) {
    while (*tok == ' ') tok++;
    if (!*tok) continue;
    bool dup = false;
    for (int i = 0; i < ns; i++) if (!strcasecmp(seen[i], tok)) dup = true;
    if (dup || ns >= 6) continue;
    scpy(seen[ns++], sizeof seen[0], tok);
    size_t l = strlen(out);
    snprintf(out + l, n - l, "%s%s", l ? " · " : "", tok);
  }
}

static meta_t *get_meta(const char *path, double modified) {
  meta_t *free_slot = NULL;
  for (int i = 0; i < META_CACHE; i++) {
    if (cache[i].path[0] && !strcmp(cache[i].path, path) && (modified <= 0 || cache[i].modified == modified)) {
      cache[i].used = ++cache_clock;
      return &cache[i];
    }
  }
  // ältesten Eintrag ersetzen
  for (int i = 0; i < META_CACHE; i++)
    if (!free_slot || cache[i].used < free_slot->used) free_slot = &cache[i];
  meta_t *m = free_slot;
  free(m->png);
  memset(m, 0, sizeof *m);
  scpy(m->path, sizeof m->path, path);
  m->modified = modified;
  m->used = ++cache_clock;

  char enc[512], q[700];
  url_encode(path, enc, sizeof enc);
  snprintf(q, sizeof q, "/server/files/metadata?filename=%s", enc);
  cJSON *o = mr_get(q);
  cJSON *md = obj(o, "result");
  if (md) {
    m->est = (float)num(md, "estimated_time", 0);
    m->weight = (float)num(md, "filament_weight_total", 0);
    m->layer_h = (float)num(md, "layer_height", 0);
    materials_from(md, m->materials, sizeof m->materials);
    // Vorschaubild: das kleinste, das mindestens THUMB_PX breit ist (sonst das größte)
    cJSON *th = obj(md, "thumbnails"), *t, *best = NULL;
    int bw = 0;
    cJSON_ArrayForEach(t, th) {
      int w = (int)num(t, "width", 0);
      if (!best || (bw < THUMB_PX && w > bw) || (w >= THUMB_PX && w < bw)) best = t, bw = w;
    }
    const char *rel = str(best, "relative_path");
    if (rel) {
      char full[400], encp[800], url[1200];
      const char *slash = strrchr(path, '/');
      if (slash) snprintf(full, sizeof full, "%.*s/%s", (int)(slash - path), path, rel);
      else snprintf(full, sizeof full, "%s", rel);
      url_encode_path(full, encp, sizeof encp);
      snprintf(url, sizeof url, "%s/server/files/gcodes/%s", mr_base(), encp);
      http_res_t r = http_request("GET", url, NULL, NULL, 6000);
      if (r.status == 200 && r.len > 8 && r.len < 2 * 1024 * 1024) {
        m->png = malloc(r.len);
        memcpy(m->png, r.body, r.len);
        m->png_len = r.len;
      }
      http_free(&r);
    }
  }
  cJSON_Delete(o);
  return m;
}

static void display_name(const char *path, char *out, size_t n) {
  const char *b = strrchr(path, '/');
  b = b ? b + 1 : path;
  snprintf(out, n, "%s", b);
  char *dot = strrchr(out, '.');
  if (dot && (!strcasecmp(dot, ".gcode") || !strcasecmp(dot, ".gco") || !strcasecmp(dot, ".g"))) *dot = 0;
  for (char *p = out; *p; p++) if (*p == '_') *p = ' ';
}

static int cmp_mod(const void *a, const void *b) {
  double x = num(*(cJSON **)a, "modified", 0), y = num(*(cJSON **)b, "modified", 0);
  return x < y ? 1 : x > y ? -1 : 0;
}

static void load_files(void) {
  files_t *f = calloc(1, sizeof *f);
  cJSON *o = mr_get("/server/files/list?root=gcodes");
  cJSON *list = obj(o, "result");
  if (!cJSON_IsArray(list)) {
    f->error = true;
    scpy(f->msg, sizeof f->msg, "Dateiliste nicht abrufbar");
  } else {
    int total = cJSON_GetArraySize(list);
    cJSON **arr = malloc(sizeof(cJSON *) * (total ? total : 1));
    int n = 0;
    cJSON *it;
    cJSON_ArrayForEach(it, list) {
      const char *p = str(it, "path");
      if (!p) continue;
      const char *dot = strrchr(p, '.');
      if (!dot || (strcasecmp(dot, ".gcode") && strcasecmp(dot, ".gco") && strcasecmp(dot, ".g"))) continue;
      if (!strncmp(p, ".", 1) || strstr(p, "/.")) continue; // versteckte Ordner (z. B. .thumbs)
      arr[n++] = it;
    }
    qsort(arr, n, sizeof *arr, cmp_mod);
    if (n > MAX_FILES) n = MAX_FILES;
    f->items = calloc(n ? n : 1, sizeof(file_t));
    for (int i = 0; i < n; i++) {
      file_t *e = &f->items[f->n++];
      scpy(e->path, sizeof e->path, str(arr[i], "path"));
      display_name(e->path, e->name, sizeof e->name);
      e->modified = num(arr[i], "modified", 0);
      meta_t *m = get_meta(e->path, e->modified);
      e->est_time = m->est;
      e->weight_g = m->weight;
      e->layer_h = m->layer_h;
      scpy(e->materials, sizeof e->materials, m->materials);
      thumb_from_png(m->png, m->png_len, &e->thumb);
    }
    free(arr);
  }
  cJSON_Delete(o);
  pthread_mutex_lock(&d_lock);
  data_free_files(pub_files);
  pub_files = f;
  pthread_mutex_unlock(&d_lock);
}

static void load_history(void) {
  history_t *h = calloc(1, sizeof *h);
  char q[96];
  snprintf(q, sizeof q, "/server/history/list?limit=%d&order=desc", MAX_HIST);
  cJSON *o = mr_get(q);
  cJSON *jobs = obj(obj(o, "result"), "jobs");
  if (!cJSON_IsArray(jobs)) h->error = true;
  else {
    int n = cJSON_GetArraySize(jobs);
    h->items = calloc(n ? n : 1, sizeof(hist_job_t));
    cJSON *j;
    cJSON_ArrayForEach(j, jobs) {
      hist_job_t *e = &h->items[h->n++];
      scpy(e->path, sizeof e->path, str(j, "filename"));
      display_name(e->path, e->name, sizeof e->name);
      scpy(e->status, sizeof e->status, str(j, "status"));
      e->start = num(j, "start_time", 0);
      e->end = num(j, "end_time", 0);
      e->duration = (float)num(j, "print_duration", 0);
      e->filament_mm = (float)num(j, "filament_used", 0);
      e->exists = cJSON_IsTrue(obj(j, "exists"));
      if (e->exists && e->path[0]) {
        meta_t *m = get_meta(e->path, 0);
        thumb_from_png(m->png, m->png_len, &e->thumb);
      }
    }
  }
  cJSON_Delete(o);
  pthread_mutex_lock(&d_lock);
  data_free_history(pub_history);
  pub_history = h;
  pthread_mutex_unlock(&d_lock);
}

static void load_kinpos(void) {
  cJSON *o = mr_get("/printer/gcode/help");
  cJSON *r = obj(o, "result");
  if (r && r->child) kinpos = obj(r, "SET_KINEMATIC_POSITION") ? 1 : 2;
  cJSON_Delete(o);
}

static void load_info(void) {
  devinfo_t *d = calloc(1, sizeof *d);
  cJSON *o = mr_get("/printer/info");
  cJSON *r = obj(o, "result");
  if (r) {
    d->ok = true;
    scpy(d->klipper, sizeof d->klipper, str(r, "software_version"));
    scpy(d->host, sizeof d->host, str(r, "hostname"));
  }
  cJSON_Delete(o);
  o = mr_get("/server/info");
  scpy(d->moonraker, sizeof d->moonraker, str(obj(o, "result"), "moonraker_version"));
  cJSON_Delete(o);
  o = mr_get("/server/files/directory?path=gcodes&extended=false");
  cJSON *du = obj(obj(o, "result"), "disk_usage");
  d->disk_free = num(du, "free", 0);
  d->disk_total = num(du, "total", 0);
  cJSON_Delete(o);
  pthread_mutex_lock(&d_lock);
  free(pub_info);
  pub_info = d;
  pthread_mutex_unlock(&d_lock);
}

// ---------------------------------------------------------------- Kamera: JPEG holen, dekodieren, verkleinern

typedef struct {
  const uint8_t *src;
  size_t len, pos;
  uint8_t *rgb;   // volles Bild RGB888
  unsigned w;
} jsrc_t;
static size_t jd_in(JDEC *jd, uint8_t *buf, size_t n) {
  jsrc_t *s = jd->device;
  if (s->pos + n > s->len) n = s->len - s->pos;
  if (buf) memcpy(buf, s->src + s->pos, n);
  s->pos += n;
  return n;
}
static int jd_out(JDEC *jd, void *bitmap, JRECT *r) {
  jsrc_t *s = jd->device;
  const uint8_t *b = bitmap;
  unsigned rw = r->right - r->left + 1;
  for (unsigned y = r->top; y <= r->bottom; y++) memcpy(s->rgb + ((size_t)y * s->w + r->left) * 3, b + (size_t)(y - r->top) * rw * 3, rw * 3);
  return 1;
}

static void load_camera(int max_w, int max_h) {
  camimg_t *c = calloc(1, sizeof *c);
  char url[512];
  mr_cam_url(url, sizeof url);
  if (!url[0]) scpy(c->err, sizeof c->err, "Keine Kamera eingerichtet");
  else {
    http_res_t r = http_request("GET", url, NULL, NULL, 4000);
    if (r.status != 200 || r.len < 100) scpy(c->err, sizeof c->err, "Kamera antwortet nicht");
    else {
      JDEC jd;
      static uint8_t pool[4096 * 2];
      jsrc_t s = { (const uint8_t *)r.body, r.len, 0, NULL, 0 };
      if (jd_prepare(&jd, jd_in, pool, sizeof pool, &s) != JDR_OK) scpy(c->err, sizeof c->err, "Kamerabild nicht lesbar (kein Baseline-JPEG)");
      else {
        s.w = jd.width;
        s.rgb = malloc((size_t)jd.width * jd.height * 3);
        if (!s.rgb || jd_decomp(&jd, jd_out, 0) != JDR_OK) scpy(c->err, sizeof c->err, "Kamerabild nicht lesbar");
        else {
          // einpassen (Mittelwert über den Quellbereich)
          unsigned W = jd.width, H = jd.height;
          int tw = max_w, th = (int)((float)max_w * H / W);
          if (th > max_h) th = max_h, tw = (int)((float)max_h * W / H);
          uint8_t *out = malloc((size_t)tw * th * 4);
          for (int y = 0; y < th; y++) {
            unsigned y0 = (unsigned)((uint64_t)y * H / th), y1 = (unsigned)((uint64_t)(y + 1) * H / th);
            if (y1 <= y0) y1 = y0 + 1;
            for (int x = 0; x < tw; x++) {
              unsigned x0 = (unsigned)((uint64_t)x * W / tw), x1 = (unsigned)((uint64_t)(x + 1) * W / tw);
              if (x1 <= x0) x1 = x0 + 1;
              unsigned long sr = 0, sg = 0, sb = 0, n = 0;
              for (unsigned yy = y0; yy < y1 && yy < H; yy += 2)
                for (unsigned xx = x0; xx < x1 && xx < W; xx += 2) {
                  const uint8_t *p = s.rgb + ((size_t)yy * W + xx) * 3;
                  sr += p[0], sg += p[1], sb += p[2], n++;
                }
              if (!n) n = 1;
              uint8_t *o = out + ((size_t)y * tw + x) * 4;
              o[0] = sr / n, o[1] = sg / n, o[2] = sb / n, o[3] = 255; // tjpgd liefert B,G,R – genau die Byte-Folge von ARGB8888
            }
          }
          c->dsc.header.magic = LV_IMAGE_HEADER_MAGIC;
          c->dsc.header.cf = LV_COLOR_FORMAT_ARGB8888;
          c->dsc.header.w = tw;
          c->dsc.header.h = th;
          c->dsc.header.stride = tw * 4;
          c->dsc.data_size = (uint32_t)tw * th * 4;
          c->dsc.data = out;
          c->ok = true;
        }
        free(s.rgb);
      }
    }
    http_free(&r);
  }
  pthread_mutex_lock(&d_lock);
  data_free_camera(pub_cam);
  pub_cam = c;
  pthread_mutex_unlock(&d_lock);
}

// letzte aussagekräftige Zeile aus der Klipper-Konsole (Fehler, Filament, verheddert …)
static void load_console(void) {
  char out[200] = "";
  cJSON *o = mr_get("/server/gcode_store?count=40");
  cJSON *l = obj(obj(o, "result"), "gcode_store"), *it;
  cJSON_ArrayForEach(it, l) {
    const char *m = str(it, "message"), *ty = str(it, "type");
    if (!m || (ty && strcmp(ty, "response"))) continue;
    if (!strncmp(m, "!!", 2) || strstr(m, "tangled") || strstr(m, "runout") || strstr(m, "Runout") || strstr(m, "rror")) scpy(out, sizeof out, m);
  }
  cJSON_Delete(o);
  pthread_mutex_lock(&d_lock);
  scpy(con_text, sizeof con_text, out);
  con_ready = true;
  pthread_mutex_unlock(&d_lock);
}

// ---------------------------------------------------------------- Druck vorbereiten

// Liste „a;b;c“ oder „a,b,c“ in Einzelwerte zerlegen (höchstens JI_MAX)
static int split_list(const char *v, char out[][24]) {
  int n = 0;
  char tmp[600];
  scpy(tmp, sizeof tmp, v);
  char *save = NULL;
  for (char *t = strtok_r(tmp, ";,", &save); t && n < JI_MAX; t = strtok_r(NULL, ";,", &save)) {
    while (*t == ' ' || *t == '"' || *t == '[') t++;
    size_t l = strlen(t);
    while (l && (t[l - 1] == ' ' || t[l - 1] == '"' || t[l - 1] == ']' || t[l - 1] == '\r')) t[--l] = 0;
    scpy(out[n++], 24, t);
  }
  return n;
}

// Slicer-Einstellungen am Ende/Anfang der G-Code-Datei: „; filament_colour = #FF0000;#00FF00“
static void parse_gcode_block(const char *txt, jobinfo_t *j, int *n_max) {
  const char *p = txt;
  while (p && *p) {
    const char *e = strchr(p, '\n');
    size_t len = e ? (size_t)(e - p) : strlen(p);
    if (len > 3 && p[0] == ';' && len < 1200) {
      char line[1200];
      memcpy(line, p, len);
      line[len] = 0;
      char *k = line + 1;
      while (*k == ' ') k++;
      char *eq = strstr(k, " = ");
      if (eq) {
        *eq = 0;
        char *v = eq + 3;
        char vals[JI_MAX][24];
        int c = 0;
        if (!strcmp(k, "filament_colour") || !strcmp(k, "filament_color")) {
          c = split_list(v, vals);
          for (int i = 0; i < c; i++) {
            const char *h = vals[i][0] == '#' ? vals[i] + 1 : vals[i];
            if (strlen(h) >= 6) {
              char six[7];
              memcpy(six, h, 6);
              six[6] = 0;
              j->f[i].color = (uint32_t)strtoul(six, NULL, 16);
              j->f[i].has_color = true;
            }
          }
        } else if (!strcmp(k, "filament_type")) {
          c = split_list(v, vals);
          for (int i = 0; i < c; i++) scpy(j->f[i].type, sizeof j->f[i].type, vals[i]);
        } else if (!strcmp(k, "nozzle_temperature")) {
          c = split_list(v, vals);
          for (int i = 0; i < c; i++) j->f[i].temp = atoi(vals[i]);
        } else if (!strcmp(k, "nozzle_diameter")) {
          c = split_list(v, vals);
          for (int i = 0; i < JI_MAX && c > 0; i++) j->f[i].nozzle = (float)atof(vals[i < c ? i : 0]);
          c = 0; // sagt nichts über die Anzahl der Filamente
        } else if (!strcmp(k, "filament_flow_ratio")) {
          c = split_list(v, vals);
          for (int i = 0; i < c; i++) j->f[i].flow = (float)atof(vals[i]);
        } else if (!strcmp(k, "filament used [g]") || !strcmp(k, "filament_used_g")) {
          c = split_list(v, vals);
          for (int i = 0; i < c; i++) j->f[i].grams = (float)atof(vals[i]);
        }
        if (c > *n_max) *n_max = c;
      }
    }
    p = e ? e + 1 : NULL;
  }
}

static void gcode_range(const char *path, const char *range, jobinfo_t *j, int *n_max) {
  char encp[600], url[800], hdr[64];
  url_encode_path(path, encp, sizeof encp);
  snprintf(url, sizeof url, "%s/server/files/gcodes/%s", mr_base(), encp);
  snprintf(hdr, sizeof hdr, "Range: bytes=%s\r\n", range);
  http_res_t r = http_request_ex("GET", url, NULL, NULL, hdr, 8000);
  if ((r.status == 206 || r.status == 200) && r.body) parse_gcode_block(r.body, j, n_max);
  http_free(&r);
}

static void load_jobinfo(const char *path) {
  jobinfo_t *j = calloc(1, sizeof *j);
  scpy(j->path, sizeof j->path, path);
  for (int i = 0; i < JI_MAX; i++) j->f[i].grams = -1;
  int n = 0;
  // Metadaten von Moonraker
  char enc[512], q[700];
  url_encode(path, enc, sizeof enc);
  snprintf(q, sizeof q, "/server/files/metadata?filename=%s", enc);
  cJSON *o = mr_get(q);
  cJSON *md = obj(o, "result");
  if (!md) {
    scpy(j->err, sizeof j->err, "Datei nicht gefunden");
  } else {
    j->ok = true;
    j->est = (float)num(md, "estimated_time", 0);
    j->weight = (float)num(md, "filament_weight_total", 0);
    const char *ft = str(md, "filament_type");
    if (ft) {
      char vals[JI_MAX][24];
      int c = split_list(ft, vals);
      for (int i = 0; i < c; i++) scpy(j->f[i].type, sizeof j->f[i].type, vals[i]);
      if (c > n) n = c;
    }
    cJSON *it;
    int i = 0;
    cJSON_ArrayForEach(it, obj(md, "filament_colors")) {
      if (i >= JI_MAX) break;
      if (cJSON_IsString(it)) {
        const char *h = it->valuestring[0] == '#' ? it->valuestring + 1 : it->valuestring;
        j->f[i].color = (uint32_t)strtoul(h, NULL, 16) & 0xFFFFFF;
        j->f[i].has_color = true;
      }
      i++;
    }
    if (i > n) n = i;
    i = 0;
    cJSON_ArrayForEach(it, obj(md, "filament_weights")) {
      if (i >= JI_MAX) break;
      if (cJSON_IsNumber(it)) j->f[i].grams = (float)it->valuedouble;
      i++;
    }
    if (i > n) n = i;
  }
  // Slicer-Block am Ende (OrcaSlicer, Snapmaker Orca, PrusaSlicer) und Kopf der Datei
  if (j->ok) {
    gcode_range(path, "0-49151", j, &n);
    gcode_range(path, "-98304", j, &n);
  }
  // welche Filamente werden benutzt? Gewicht > 0, sonst referenced_tools, sonst alle
  bool any_g = false;
  for (int i = 0; i < n && i < JI_MAX; i++) if (j->f[i].grams > 0.001f) any_g = true;
  cJSON *rt = obj(md, "referenced_tools");
  for (int i = 0; i < n && i < JI_MAX; i++) j->f[i].used = any_g ? j->f[i].grams > 0.001f : !cJSON_IsArray(rt);
  if (!any_g && cJSON_IsArray(rt)) {
    cJSON *t;
    cJSON_ArrayForEach(t, rt) if (cJSON_IsNumber(t) && t->valueint >= 0 && t->valueint < JI_MAX) {
      j->f[t->valueint].used = true;
      if (t->valueint >= n) n = t->valueint + 1;
    }
  }
  if (n > JI_MAX) n = JI_MAX;
  j->n = n;
  cJSON_Delete(o);
  pthread_mutex_lock(&d_lock);
  free(pub_ji);
  pub_ji = j;
  pthread_mutex_unlock(&d_lock);
}

// ---------------------------------------------------------------- PrintDock

static pd_t pd;               // gehört dem Thread
static char pd_key[80], pd_printer[48];
static time_t pd_pair_checked;

// Kopplung: entweder fest in config.json oder als Datei, die PrintDock in die Klipper-Konfiguration legt
static void pd_read_pairing(void) {
  if (g_cfg.pd_url[0] && g_cfg.pd_printer[0]) {
    pd.paired = true;
    scpy(pd.url, sizeof pd.url, g_cfg.pd_url);
    scpy(pd_key, sizeof pd_key, g_cfg.pd_key);
    scpy(pd_printer, sizeof pd_printer, g_cfg.pd_printer);
    return;
  }
  char url[512];
  snprintf(url, sizeof url, "%s/server/files/config/printdock-screen.json", mr_base());
  http_res_t r = http_request("GET", url, NULL, NULL, 5000);
  if (r.status == 404) pd.paired = false;
  if (r.status == 200) {
    cJSON *o = cJSON_Parse(r.body);
    const char *u = str(o, "url"), *k = str(o, "key"), *p = str(o, "printerId");
    if (u && p) {
      if (!pd.paired || strcmp(pd.url, u) || strcmp(pd_printer, p)) pds_log("printdock: gekoppelt mit %s (Drucker %s)", u, p);
      pd.paired = true;
      scpy(pd.url, sizeof pd.url, u);
      scpy(pd_key, sizeof pd_key, k);
      scpy(pd_printer, sizeof pd_printer, p);
    }
    cJSON_Delete(o);
  }
  http_free(&r);
  size_t n = strlen(pd.url);
  while (n && pd.url[n - 1] == '/') pd.url[--n] = 0;
}

static uint32_t hexcolor(const char *s) {
  if (!s) return 0x888888;
  if (*s == '#') s++;
  return (uint32_t)strtoul(s, NULL, 16) & 0xFFFFFF;
}

static void pd_parse(cJSON *o) {
  pd.njobs = pd.nspools = pd.nslots = pd.ntasks = 0;
  scpy(pd.name, sizeof pd.name, str(obj(o, "printer"), "name"));
  pd.plate_check = cJSON_IsTrue(obj(o, "plateCheck"));
  scpy(pd.update_ver, sizeof pd.update_ver, str(obj(o, "screenUpdate"), "version"));
  cJSON *a, *it;
  a = obj(o, "spools");
  cJSON_ArrayForEach(it, a) {
    if (pd.nspools >= (int)(sizeof pd.spools / sizeof *pd.spools)) break;
    pd_spool_t *s = &pd.spools[pd.nspools++];
    scpy(s->id, sizeof s->id, str(it, "id"));
    scpy(s->nr, sizeof s->nr, str(it, "nr"));
    scpy(s->material, sizeof s->material, str(it, "material"));
    scpy(s->brand, sizeof s->brand, str(it, "brand"));
    scpy(s->color_name, sizeof s->color_name, str(it, "colorName"));
    s->color = hexcolor(str(it, "color"));
    s->remaining = (int)num(it, "remaining", 0);
  }
  a = obj(o, "slots");
  cJSON_ArrayForEach(it, a) {
    if (pd.nslots >= (int)(sizeof pd.slots / sizeof *pd.slots)) break;
    pd_slot_t *s = &pd.slots[pd.nslots++];
    scpy(s->key, sizeof s->key, str(it, "key"));
    scpy(s->label, sizeof s->label, str(it, "label"));
    s->spool = -1;
    const char *sid = str(obj(it, "spool"), "id");
    if (sid) {
      for (int i = 0; i < pd.nspools; i++) if (!strcmp(pd.spools[i].id, sid)) s->spool = i;
      if (s->spool < 0 && pd.nspools < (int)(sizeof pd.spools / sizeof *pd.spools)) {
        cJSON *sp = obj(it, "spool");
        pd_spool_t *x = &pd.spools[pd.nspools];
        scpy(x->id, sizeof x->id, sid);
        scpy(x->nr, sizeof x->nr, str(sp, "nr"));
        scpy(x->material, sizeof x->material, str(sp, "material"));
        scpy(x->brand, sizeof x->brand, str(sp, "brand"));
        scpy(x->color_name, sizeof x->color_name, str(sp, "colorName"));
        x->color = hexcolor(str(sp, "color"));
        x->remaining = (int)num(sp, "remaining", 0);
        s->spool = pd.nspools++;
      }
    }
  }
  a = obj(o, "queue");
  cJSON_ArrayForEach(it, a) {
    if (pd.njobs >= (int)(sizeof pd.jobs / sizeof *pd.jobs)) break;
    pd_job_t *j = &pd.jobs[pd.njobs++];
    memset(j, 0, sizeof *j);
    scpy(j->id, sizeof j->id, str(it, "id"));
    char nm[160];
    display_name(str(it, "name") ? str(it, "name") : "Auftrag", nm, sizeof nm);
    char *x = strstr(nm, ".gcode"); // „teil.gcode.3mf“ → „teil“
    if (x) *x = 0;
    scpy(j->name, sizeof j->name, nm);
    scpy(j->order, sizeof j->order, str(it, "order"));
    scpy(j->status, sizeof j->status, str(it, "status"));
    scpy(j->wait, sizeof j->wait, str(it, "wait"));
    j->est = (float)num(it, "estimatedSec", 0);
    j->mine = cJSON_IsTrue(obj(it, "mine"));
    cJSON *m;
    cJSON_ArrayForEach(m, obj(it, "materials")) {
      const char *ty = str(m, "type");
      if (ty && *ty && !strstr(j->materials, ty)) {
        size_t l = strlen(j->materials);
        snprintf(j->materials + l, sizeof j->materials - l, "%s%s", l ? " · " : "", ty);
      }
      j->grams += (float)num(m, "grams", 0);
      if (j->ncolors < 4 && str(m, "color")) j->colors[j->ncolors++] = hexcolor(str(m, "color"));
    }
  }
  a = obj(o, "maintenance");
  cJSON_ArrayForEach(it, a) {
    if (pd.ntasks >= (int)(sizeof pd.tasks / sizeof *pd.tasks)) break;
    pd_task_t *t = &pd.tasks[pd.ntasks++];
    scpy(t->id, sizeof t->id, str(it, "id"));
    scpy(t->title, sizeof t->title, str(it, "title"));
    scpy(t->state, sizeof t->state, str(it, "state"));
    scpy(t->unit, sizeof t->unit, str(it, "unit"));
    t->remaining = (float)num(it, "remaining", 0);
    t->ratio = (int)num(it, "ratio", 0);
  }
}

static http_res_t pd_call(const char *method, const char *path, const char *body) {
  char url[512], hdr[160];
  snprintf(url, sizeof url, "%s/api/screen/%s%s", pd.url, pd_printer, path);
  if (pd_key[0]) snprintf(hdr, sizeof hdr, "X-Api-Key: %s\r\nX-Screen-Version: %s\r\n", pd_key, PDS_VERSION);
  else snprintf(hdr, sizeof hdr, "X-Screen-Version: %s\r\n", PDS_VERSION);
  return http_request_ex(method, url, body, body ? "application/json" : NULL, hdr, 8000);
}

static void pd_error_text(http_res_t *r, char *out, size_t n) {
  cJSON *o = r->body ? cJSON_Parse(r->body) : NULL;
  const char *e = str(o, "error");
  if (e) snprintf(out, n, "%s", e);
  else if (!r->status) snprintf(out, n, "PrintDock nicht erreichbar");
  else snprintf(out, n, "PrintDock meldet Fehler %d", r->status);
  cJSON_Delete(o);
}

static void pd_publish(void) {
  pd_t *copy = malloc(sizeof *copy);
  memcpy(copy, &pd, sizeof pd);
  pthread_mutex_lock(&d_lock);
  free(pub_pd);
  pub_pd = copy;
  pd_paired_s = pd.paired;
  pd_online_s = pd.online;
  scpy(pd_name_s, sizeof pd_name_s, pd.name);
  pthread_mutex_unlock(&d_lock);
}

static void pd_sync(void) {
  time_t now = time(NULL);
  if (!pd.paired || now - pd_pair_checked >= 60) {
    pd_pair_checked = now;
    pd_read_pairing();
  }
  if (!pd.paired) {
    pd.online = false;
    pd_publish();
    return;
  }
  // ausstehende Aktionen zuerst
  for (;;) {
    pd_act_t a;
    pthread_mutex_lock(&d_lock);
    bool has = nacts > 0;
    if (has) {
      a = acts[0];
      memmove(acts, acts + 1, sizeof(pd_act_t) * (--nacts));
    }
    pthread_mutex_unlock(&d_lock);
    if (!has) break;
    cJSON *b = cJSON_CreateObject();
    const char *path = "";
    const char *ok_text = "";
    if (a.kind == 'S') {
      cJSON_AddStringToObject(b, "itemId", a.a);
      cJSON_AddBoolToObject(b, "plateConfirmed", a.flag);
      path = "/start";
      ok_text = "Auftrag gestartet";
    } else if (a.kind == 'A') {
      cJSON_AddStringToObject(b, "key", a.a);
      if (a.b[0]) cJSON_AddStringToObject(b, "spoolId", a.b);
      else cJSON_AddNullToObject(b, "spoolId");
      path = "/assign";
      ok_text = a.b[0] ? "Spule zugeordnet" : "Spule entfernt";
    } else if (a.kind == 'P') {
      cJSON_AddBoolToObject(b, "clear", true);
      path = "/plate";
      ok_text = "Platte als frei gemeldet";
    } else if (a.kind == 'M') {
      cJSON_AddStringToObject(b, "taskId", a.a);
      path = "/maint";
      ok_text = "Wartung abgehakt";
    }
    char *body = cJSON_PrintUnformatted(b);
    cJSON_Delete(b);
    http_res_t r = pd_call("POST", path, body);
    free(body);
    char msg[120];
    if (r.status == 200) scpy(msg, sizeof msg, ok_text);
    else pd_error_text(&r, msg, sizeof msg);
    if (r.status != 200) pds_log("printdock: %s -> %d %.200s", path, r.status, r.body ? r.body : "");
    http_free(&r);
    pthread_mutex_lock(&d_lock);
    scpy(pd_msg, sizeof pd_msg, msg);
    pthread_mutex_unlock(&d_lock);
  }
  http_res_t r = pd_call("GET", "", NULL);
  bool was = pd.online;
  if (r.status == 200) {
    cJSON *o = cJSON_Parse(r.body);
    if (o) {
      pd_parse(o);
      pd.online = true;
      pd.err[0] = 0;
      pd.synced = now;
    }
    cJSON_Delete(o);
  } else {
    pd.online = false;
    pd_error_text(&r, pd.err, sizeof pd.err);
  }
  if (was != pd.online) pds_log("printdock: %s%s%s", pd.online ? "verbunden" : "NICHT erreichbar", pd.online ? "" : " – ", pd.online ? "" : pd.err);
  http_free(&r);
  pd_publish();
}

// Neue Version aus PrintDock holen, mit dem Installer aus dem Paket einspielen und neu einhängen.
// Danach beendet sich die Oberfläche (data_update_state == 2), lmd startet sie mit dem neuen Programm.
static void pd_do_update(void) {
  if (!pd.paired) return upd_set(-1, "Nicht mit PrintDock gekoppelt");
  char url[512], hdr[160];
  snprintf(url, sizeof url, "%s/api/screen/%s/package", pd.url, pd_printer);
  snprintf(hdr, sizeof hdr, "X-Api-Key: %s\r\nX-Screen-Version: %s\r\n", pd_key, PDS_VERSION);
  http_res_t r = http_request_ex("GET", url, NULL, NULL, pd_key[0] ? hdr : NULL, 120000);
  if (r.status != 200 || r.len < 100000 || (unsigned char)r.body[0] != 0x1f || (unsigned char)r.body[1] != 0x8b) {
    char m[120];
    if (r.status == 200) snprintf(m, sizeof m, "Paket aus PrintDock ist beschädigt");
    else pd_error_text(&r, m, sizeof m);
    http_free(&r);
    return upd_set(-1, m);
  }
  mkdir("/tmp/pds-update", 0755);
  FILE *f = fopen("/tmp/pds-update/pkg.tgz", "wb");
  bool ok = f && fwrite(r.body, 1, r.len, f) == r.len;
  if (f) fclose(f);
  http_free(&r);
  if (!ok) return upd_set(-1, "Paket ließ sich nicht speichern");
  upd_set(1, "Wird installiert …");
  // Installer aus dem neuen Paket benutzen; danach das neue Programm über /usr/bin/gui legen
  const char *cmd =
    "cd /tmp/pds-update && rm -rf printdock-screen && tar -xzf pkg.tgz && sh printdock-screen/install.sh /tmp/pds-update/pkg.tgz >/tmp/pds-update/log 2>&1"
    " && (umount -l /usr/bin/gui 2>/dev/null; mount -o ro --bind /userdata/printdock-screen/printdock-screen /usr/bin/gui)"
    " >>/tmp/pds-update/log 2>&1";
  int rc = system(cmd);
  if (rc != 0) {
    char m[160] = "Installation fehlgeschlagen";
    FILE *lf = fopen("/tmp/pds-update/log", "r");
    if (lf) {
      char line[140], last[140] = "";
      while (fgets(line, sizeof line, lf))
        if (line[0] != '\n') scpy(last, sizeof last, line);
      fclose(lf);
      last[strcspn(last, "\r\n")] = 0;
      if (last[0]) snprintf(m, sizeof m, "Installation fehlgeschlagen: %s", last);
    }
    return upd_set(-1, m);
  }
  upd_set(2, "Installiert – PrintDock Screen startet neu");
}

// ---------------------------------------------------------------- Thread

static void *data_main(void *arg) {
  (void)arg;
  time_t last_pd = 0;
  for (;;) {
    pthread_mutex_lock(&d_lock);
    if (!want_files && !want_hist && !want_info && !want_pd && !want_ji && !want_cam && !want_con && !want_upd) {
      struct timespec ts;
      clock_gettime(CLOCK_REALTIME, &ts);
      ts.tv_sec += 2;
      pthread_cond_timedwait(&d_cond, &d_lock, &ts);
    }
    bool f = want_files, h = want_hist, i = want_info, p = want_pd, ji = want_ji, cam = want_cam, con = want_con;
    int cw = cam_w, ch = cam_h;
    bool up = want_upd;
    want_cam = want_con = want_upd = false;
    char jp[160];
    scpy(jp, sizeof jp, ji_path);
    want_files = want_hist = want_info = want_pd = want_ji = false;
    pthread_mutex_unlock(&d_lock);
    if (ji) load_jobinfo(jp); // zuerst: darauf wartet jemand
    if (up) pd_do_update();
    if (con) load_console();
    if (cam) load_camera(cw, ch);
    time_t now = time(NULL);
    if (p || now - last_pd >= 20) {
      last_pd = now;
      pd_sync();
    }
    static time_t last_kp;
    if (kinpos != 1 && now - last_kp >= 30) {
      last_kp = now;
      load_kinpos();
    }
    if (f) load_files();
    if (h) load_history();
    if (i) load_info();
  }
  return NULL;
}

void data_start(void) {
  pthread_t t;
  pthread_create(&t, NULL, data_main, NULL);
  pthread_detach(t);
}

// Simulator: fertige Daten einspielen (ohne Thread)
void data_sim_inject(files_t *f, history_t *h, pd_t *p, devinfo_t *i) {
  pthread_mutex_lock(&d_lock);
  if (f) pub_files = f;
  if (h) pub_history = h;
  if (p) {
    pub_pd = p;
    pd_paired_s = p->paired;
    pd_online_s = p->online;
    scpy(pd_name_s, sizeof pd_name_s, p->name);
  }
  if (i) pub_info = i;
  pthread_mutex_unlock(&d_lock);
}
