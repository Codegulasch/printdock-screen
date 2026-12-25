#include "bild.h"
#include <math.h>
#include <stdlib.h>
#include <string.h>
#include "farben.h"

struct bild { int w, h; uint32_t *px; lv_image_dsc_t dsc; };
#define COS30 0.8660254f
#define N 3 // Unterteilung je Bildpunkt und Richtung

static void frei_cb(lv_event_t *e) {
  bild_t *b = lv_event_get_user_data(e);
  lv_image_cache_drop(&b->dsc);
  free(b->px);
  free(b);
}
lv_obj_t *bild_neu(lv_obj_t *parent, int w, int h, bild_t **out) {
  bild_t *b = calloc(1, sizeof *b);
  b->w = w;
  b->h = h;
  b->px = calloc((size_t)w * h, 4);
  b->dsc.header.magic = LV_IMAGE_HEADER_MAGIC;
  b->dsc.header.cf = LV_COLOR_FORMAT_ARGB8888;
  b->dsc.header.w = w;
  b->dsc.header.h = h;
  b->dsc.header.stride = w * 4;
  b->dsc.data = (const uint8_t *)b->px;
  b->dsc.data_size = (uint32_t)(w * h * 4);
  lv_obj_t *o = lv_image_create(parent);
  lv_image_set_src(o, &b->dsc);
  lv_obj_add_event_cb(o, frei_cb, LV_EVENT_DELETE, b);
  *out = b;
  return o;
}
void bild_leeren(bild_t *b) { memset(b->px, 0, (size_t)b->w * b->h * 4); }

uint32_t *bild_punkte(bild_t *b) { return b->px; }

// Farbe mit Deckung 0..1 über den Bildpunkt legen
static void punkt(bild_t *b, int x, int y, uint32_t c, float a) {
  if (a <= 0 || x < 0 || y < 0 || x >= b->w || y >= b->h) return;
  uint32_t *p = &b->px[y * b->w + x];
  float da = (*p >> 24) / 255.f, oa = a + da * (1 - a);
  uint32_t o = (uint32_t)(oa * 255 + .5f) << 24;
  for (int s = 0; s <= 16; s += 8) o |= (uint32_t)(((c >> s & 255) * a + (*p >> s & 255) * da * (1 - a)) / oa + .5f) << s;
  *p = o;
}
static bool innen(const pkt_t *p, int n, float x, float y) {
  bool in = false;
  for (int i = 0, j = n - 1; i < n; j = i++)
    if ((p[i].y > y) != (p[j].y > y) && x < (p[j].x - p[i].x) * (y - p[i].y) / (p[j].y - p[i].y) + p[i].x) in = !in;
  return in;
}
static float strecke(const pkt_t *a, const pkt_t *b, float x, float y) {
  float dx = b->x - a->x, dy = b->y - a->y, l = dx * dx + dy * dy, t = l > 0 ? ((x - a->x) * dx + (y - a->y) * dy) / l : 0;
  t = t < 0 ? 0 : t > 1 ? 1 : t;
  return hypotf(x - a->x - t * dx, y - a->y - t * dy);
}
static void grenzen(const pkt_t *p, int n, float rand, int *x0, int *y0, int *x1, int *y1) {
  float a = 1e9f, b = 1e9f, c = -1e9f, d = -1e9f;
  for (int i = 0; i < n; i++) a = fminf(a, p[i].x), b = fminf(b, p[i].y), c = fmaxf(c, p[i].x), d = fmaxf(d, p[i].y);
  *x0 = (int)floorf(a - rand), *y0 = (int)floorf(b - rand), *x1 = (int)ceilf(c + rand), *y1 = (int)ceilf(d + rand);
}
void bild_flaeche(bild_t *b, const pkt_t *p, int n, uint32_t c) {
  int x0, y0, x1, y1;
  grenzen(p, n, 1, &x0, &y0, &x1, &y1);
  for (int y = y0; y <= y1; y++)
    for (int x = x0; x <= x1; x++) {
      int k = 0;
      for (int i = 0; i < N * N; i++) k += innen(p, n, x + (i % N + .5f) / N, y + (i / N + .5f) / N);
      punkt(b, x, y, c, k / (float)(N * N));
    }
}
void bild_linie(bild_t *b, const pkt_t *p, int n, float d, uint32_t c) {
  int x0, y0, x1, y1;
  grenzen(p, n, d, &x0, &y0, &x1, &y1);
  for (int y = y0; y <= y1; y++)
    for (int x = x0; x <= x1; x++) {
      float m = 1e9f;
      for (int i = 0; i + 1 < n; i++) m = fminf(m, strecke(&p[i], &p[i + 1], x + .5f, y + .5f));
      float a = d / 2 + .5f - m;
      punkt(b, x, y, c, a > 1 ? 1 : a);
    }
}
void bild_streifen(bild_t *b, int y, int h, const uint32_t *farbe, int n) {
  float r = h / 2.f;
  for (int j = 0; j < h; j++)
    for (int x = 0; x < n; x++) {
      float mx = x + .5f < r ? r : x + .5f > n - r ? n - r : x + .5f, a = r + .5f - hypotf(x + .5f - mx, j + .5f - r);
      punkt(b, x, y + j, farbe[x], a > 1 ? 1 : a);
    }
}
void bild_pfeil(bild_t *b, const pkt_t *p, int n, float d, uint32_t c) {
  bild_linie(b, p, n, d, c);
  pkt_t z = p[n - 1], v = p[n - 2];
  float l = hypotf(z.x - v.x, z.y - v.y);
  if (l < .01f) return;
  float ux = (z.x - v.x) / l, uy = (z.y - v.y) / l, s = d * 1.7f;
  pkt_t t[3] = { { z.x + ux * s * 1.5f, z.y + uy * s * 1.5f }, { z.x - uy * s, z.y + ux * s }, { z.x + uy * s, z.y - ux * s } };
  bild_flaeche(b, t, 3, c);
}
void bild_ellipse(bild_t *b, float x, float y, float rx, float ry, uint32_t c) {
  pkt_t p[40];
  for (int i = 0; i < 40; i++) p[i] = (pkt_t){ x + rx * cosf(i * .15708f), y + ry * sinf(i * .15708f) };
  bild_flaeche(b, p, 40, c);
}
void bild_quader(bild_t *b, float x, float y, float a, float t, float h, uint32_t c) {
  float ax = a * COS30, ay = a * .5f, tx = -t * COS30, ty = t * .5f;
  pkt_t o[4] = { { x, y }, { x + ax, y + ay }, { x + ax + tx, y + ay + ty }, { x + tx, y + ty } };
  pkt_t l[4] = { o[3], o[2], { o[2].x, o[2].y + h }, { o[3].x, o[3].y + h } };
  pkt_t r[4] = { o[2], o[1], { o[1].x, o[1].y + h }, { o[2].x, o[2].y + h } };
  bild_flaeche(b, l, 4, farbe_mix(c, 0, 14));
  bild_flaeche(b, r, 4, farbe_mix(c, 0, 36));
  bild_flaeche(b, o, 4, farbe_mix(c, 0xFFFFFF, 24));
}

