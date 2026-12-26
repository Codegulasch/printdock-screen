// PrintDock Screen – eigene Bedienoberfläche für den Snapmaker U1
// Läuft auf dem U1 als /usr/bin/gui unter lmd (eingehängt über /etc/hooks/lmd.d/40-printdock-screen.sh);
// lmd startet es nach jedem Ende neu. „Snapmaker-Oberfläche“ setzt einen Merker und startet den Drucker neu.
// Aufruf: printdock-screen [--config datei] [--log datei|-] [--touchtest] [--sim ordner] [--version]
#include <errno.h>
#include <fcntl.h>
#include <linux/input.h>
#include <signal.h>
#include <sys/select.h>
#include <sys/stat.h>
#include <stdarg.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>
#include <unistd.h>
#include "config.h"
#include "data.h"
#include "display.h"
#include "farben.h"
#include "lvgl.h"
#include "moonraker.h"
#include "gview.h"
#include "state.h"
#include "ui.h"

state_t g_state;
static volatile sig_atomic_t g_quit;

void pds_log(const char *fmt, ...) {
  char ts[24];
  time_t t = time(NULL);
  strftime(ts, sizeof ts, "%Y-%m-%d %H:%M:%S", localtime(&t));
  va_list ap;
  va_start(ap, fmt);
  fprintf(stderr, "%s ", ts);
  vfprintf(stderr, fmt, ap);
  fputc('\n', stderr);
  va_end(ap);
}

void state_init(void) {
  memset(&g_state, 0, sizeof g_state);
  pthread_mutex_init(&g_state.lock, NULL);
  g_state.active_tool = -1;
  g_state.klippy = KLIPPY_UNKNOWN;
  g_state.camera = -1;
  g_state.light = -1;
  for (int i = 0; i < PDS_TOOLS; i++) g_state.slot[i].weight_g = -1;
}

static uint32_t tick_ms(void) {
  struct timespec ts;
  clock_gettime(CLOCK_MONOTONIC, &ts);
  return (uint32_t)(ts.tv_sec * 1000 + ts.tv_nsec / 1000000);
}

static void on_signal(int s) {
  (void)s;
  g_quit = 1;
}

static void pump(uint32_t ms) {
  uint32_t end = tick_ms() + ms;
  while ((int32_t)(end - tick_ms()) > 0) {
    lv_timer_handler();
    usleep(5000);
  }
}

// ---------------------------------------------------------------- Simulator (Bildschirmfotos ohne Gerät)

static void sim_state(int variant) {
  state_lock();
  g_state.mr_online = true;
  g_state.klippy = KLIPPY_READY;
  g_state.job = variant == 0 ? JOB_PRINTING : JOB_IDLE;
  snprintf(g_state.filename, sizeof g_state.filename, "Halterung_Werkbank_v3.gcode");
  g_state.progress = 0.62f;
  g_state.print_duration = 8400;
  g_state.total_duration = 13440;
  g_state.layer = 142;
  g_state.layer_total = 230;
  float temps[4][2] = { { 214.6f, 215 }, { 170.2f, 170 }, { 26, 0 }, { 25.8f, 0 } };
  for (int i = 0; i < 4; i++) g_state.ext[i] = (heater_t){ temps[i][0], temps[i][1], true };
  g_state.bed = (heater_t){ 60.1f, 60, true };
  g_state.active_tool = 0;
  g_state.homed_xyz = true;
  g_state.has_pos = true;
  g_state.pos[0] = 150, g_state.pos[1] = 120, g_state.pos[2] = 60;
  for (int i = 0; i < 4; i++) g_state.halter[i] = i ? 1 : 2;
  g_state.speed_factor = 1.0f;
  g_state.extrude_factor = 1.0f;
  g_state.z_offset = -0.02f;
  g_state.fan = 1.0f;
  snprintf(g_state.main_state, sizeof g_state.main_state, "%s", variant == 0 ? "PRINTING" : "IDLE");
  for (int i = 0; i < PDS_TOOLS; i++) g_state.feed[i].present = true, g_state.feed[i].detected = i != 2;
  snprintf(g_state.feed[3].state, sizeof g_state.feed[3].state, "%s", variant == 1 ? "load_feeding" : "");
  g_state.wifi = (wifi_t){ .present = true, .up = true, .ifname = "wlan0", .ssid = "Werkstatt", .ip = "192.168.1.50", .dbm = -52, .quality = 82 };
  g_state.camera = 1;
  g_state.light = 1;
  g_state.vib = 2;
  struct { const char *m, *v; uint32_t c; int w; bool tag; } sl[4] = {
    { "PLA Matte", "Snapmaker", 0xFF7A1A, 640, true }, { "PLA", "eSun", 0xFFFFFF, 212, false }, { "PETG HF", "Snapmaker", 0x1B1B1B, 880, true }, { NULL, NULL, 0, -1, false } };
  for (int i = 0; i < 4; i++) {
    slot_t *s = &g_state.slot[i];
    memset(s, 0, sizeof *s);
    s->weight_g = sl[i].w;
    if (!sl[i].m) continue;
    s->loaded = s->exist = true;
    snprintf(s->material, sizeof s->material, "%s", sl[i].m);
    snprintf(s->vendor, sizeof s->vendor, "%s", sl[i].v);
    s->color = sl[i].c;
    s->has_color = true;
    s->from_tag = sl[i].tag;
    snprintf(s->type_raw, sizeof s->type_raw, "%.*s", (int)strcspn(sl[i].m, " "), sl[i].m);
    snprintf(s->sub_raw, sizeof s->sub_raw, "%s", strchr(sl[i].m, ' ') ? strchr(sl[i].m, ' ') + 1 : "");
    snprintf(s->vendor_raw, sizeof s->vendor_raw, "%s", i == 1 ? "Generic" : "Snapmaker");
  }
  if (variant == 2) {
    g_state.klippy = KLIPPY_SHUTDOWN;
    snprintf(g_state.klippy_msg, sizeof g_state.klippy_msg, "MCU 'mcu' shutdown: Timer too close. Mit „Firmware neu starten“ geht es weiter.");
  }
  g_state.revision++;
  state_unlock();
}

