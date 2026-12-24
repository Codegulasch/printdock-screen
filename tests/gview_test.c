// Schicht-Ansicht ohne Oberfläche: Datei lesen, Schichten zeichnen, Live-Verfolgung gegen den Moonraker-Ersatz
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>
#include <unistd.h>
#include "../src/gview.h"
#include "../src/moonraker.h"
static const char *base;
const char *mr_base(void) { return base; }
static uint32_t px[GV_PX * GV_PX], seq;
static double now(void) { struct timespec t; clock_gettime(CLOCK_MONOTONIC, &t); return t.tv_sec + t.tv_nsec / 1e9; }
static void save(const char *n) {
  FILE *f = fopen(n, "wb");
  fprintf(f, "P6 %d %d 255\n", GV_PX, GV_PX);
  for (int i = 0; i < GV_PX * GV_PX; i++) fputc(px[i] >> 16, f), fputc(px[i] >> 8, f), fputc(px[i], f);
  fclose(f);
}
static void wait_img(void) { for (int i = 0; i < 3000 && !gv_copy(px, &seq); i++) usleep(2000); }
int main(int c, char **v) { // datei ordner basis
  base = c > 3 ? v[3] : "http://127.0.0.1:9";
  gv_info_t g;
  double t = now();
  gv_open(v[1]);
  do usleep(1000), gv_info(&g); while (!g.state);
  printf("Stand %d, %d Schichten, %.0f ms %s\n", g.state, g.nlayers, (now() - t) * 1000, g.err);
  if (g.state < 0) return 1;
  char n[300];
  wait_img();
  int show[3] = { 0, g.nlayers / 2, g.nlayers - 1 };
  for (int i = 0; i < 3; i++) {
    usleep(50000); gv_copy(px, &seq);
    t = now(); gv_show(show[i]); wait_img(); gv_info(&g);
    printf("Schicht Nr. %d Z %.2f in %.1f ms\n", g.number, g.z, (now() - t) * 1000);
    snprintf(n, sizeof n, "%s/s%d.ppm", v[2], i); save(n);
  }
  gv_show(g.nlayers / 2); wait_img(); gv_zoom(125, 125); wait_img();
  snprintf(n, sizeof n, "%s/s3.ppm", v[2]); save(n);
  gv_zoom(0, 0); wait_img();
  if (c > 3) {
    gv_live(true);
    int bad = 0;
    for (int i = 0; i < 40; i++) { usleep(250000); gv_copy(px, &seq); gv_info(&g); if (!g.live_ok) bad++; if (i % 8 == 0) printf("live %d Nr. %d Punkt %.0f/%.0f\n", g.live_ok, g.number, g.dot_x, g.dot_y); }
    snprintf(n, sizeof n, "%s/s4.ppm", v[2]); save(n);
    printf("ohne Position: %d\n", bad);
  }
  gv_close();
  usleep(20000);
  return 0;
}