// Scheibe mit Halbmesser r, von Tiefe a bis b nach hinten gezogen. 0 daneben, 1 Vorderseite, 2 Mantel (dann ton 0 dunkel .. 1 hell)
static int walze(float u, float v, float r, float a, float b, float *ton) {
  float p = u - a, q = v + a;
  if (p * p + q * q <= r * r) return 1;
  // (u-z)² + (v+z)² = r² nach der kleinsten Tiefe z auflösen
  float m = (u - v) / 2, k = m * m - (u * u + v * v - r * r) / 2;
  if (k < 0) return 0;
  float z = m - sqrtf(k);
  if (z < a || z > b) return 0;
  float o = fmaxf(0, -(v + z)), s = fmaxf(0, u - z);
  *ton = o * o + s * s > 0 ? o * o / (o * o + s * s) : 0;
  return 2;
}
static uint32_t mantel(uint32_t c, float t) { return farbe_mix(farbe_mix(c, 0, 34), farbe_mix(c, 0xFFFFFF, 34), (int)(t * 100)); }
static bool spule_farbe(float u, float v, uint32_t fil, float r, uint32_t *c) {
  const uint32_t g = 0xDADBD6, kern = 0xC4C6C0;
  float t = 0;
  int w = walze(u, v, 82, 0, 5, &t);
  if (w == 2) return *c = mantel(g, t), true;
  if (w == 1) { // Vorderseite mit Nabe und drei Fenstern
    float d = hypotf(u, v), grad = atan2f(v, u) * 57.29578f + 90;
    if (grad < 0) grad += 360;
    grad = fmodf(grad, 120);
    bool loch = d < 20 || (d > 33 && d < 72 && grad > 9 && grad < 111);
    if (!loch) return *c = g, true;
  }
  w = walze(u, v, r, 5, 46, &t);
  if (w) return *c = w == 1 ? fil : mantel(fil, t), true;
  w = walze(u, v, 82, 46, 51, &t);
  if (w) return *c = w == 1 ? farbe_mix(g, kern, 40) : mantel(g, t), true;
  return false;
}
// Unterschied zweier Farben je Kanal, 256 = nur einer der beiden Punkte liegt auf der Spule
static int abstand(uint32_t a, uint32_t b) {
  if ((a ^ b) >> 24) return 256;
  int m = 0;
  for (int s = 0; s <= 16; s += 8) m = LV_MAX(m, abs((int)(a >> s & 255) - (int)(b >> s & 255)));
  return m;
}
void bild_spule(bild_t *b, float x, float y, float w, uint32_t farbe, float voll, bool leer) {
  float f = 190 / w, r = leer ? 30 : 34 + 44 * (voll < 0 ? 0 : voll > 1 ? 1 : voll);
  if (leer) farbe = 0xC4C6C0;
  int x0 = (int)floorf(x), y0 = (int)floorf(y), x1 = (int)ceilf(x + w), y1 = (int)ceilf(y + w * 1.14f), bw = x1 - x0;
  // Erst die Mitte jedes Bildpunkts, danach nur die Kanten fein: das meiste ist einfarbig
  uint32_t *zeile = calloc((size_t)(bw + 2) * 3, 4);
  if (!zeile) return;
  uint32_t *z[3] = { zeile + 1, zeile + bw + 3, zeile + 2 * bw + 5 };
  for (int py = y0 - 1; py < y1; py++) {
    uint32_t *t = z[0];
    z[0] = z[1], z[1] = z[2], z[2] = t;
    for (int i = 0; i < bw; i++) { // Zeile darunter
      float sx = (x0 + i + .5f - x) * f - 73, sy = (py + 1.5f - y) * f - 120, u = sx / COS30;
      uint32_t c;
      z[2][i] = spule_farbe(u, sy - u / 2, farbe, r, &c) ? c | 0xFF000000 : 0;
    }
    if (py < y0) continue;
    for (int i = 0; i < bw; i++) {
      uint32_t m = z[1][i];
      if (abstand(m, z[1][i - 1]) < 14 && abstand(m, z[1][i + 1]) < 14 && abstand(m, z[0][i]) < 14 && abstand(m, z[2][i]) < 14) {
        if (m) punkt(b, x0 + i, py, m & 0xFFFFFF, 1);
        continue;
      }
      float s[3] = { 0 };
      int k = 0;
      for (int j = 0; j < N * N; j++) {
        float sx = (x0 + i + (j % N + .5f) / N - x) * f - 73, sy = (py + (j / N + .5f) / N - y) * f - 120, u = sx / COS30;
        uint32_t c;
        if (!spule_farbe(u, sy - u / 2, farbe, r, &c)) continue;
        k++;
        s[0] += c >> 16 & 255, s[1] += c >> 8 & 255, s[2] += c & 255;
      }
      if (k) punkt(b, x0 + i, py, (uint32_t)(s[0] / k) << 16 | (uint32_t)(s[1] / k) << 8 | (uint32_t)(s[2] / k), k / (float)(N * N));
    }
  }
  free(zeile);
}