// Simulator: Vorschaubild eines „Bauteils“ (Klotz mit Schatten) in der Farbe c
static thumb_t sim_thumb(uint32_t c, int shape) {
  thumb_t t = { 0 };
  int W = 64, H = 64;
  uint8_t *d = calloc(W * H, 4);
  for (int y = 0; y < H; y++)
    for (int x = 0; x < W; x++) {
      bool in = shape == 0 ? (x > 12 && x < 52 && y > 20 && y < 54) : shape == 1 ? ((x - 32) * (x - 32) + (y - 34) * (y - 34) < 22 * 22) : (abs(x - 32) < (y - 8) / 2 + 2 && y > 8 && y < 56);
      bool edge = shape == 0 ? (in && (y < 24)) : shape == 1 ? (in && y < 18) : (in && y < 16);
      if (!in) continue;
      uint32_t col = edge ? ((c >> 1) & 0x7F7F7F) + 0x404040 : c;
      uint8_t *p = d + (y * W + x) * 4;
      p[0] = col & 0xFF, p[1] = (col >> 8) & 0xFF, p[2] = (col >> 16) & 0xFF, p[3] = 255;
    }
  t.dsc.header.magic = LV_IMAGE_HEADER_MAGIC;
  t.dsc.header.cf = LV_COLOR_FORMAT_ARGB8888;
  t.dsc.header.w = W;
  t.dsc.header.h = H;
  t.dsc.header.stride = W * 4;
  t.dsc.data_size = W * H * 4;
  t.dsc.data = d;
  t.ok = true;
  return t;
}

