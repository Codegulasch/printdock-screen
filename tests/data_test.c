// Test der Hintergrund-Daten (Dateien, Verlauf, Geräteinfo, PrintDock) gegen tests/fake_moonraker.py
#include <stdarg.h>
#include <stdio.h>
#include <string.h>
#include <unistd.h>
#include "config.h"
#include "data.h"
#include "moonraker.h"
#include "state.h"
#include <stdlib.h>
state_t g_state;

config_t g_cfg;
void pds_log(const char *fmt, ...) { va_list a; va_start(a, fmt); vprintf(fmt, a); va_end(a); putchar(10); }
int main(int argc, char **argv) {
  pthread_mutex_init(&g_state.lock, NULL);
  lv_init(); // für das Dekodieren der Vorschaubilder
  mr_start(argc > 1 ? argv[1] : "http://127.0.0.1:17125", NULL);
  data_start();
  data_want_files(); data_want_history(); data_want_info(); data_want_pd();
  files_t *f = NULL; history_t *h = NULL; devinfo_t *i = NULL; pd_t *p = NULL;
  for (int t = 0; t < 60 && (!f || !h || !i || !p); t++) {
    usleep(100000);
    if (!f) f = data_take_files();
    if (!h) h = data_take_history();
    if (!i) i = data_take_info();
    if (!p) p = data_take_pd();
  }
  if (f) for (int k = 0; k < f->n; k++) printf("datei %s | %s | %.0fs %.1fg %s | thumb %d %dx%d\n", f->items[k].path, f->items[k].name, f->items[k].est_time, f->items[k].weight_g, f->items[k].materials, f->items[k].thumb.ok, f->items[k].thumb.dsc.header.w, f->items[k].thumb.dsc.header.h);
  if (h) for (int k = 0; k < h->n; k++) printf("verlauf %s %s %.0fs exists=%d thumb=%d\n", h->items[k].name, h->items[k].status, h->items[k].duration, h->items[k].exists, h->items[k].thumb.ok);
  if (i) printf("info %s / %s / %s / frei %.1f GB\n", i->host, i->klipper, i->moonraker, i->disk_free / 1e9);
  if (p) {
    printf("printdock paired=%d online=%d name=%s err=%s jobs=%d spools=%d slots=%d tasks=%d\n", p->paired, p->online, p->name, p->err, p->njobs, p->nspools, p->nslots, p->ntasks);
    for (int k = 0; k < p->njobs; k++) printf("  auftrag %s | %s | %s | %.0fs | %s\n", p->jobs[k].name, p->jobs[k].status, p->jobs[k].materials, p->jobs[k].est, p->jobs[k].order);
    for (int k = 0; k < p->nslots; k++) printf("  platz %s -> %s\n", p->slots[k].key, p->slots[k].spool >= 0 ? p->spools[p->slots[k].spool].nr : "-");
    for (int k = 0; k < p->ntasks; k++) printf("  wartung %s %s\n", p->tasks[k].title, p->tasks[k].state);
    if (p->online && p->nslots && p->nspools) {
      // Spule umhängen und wieder zurück
      const char *orig = p->slots[0].spool >= 0 ? p->spools[p->slots[0].spool].id : NULL;
      data_pd_assign(p->slots[0].key, NULL);
      char msg[120] = "";
      for (int t = 0; t < 50 && !data_pd_message(msg, sizeof msg); t++) usleep(100000);
      printf("aktion: %s\n", msg);
      pd_t *p2 = NULL;
      for (int t = 0; t < 50 && !(p2 = data_take_pd()); t++) usleep(100000);
      if (p2) printf("  platz %s danach -> %s\n", p2->slots[0].key, p2->slots[0].spool >= 0 ? p2->spools[p2->slots[0].spool].nr : "-");
      if (orig) data_pd_assign(p->slots[0].key, orig);
      for (int t = 0; t < 50 && !data_pd_message(msg, sizeof msg); t++) usleep(100000);
      printf("aktion: %s\n", msg);
    }
  }
  data_want_jobinfo("teile/Halterung_v3.gcode");
  jobinfo_t *ji = NULL;
  for (int t = 0; t < 50 && !(ji = data_take_jobinfo()); t++) usleep(100000);
  if (ji) {
    printf("druck vorbereiten: ok=%d n=%d est=%.0f\n", ji->ok, ji->n, ji->est);
    for (int k = 0; k < ji->n; k++) printf("  F%d %s #%06X %.1fg %d°C flow %.2f used=%d\n", k + 1, ji->f[k].type, ji->f[k].color, ji->f[k].grams, ji->f[k].temp, ji->f[k].flow, ji->f[k].used);
  }
  return 0;
}