void bild_foto(bild_t *b, const lv_image_dsc_t *q, int x, int y, int w, int h) {
  int qw = q->header.w, qh = q->header.h, st = q->header.stride ? q->header.stride / 4 : qw;
  if (qw <= 0 || qh <= 0 || !q->data || q->header.cf != LV_COLOR_FORMAT_ARGB8888) return;
  float f = fmaxf(qw / (float)w, qh / (float)h);
  int zw = (int)(qw / f), zh = (int)(qh / f);
  const uint32_t *d = (const uint32_t *)q->data;
  for (int j = 0; j < zh; j++)
    for (int i = 0; i < zw; i++) {
      float s[4] = { 0 };
      int n = 0, y1 = (int)ceilf((j + 1) * f), x1 = (int)ceilf((i + 1) * f);
      for (int v = (int)(j * f); v < y1 && v < qh; v++)
        for (int u = (int)(i * f); u < x1 && u < qw; u++, n++) {
          uint32_t p = d[v * st + u];
          float a = p >> 24;
          s[0] += a, s[1] += a * (p >> 16 & 255), s[2] += a * (p >> 8 & 255), s[3] += a * (p & 255);
        }
      if (n && s[0] > 0) punkt(b, x + (w - zw) / 2 + i, y + (h - zh) / 2 + j, (uint32_t)(s[1] / s[0]) << 16 | (uint32_t)(s[2] / s[0]) << 8 | (uint32_t)(s[3] / s[0]), s[0] / n / 255);
    }
}