static void sim_data(void) {
  time_t now = time(NULL);
  static const char *fn[6] = { "Halterung_Werkbank_v3.gcode", "Kabelkanal_Deckel.gcode", "Schraubendreher-Ablage.gcode", "Zahnrad_Set_4x.gcode", "Lampenschirm_vase.gcode", "Kalibrierwuerfel.gcode" };
  static const char *mat[6] = { "PLA", "PETG", "PLA · TPU", "PLA", "PLA", "PLA · PETG" };
  static const uint32_t col[6] = { 0x2E7D45, 0x1E88E5, 0xFF7A1A, 0x8A8D91, 0xF2B705, 0xE0607A };
  files_t *f = calloc(1, sizeof *f);
  f->n = 6;
  f->items = calloc(6, sizeof(file_t));
  for (int i = 0; i < 6; i++) {
    file_t *e = &f->items[i];
    snprintf(e->path, sizeof e->path, "%s", fn[i]);
    snprintf(e->name, sizeof e->name, "%s", fn[i]);
    char *dot = strrchr(e->name, '.');
    if (dot) *dot = 0;
    for (char *p = e->name; *p; p++) if (*p == '_') *p = ' ';
    e->modified = now - 3600.0 * (i * 7 + 1);
    e->est_time = 1800 + i * 2700;
    e->weight_g = 18 + i * 23;
    e->layer_h = 0.2f;
    snprintf(e->materials, sizeof e->materials, "%s", mat[i]);
    e->thumb = sim_thumb(col[i], i % 3);
  }
  history_t *h = calloc(1, sizeof *h);
  h->n = 5;
  h->items = calloc(5, sizeof(hist_job_t));
  static const char *hs[5] = { "completed", "completed", "cancelled", "completed", "error" };
  for (int i = 0; i < 5; i++) {
    hist_job_t *e = &h->items[i];
    snprintf(e->path, sizeof e->path, "%s", fn[(i + 1) % 6]);
    snprintf(e->name, sizeof e->name, "%s", f->items[(i + 1) % 6].name);
    snprintf(e->status, sizeof e->status, "%s", hs[i]);
    e->start = now - 3600.0 * (i * 9 + 3);
    e->end = e->start + 4000 + i * 900;
    e->duration = 3900 + i * 850;
    e->filament_mm = 6200 + i * 3100;
    e->exists = i != 3;
    e->thumb = sim_thumb(col[(i + 1) % 6], (i + 1) % 3);
  }
  pd_t *p = calloc(1, sizeof *p);
  p->paired = p->online = true;
  snprintf(p->url, sizeof p->url, "http://192.168.1.20:3080");
  snprintf(p->name, sizeof p->name, "Snapmaker U1");
  p->plate_check = true;
  static const char *jn[4] = { "Gehäuse Deckel", "Zahnrad Set", "Werkstatt-Organizer Fach", "Ersatzteil Halter" };
  static const char *jo[4] = { "A-0042 Gehäuse für Steuerung", "A-0043 Getriebe-Muster", "", "A-0045 Kunde Maier" };
  for (int i = 0; i < 4; i++) {
    pd_job_t *j = &p->jobs[p->njobs++];
    snprintf(j->id, sizeof j->id, "job%d", i);
    snprintf(j->name, sizeof j->name, "%s", jn[i]);
    snprintf(j->order, sizeof j->order, "%s", jo[i]);
    snprintf(j->status, sizeof j->status, "queued");
    j->est = 3600 + i * 1700;
    j->grams = 38 + i * 21;
    j->mine = i != 2;
    snprintf(j->materials, sizeof j->materials, i == 1 ? "PLA · PETG" : "PLA");
    j->colors[j->ncolors++] = col[i];
    if (i == 1) j->colors[j->ncolors++] = 0x1B1B1B;
  }
  static const char *sm[6] = { "PLA", "PLA", "PETG", "PLA", "TPU", "PETG" };
  static const char *sb[6] = { "Snapmaker", "Bambu Lab", "Polymaker", "Generic", "Snapmaker", "eSun" };
  static const char *sc[6] = { "Orange", "Schwarz", "Weiß", "Grün", "Blau", "Transparent" };
  static const uint32_t scol[6] = { 0xFF7A1A, 0x1B1B1B, 0xFFFFFF, 0x2E7D45, 0x1565C0, 0xE8E8E8 };
  for (int i = 0; i < 6; i++) {
    pd_spool_t *s = &p->spools[p->nspools++];
    snprintf(s->id, sizeof s->id, "sp%d", i);
    snprintf(s->nr, sizeof s->nr, "S-%03d", 12 + i);
    snprintf(s->material, sizeof s->material, "%s", sm[i]);
    snprintf(s->brand, sizeof s->brand, "%s", sb[i]);
    snprintf(s->color_name, sizeof s->color_name, "%s", sc[i]);
    s->color = scol[i];
    s->remaining = 820 - i * 110;
  }
  for (int i = 0; i < 4; i++) {
    pd_slot_t *s = &p->slots[p->nslots++];
    snprintf(s->key, sizeof s->key, "T%d", i);
    snprintf(s->label, sizeof s->label, "Werkzeug %d", i + 1);
    s->spool = i == 0 ? 0 : i == 1 ? 2 : -1;
  }
  static const char *tt[3] = { "Druckplatte reinigen", "Werkzeugwechsler prüfen", "Riemen spannen" };
  static const char *ts[3] = { "due", "soon", "ok" };
  for (int i = 0; i < 3; i++) {
    pd_task_t *t = &p->tasks[p->ntasks++];
    snprintf(t->id, sizeof t->id, "t%d", i);
    snprintf(t->title, sizeof t->title, "%s", tt[i]);
    snprintf(t->state, sizeof t->state, "%s", ts[i]);
    snprintf(t->unit, sizeof t->unit, i == 0 ? "Drucke" : "h");
    t->remaining = i == 0 ? 0 : i == 1 ? 12 : 140;
    t->ratio = i == 0 ? 120 : i == 1 ? 88 : 30;
  }
  devinfo_t *inf = calloc(1, sizeof *inf);
  inf->ok = true;
  snprintf(inf->host, sizeof inf->host, "lava");
  snprintf(inf->klipper, sizeof inf->klipper, "v0.12.0-snapmaker-2.1.0");
  snprintf(inf->moonraker, sizeof inf->moonraker, "v0.9.3-1");
  inf->disk_free = 21.4e9;
  inf->disk_total = 27.9e9;
  data_sim_inject(f, h, p, inf);
}

