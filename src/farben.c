// Leitet aus einer Akzentfarbe alle Töne ab. Dieselbe Rechnung steht in design/farben.mjs.
#include "farben.h"
#include <math.h>

akzent_t g_akz = { F_AKZENT_STANDARD, F_AKZENT_STANDARD, 0xFFFFFF, 0xFFFFFF };
const akzent_wahl_t akzent_liste[F_AKZENTE] = F_AKZENT_LISTE;

uint32_t farbe_mix(uint32_t a, uint32_t b, int p) {
  uint32_t o = 0;
  for (int s = 16; s >= 0; s -= 8) o |= (((a >> s & 255) * (100 - p) + (b >> s & 255) * p + 50) / 100) << s;
  return o;
}
static double lin(uint32_t v) {
  double x = v / 255.0;
  return x <= 0.04045 ? x / 12.92 : pow((x + 0.055) / 1.055, 2.4);
}
static double auf_weiss(uint32_t c) { return 1.05 / (0.2126 * lin(c >> 16 & 255) + 0.7152 * lin(c >> 8 & 255) + 0.0722 * lin(c & 255) + 0.05); }
static uint32_t bis(uint32_t c, double soll, int p) { // so lange abdunkeln, bis weiße Schrift lesbar ist
  while (p < 100 && auf_weiss(farbe_mix(c, 0, p)) < soll) p += 2;
  return farbe_mix(c, 0, p);
}
void akzent_setzen(uint32_t farbe) {
  g_akz.akzent = bis(farbe & 0xFFFFFF, 4.5, 0);
  g_akz.dunkel = bis(g_akz.akzent, 7, 24);
  g_akz.matt = farbe_mix(g_akz.dunkel, 0xFFFFFF, 80);
  g_akz.zart = farbe_mix(g_akz.akzent, 0xFFFFFF, 88);
}