// Ablauf-Test auf dem Entwicklungsrechner: Bettschrauben gegen tests/fake_screws.py
// (PDS_FLOW=http://… ; PDS_ABORT=1 bricht bei der zweiten Schraube ab)
static int run_flow(const char *url) {
  lv_display_t *d = display_sim_create(480, 320);
  (void)d;
  ui_create();
  if (getenv("PDS_KOMFORT")) { // geplanter Start, leise, Stromausfall – ohne Drucker
    sim_state(1);
    int ok = ui_komfort_test();
    puts(ok ? "FERTIG" : "FEHLER");
    return !ok;
  }
  if (getenv("PDS_STEUERN")) { // Richtungen und Grenzen der Handsteuerung – ohne Drucker
    int ok = ui_steuern_test();
    puts(ok ? "FERTIG" : "FEHLER");
    return !ok;
  }
  if (getenv("PDS_ENDLESS")) { // Endless Print: Lage, Fotovergleich, Ablauf und Störungen – ohne Drucker
    sim_state(1);
    int ok = ui_endless_test();
    puts(ok ? "FERTIG" : "FEHLER");
    return !ok;
  }
  mr_start(url, "");
  for (int i = 0; i < 40; i++) pump(50), ui_update(false);
  if (getenv("PDS_ENDLESS_LIVE")) { // Endless Print gegen einen Schein-U1
    int r = 1;
    data_start(); // holt die Kamerabilder
    while (r == 1) pump(50), ui_update(false), ui_sleep_tick(), r = ui_endless_live();
    mr_stop();
    puts(r ? "FEHLER" : "FERTIG");
    return r != 0;
  }
  if (getenv("PDS_EINMESSEN")) { // „Alles einmessen“ gegen tests/fake_einmessen.py
    int r = 0, abbr = atoi(getenv("PDS_EINMESSEN")) == 2;
    data_start(); // holt die Höhenkarte
    ui_show(PAGE_MAINT);
    for (int i = 0; i < 2400 && r != 4; i++) pump(50), ui_update(false), ui_sleep_tick(), r = ui_einmess_step(abbr); // bis 2 min
    mr_stop();
    puts(r == 4 ? "FERTIG" : "HÄNGT");
    return r != 4;
  }
  if (getenv("PDS_BUSY")) { // Anzeige „läuft gerade“
    int ok = ui_busy_test();
    mr_stop();
    puts(ok ? "FERTIG" : "FEHLER");
    return !ok;
  }
  if (getenv("PDS_PAUSE")) { // Pause beim Vorbereiten und wandernde Ruhe-Anzeige
    int ok = ui_pause_test(getenv("PDS_PAUSE"));
    for (int i = 0; i < 40; i++) pump(50);
    mr_stop();
    puts(ok ? "FERTIG" : "FEHLER");
    return !ok;
  }
  if (getenv("PDS_SPOOL")) { // Assistent „Spule wechseln“
    int how = atoi(getenv("PDS_SPOOL")), r = 0;
    for (int i = 0; i < 1600 && r != 4; i++) pump(50), ui_update(false), r = ui_spool_step(how);
    puts(r == 4 ? "FERTIG" : "HÄNGT");
    for (int i = 0; i < 20; i++) pump(50);
    mr_stop();
    return r != 4;
  }
  ui_show(PAGE_MAINT);
  ui_debug_open(30);
  for (int i = 0, last = 0; i < 1600 && last != 4; i++) { // bis 80 s
    pump(50);
    ui_update(false);
    ui_sleep_tick();
    if (i % 10 == 0) last = ui_flow_step(getenv("PDS_ABORT") != NULL);
  }
  for (int i = 0; i < 40; i++) pump(50), ui_update(false);
  mr_stop();
  return 0;
}

static int run_sim(const char *dir) {
  lv_display_t *d = display_sim_create(480, 320);
  ui_splash();
  lv_refr_now(d);
  char p[512];
  snprintf(p, sizeof p, "%s/00-start.ppm", dir);
  display_sim_save(d, p);
  ui_create();
  gv_sim(142, 0.58f);
  static const char *names[PAGE_COUNT] = { "druck", "filament", "auftraege", "steuerung", "wartung", "einstellungen" };
  for (int v = 0; v < 3; v++) {
    sim_state(v);
    for (int i = 0; i < PAGE_COUNT; i++) {
      // Druck: alle Zustände; Steuerung im Bereit-Zustand; sonst die Druck-Variante
      if (i == PAGE_CONTROL ? v != 1 : (v > 0 && i != PAGE_START)) continue;
      ui_show((page_t)i);
      ui_update(true);
      pump(v == 0 && i == PAGE_START ? 1500 : 50);
      ui_update(true);
      lv_refr_now(d);
      snprintf(p, sizeof p, "%s/%d%d-%s%s.ppm", dir, v + 1, i + 1, names[i], v == 1 ? "-bereit" : v == 2 ? "-fehler" : "");
      display_sim_save(d, p);
    }
  }
  // Verbindungs-Übersicht und Filament-Editor
  sim_state(1);
  ui_show(PAGE_FILAMENT);
  static const char *extra[2] = { "verbindungen", "filament-editor" };
  for (int i = 0; i < 2; i++) {
    ui_debug_open(i);
    pump(50);
    lv_refr_now(d);
    snprintf(p, sizeof p, "%s/4%d-%s.ppm", dir, i + 1, extra[i]);
    display_sim_save(d, p);
    ui_debug_open(2);
    pump(50);
  }

  // Mit Dateien, Verlauf und PrintDock
  sim_data();
  struct { int page, what; const char *name; int variant; } shots[] = {
    { PAGE_JOBS, 10, "51-dateien", 1 },        { PAGE_JOBS, 11, "52-verlauf", 1 },   { PAGE_JOBS, 12, "53-printdock", 1 },
    { PAGE_JOBS, 4, "54-datei-details", 1 },   { PAGE_FILAMENT, -1, "55-filament-pd", 1 }, { PAGE_FILAMENT, 5, "56-spule-waehlen", 1 },
    { PAGE_START, 3, "57-druck-anpassen", 0 }, { PAGE_MAINT, -1, "58-wartung", 1 },    { PAGE_SETTINGS, -1, "59-einstellungen", 1 },
    { PAGE_JOBS, 6, "60-druck-vorbereiten", 1 }, { PAGE_START, 7, "61-meldung", 0 },
    { PAGE_START, 8, "62-pause-filament", 0 }, { PAGE_START, 9, "63-kamera", 0 },
    { PAGE_START, 13, "64-teil-ueberspringen", 0 }, { PAGE_START, 14, "65-druck-fertig", 0 }, { PAGE_START, 15, "66-bildschirmschoner", 0 },
    { PAGE_SETTINGS, 16, "67-update", 1 },
    { PAGE_MAINT, 17, "68-platte-abnehmen", 1 }, { PAGE_MAINT, 18, "69-platte-auflegen", 1 },
    { PAGE_MAINT, 19, "70-bettschrauben", 1 }, { PAGE_MAINT, 20, "71-bettschraube-passt", 1 }, { PAGE_SETTINGS, 21, "72-ki-ueberwachung", 1 },
    { PAGE_START, 22, "73-pause-ki", 0 },
    { PAGE_START, 23, "74-pause-planen", 0 }, { PAGE_START, 24, "75-geplante-pause", 0 },
    { PAGE_START, 25, "76-schichten-live", 0 }, { PAGE_START, 26, "77-schichten-lupe", 0 }, { PAGE_JOBS, 27, "78-schichten-vorschau", 1 },
    { PAGE_MAINT, 28, "79-bettkarte", 1 }, { PAGE_START, 29, "80-alarm-pause", 0 }, { PAGE_START, 31, "81-alarm-stoerung", 0 },
    { PAGE_SETTINGS, 60, "a1-akzentfarbe", 1 }, { PAGE_SETTINGS, 62, "a2-akzent-stahlblau", 1 }, { PAGE_START, -1, "a3-stahlblau-druck", 0 }, { PAGE_FILAMENT, 43, "a4-stahlblau-spule", 1 }, { PAGE_SETTINGS, 61, "a5-akzent-zurueck", 1 },
    { PAGE_FILAMENT, 40, "82-spule-1-welche", 1 },
    { PAGE_FILAMENT, 41, "83-spule-2-raus", 1 },
    { PAGE_FILAMENT, 42, "84-spule-3-heizt", 1 },
    { PAGE_FILAMENT, 43, "85-spule-4-abnehmen", 1 },
    { PAGE_FILAMENT, 44, "86-spule-5-was", 1 },
    { PAGE_FILAMENT, 45, "87-spule-material", 1 },
    { PAGE_FILAMENT, 46, "88-spule-farbe", 1 },
    { PAGE_FILAMENT, 47, "89-spule-6-einstecken", 1 },
    { PAGE_FILAMENT, 48, "90-spule-7-laden", 1 },
    { PAGE_FILAMENT, 49, "91-spule-8-fertig", 1 },
    { PAGE_FILAMENT, 50, "92-spule-hakt", 1 },
    { PAGE_FILAMENT, 51, "93-spule-tpu", 1 },
    { PAGE_FILAMENT, 52, "94-spule-weiterdrucken", 1 },
    { PAGE_FILAMENT, 53, "95-spule-spuelen", 1 },
    { PAGE_START, 70, "b1-start-druck", 0 }, { PAGE_START, 71, "b2-start-bereit", 1 }, { PAGE_START, 72, "b3-vorheizen", 1 }, { PAGE_START, 73, "b4-spule-knapp", 0 }, { PAGE_JOBS, 80, "b9-datei-passt-nicht", 1 }, { PAGE_JOBS, 78, "c1-platte-frei", 1 }, { PAGE_START, 79, "c2-erste-schicht", 0 }, { PAGE_MAINT, 81, "c3-koepfe", 1 }, { PAGE_MAINT, 82, "c4-anleitungen", 1 }, { PAGE_MAINT, 83, "c5-was-ist-los", 1 }, { PAGE_MAINT, 84, "c6-hilfe-haengt", 1 }, { PAGE_MAINT, 85, "c7-duese-kuehlt", 1 }, { PAGE_MAINT, 86, "c8-duese-abnehmen", 1 }, { PAGE_MAINT, 87, "c9-duese-eintragen", 1 }, { PAGE_MAINT, 88, "d1-cold-pull", 1 },
    { PAGE_JOBS, 89, "d2-spaeter-starten", 1 }, { PAGE_START, 90, "d3-geplant", 1 }, { PAGE_START, 91, "d4-stromausfall", 1 },
    { PAGE_START, 75, "b6-heizt-auf", 0 }, { PAGE_START, 76, "b7-pause-hinweis", 0 }, { PAGE_START, 77, "b8-stoerung", 0 }, { PAGE_START, 74, "b5-start-ohne-printdock", 1 },
    { PAGE_JOBS, 54, "96-vorbereiten-pause", 1 }, { PAGE_JOBS, 55, "97-pause-schicht-waehlen", 1 },
{ PAGE_CONTROL, 190, "e1-steuern-mehr", 1 },
    { PAGE_JOBS, 200, "f1-endless-auftraege", 1 }, { PAGE_JOBS, 201, "f2-endless-datei", 1 }, { PAGE_START, 202, "f3-endless-kuehlt", 1 }, { PAGE_START, 203, "f4-endless-abraeumen", 1 }, { PAGE_START, 204, "f5-endless-prueft", 1 },
    { PAGE_START, 205, "f6-endless-frei", 1 }, { PAGE_START, 206, "f7-endless-nicht-frei", 1 }, { PAGE_START, 207, "f8-endless-fertig", 1 }, { PAGE_START, 208, "f9-endless-laeuft", 1 }, { PAGE_START, 209, "g1-endless-kopf-richtig", 1 },
    { PAGE_MAINT, 56, "98-laeuft-heizt", 1 }, { PAGE_MAINT, 57, "99-laeuft-messen", 1 },
    { PAGE_MAINT, 220, "m1-einmessen-start", 1 }, { PAGE_MAINT, 221, "m2-versatz-reinigen", 1 }, { PAGE_MAINT, 222, "m3-versatz-platte-ab", 1 }, { PAGE_MAINT, 223, "m4-versatz-misst", 1 }, { PAGE_MAINT, 224, "m5-versatz-platte-auf", 1 }, { PAGE_MAINT, 225, "m6-resonanz-x", 1 }, { PAGE_MAINT, 226, "m7-resonanz-y", 1 }, { PAGE_MAINT, 227, "m8-versatz-ergebnis", 1 }, { PAGE_MAINT, 228, "m9-resonanz-ergebnis", 1 }, { PAGE_MAINT, 229, "n1-versatz-fehler", 1 }, { PAGE_MAINT, 230, "n2-einmessen-fertig", 1 },
  };
  for (unsigned i = 0; i < sizeof shots / sizeof *shots; i++) {
    sim_state(shots[i].variant);
    ui_show((page_t)shots[i].page);
    pump(50);
    if (shots[i].what == 4) ui_debug_open(10);
    if (shots[i].what >= 0) ui_debug_open(shots[i].what);
    pump(80);
    lv_refr_now(d);
    snprintf(p, sizeof p, "%s/%s.ppm", dir, shots[i].name);
    display_sim_save(d, p);
    ui_debug_open(2);
    pump(50);
  }
  return 0;
}

// ---------------------------------------------------------------- Gerät

// Protokoll in die Datei (unter lmd gibt es kein Terminal); über 1 MB wird die alte Datei zu .1
static void open_log(const char *path) {
  struct stat st;
  if (stat(path, &st) == 0 && st.st_size > 1024 * 1024) {
    char old[300];
    snprintf(old, sizeof old, "%s.1", path);
    rename(path, old);
  }
  int fd = open(path, O_WRONLY | O_CREAT | O_APPEND | O_CLOEXEC, 0644);
  if (fd < 0) return;
  dup2(fd, 1);
  dup2(fd, 2);
  close(fd);
}

// Rohdaten des Touch-Controllers anzeigen (Fehlersuche): printdock-screen --touchtest
static int touch_test(const char *dev) {
  int fd = open(dev, O_RDONLY);
  if (fd < 0) {
    fprintf(stderr, "%s: %s\n", dev, strerror(errno));
    return 1;
  }
  printf("Touch-Test %s – 15 Sekunden über das Display wischen\n", dev);
  uint32_t end = tick_ms() + 15000, t0 = tick_ms();
  struct input_event ev;
  while ((int32_t)(end - tick_ms()) > 0) {
    fd_set fs;
    FD_ZERO(&fs);
    FD_SET(fd, &fs);
    struct timeval tv = { 0, 200000 };
    if (select(fd + 1, &fs, NULL, NULL, &tv) <= 0) continue;
    if (read(fd, &ev, sizeof ev) != sizeof ev) break;
    const char *n = ev.type == EV_SYN ? "SYN" : ev.type == EV_KEY ? (ev.code == BTN_TOUCH ? "BTN_TOUCH" : "KEY")
                  : ev.type != EV_ABS ? "?" : ev.code == ABS_X ? "X" : ev.code == ABS_Y ? "Y"
                  : ev.code == ABS_MT_POSITION_X ? "MT_X" : ev.code == ABS_MT_POSITION_Y ? "MT_Y"
                  : ev.code == ABS_MT_TRACKING_ID ? "MT_ID" : ev.code == ABS_MT_SLOT ? "MT_SLOT" : "ABS";
    if (ev.type == EV_SYN) printf("%6u ms ---\n", tick_ms() - t0);
    else printf("  %-9s %d\n", n, ev.value);
  }
  close(fd);
  return 0;
}

int main(int argc, char **argv) {
  const char *cfg_path = "/userdata/printdock-screen/config.json";
  const char *sim_dir = NULL;
  const char *dump = "/userdata/printdock-screen/logs/objekte.json";
  const char *logfile = "/userdata/printdock-screen/logs/screen.log";
  bool touchtest = false;
  for (int i = 1; i < argc; i++) {
    if (!strcmp(argv[i], "--config") && i + 1 < argc) cfg_path = argv[++i];
    else if (!strcmp(argv[i], "--sim") && i + 1 < argc) sim_dir = argv[++i];
    else if (!strcmp(argv[i], "--dump") && i + 1 < argc) dump = argv[++i];
    else if (!strcmp(argv[i], "--log") && i + 1 < argc) logfile = argv[++i];
    else if (!strcmp(argv[i], "--touchtest")) touchtest = true;
    else if (!strcmp(argv[i], "--version")) {
      puts(PDS_VERSION);
      return 0;
    } else {
      fprintf(stderr, "Aufruf: %s [--config datei] [--log datei|-] [--dump datei] [--touchtest] [--sim ordner] [--version]\n", argv[0]);
      return 2;
    }
  }
  if (!sim_dir && !touchtest && strcmp(logfile, "-")) open_log(logfile);
  setvbuf(stdout, NULL, _IOLBF, 0);
  setvbuf(stderr, NULL, _IOLBF, 0);
  state_init();
  bool have_cfg = config_load(cfg_path);
  akzent_setzen((uint32_t)g_cfg.accent);
  lv_init();
  lv_tick_set_cb(tick_ms);

  if (sim_dir && getenv("PDS_FLOW")) return run_flow(getenv("PDS_FLOW"));
  if (sim_dir) return run_sim(sim_dir);
  if (touchtest) return touch_test(g_cfg.touch_device);

  pds_log("PrintDock Screen %s (Einstellungen: %s%s)", PDS_VERSION, cfg_path, have_cfg ? "" : ", Standardwerte");
  if (!have_cfg) config_save();
  signal(SIGTERM, on_signal);
  signal(SIGINT, on_signal);
  signal(SIGPIPE, SIG_IGN);

  // Beim Hochfahren ist das Display manchmal noch nicht bereit: einige Sekunden lang erneut versuchen
  lv_display_t *disp = NULL;
  if (strcmp(g_cfg.display, "fb")) {
    for (int i = 0; i < 20 && !disp && !g_quit; i++) {
      if (i) usleep(500000);
      disp = display_drm_create(g_cfg.drm_device, g_cfg.rotation, i == 0 || i == 19);
    }
  }
  if (!disp && strcmp(g_cfg.display, "drm")) disp = display_fb_create(g_cfg.fb_device, g_cfg.rotation);
  if (!disp) {
    pds_log("Kein Display nutzbar (%s / %s)", g_cfg.drm_device, g_cfg.fb_device);
    return 1;
  }
  lv_indev_t *touch = lv_evdev_create(LV_INDEV_TYPE_POINTER, g_cfg.touch_device);
  if (!touch) pds_log("Touch %s nicht verfügbar", g_cfg.touch_device);
  else {
    // leichteres Scrollen: früher als Wischen erkennen und länger nachlaufen lassen
    lv_indev_set_scroll_limit(touch, 4);
    lv_indev_set_scroll_throw(touch, 4);
  }
  backlight_set(g_cfg.backlight, g_cfg.brightness);

  ui_splash();
  mr_start(g_cfg.moonraker, dump);
  data_start();
  pump(1500);
  ui_create();

  uint32_t last_upd = 0;
  int code = 0;
  while (!g_quit && !(code = ui_exit_request())) {
    uint32_t wait = lv_timer_handler();
    uint32_t now = tick_ms();
    if (now - last_upd >= 250) {
      last_upd = now;
      ui_update(false);
      ui_sleep_tick();
    }
    usleep((wait > 20 ? 20 : wait < 2 ? 2 : wait) * 1000);
  }
  mr_stop();
  pds_log("Ende (Code %d)", code);
  if (code == 10) {
    // Einmal die Snapmaker-Oberfläche: Merker für den lmd-Hook setzen und den Drucker neu starten
    char mark[300];
    snprintf(mark, sizeof mark, "%s", cfg_path);
    char *slash = strrchr(mark, '/');
    snprintf(slash ? slash + 1 : mark, sizeof mark - (slash ? (size_t)(slash + 1 - mark) : 0), "snapmaker-einmal");
    FILE *f = fopen(mark, "w");
    if (f) fclose(f);
    pds_log("Neustart mit Snapmaker-Oberfläche");
    sync();
    if (system("reboot") != 0) pds_log("reboot fehlgeschlagen");
    for (;;) pause();
  }
  return 0;
}
