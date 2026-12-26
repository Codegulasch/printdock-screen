// PrintDock Screen – Listen, die nicht jede Sekunde gebraucht werden: Dateien, Verlauf, Geräteinfo, PrintDock.
// Ein eigener Thread holt sie und übergibt jeweils einen fertigen „Schnappschuss“ an die Oberfläche.
// Die Oberfläche übernimmt ihn mit data_take_*() und gibt ihn mit data_free_*() wieder frei.
#pragma once
#include <stdbool.h>
#include <stdint.h>
#include "lvgl.h"

// ---------------------------------------------------------------- Vorschaubild (fertig für LVGL)
typedef struct {
  lv_image_dsc_t dsc;     // ARGB8888, Daten in dsc.data (gehören zum Schnappschuss)
  bool ok;
} thumb_t;

// ---------------------------------------------------------------- Dateien auf dem Drucker
typedef struct {
  char path[160];         // relativ zu gcodes/
  char name[96];          // Anzeigename ohne Endung
  double modified;        // Unix-Zeit
  float est_time;         // s, 0 = unbekannt
  float weight_g;         // Filament gesamt
  char materials[48];     // z. B. "PLA · PETG"
  float layer_h;
  thumb_t thumb;
} file_t;

typedef struct {
  int n;
  file_t *items;
  bool error;
  char msg[96];
} files_t;

// ---------------------------------------------------------------- Verlauf (Moonraker-History)
typedef struct {
  char path[160];
  char name[96];
  char status[16];        // completed, cancelled, error, klippy_shutdown, in_progress …
  double start, end;
  float duration;         // s (Druckzeit)
  float filament_mm;
  bool exists;            // Datei liegt noch auf dem Drucker
  thumb_t thumb;
} hist_job_t;

typedef struct {
  int n;
  hist_job_t *items;
  bool error;
} history_t;

// ---------------------------------------------------------------- Geräteinfo
typedef struct {
  char klipper[48], moonraker[48], host[64];
  double disk_free, disk_total; // Bytes
  bool ok;
} devinfo_t;

// ---------------------------------------------------------------- PrintDock
typedef struct {
  char id[40], name[96], order[64], status[12];
  float est;              // s
  float grams;            // 0 = unbekannt
  bool mine;              // diesem Drucker fest zugewiesen
  char materials[64];
  uint32_t colors[4];
  int ncolors;
  char wait[96];
} pd_job_t;

typedef struct {
  char id[40], nr[16], material[40], brand[48], color_name[48];
  uint32_t color;
  int remaining;          // g
} pd_spool_t;

typedef struct {
  char key[16], label[40];
  int spool;              // Index in spools, -1 = keine
} pd_slot_t;

typedef struct {
  char id[40], title[96], state[8], unit[16];
  float remaining;
  int ratio;              // %
} pd_task_t;

typedef struct {
  bool paired;            // Kopplungsdatei vorhanden
  bool online;            // PrintDock antwortet
  char url[128], name[96], err[96];
  bool plate_check;
  int njobs, nspools, nslots, ntasks;
  pd_job_t jobs[12];
  pd_spool_t spools[80];
  pd_slot_t slots[8];
  pd_task_t tasks[16];
  long synced;            // time()
  char update_ver[24];    // PrintDock hält eine neuere Version von PrintDock Screen bereit
} pd_t;

// ---------------------------------------------------------------- Druck vorbereiten: Filamente einer Datei
#define JI_MAX 16
typedef struct {
  char type[16];          // PLA, PETG …
  uint32_t color;         // 0xRRGGBB
  bool has_color;
  float grams;            // < 0 = unbekannt
  int temp;               // Düsentemperatur laut Slicer, 0 = unbekannt
  float nozzle;           // Düse, für die gesliced wurde, 0 = unbekannt
  float flow;             // Flussfaktor laut Slicer, 0 = unbekannt
  bool used;              // wird in der Datei benutzt
} ji_fil_t;

typedef struct {
  char path[160];
  bool ok;
  char err[96];
  float est, weight;
  int n;                  // Anzahl Filamente im Slicer-Projekt
  ji_fil_t f[JI_MAX];
} jobinfo_t;

void data_want_jobinfo(const char *path);
jobinfo_t *data_take_jobinfo(void);

// ---------------------------------------------------------------- Kamera (Standbild, fertig für LVGL)
typedef struct {
  lv_image_dsc_t dsc;     // ARGB8888
  bool ok;
  char err[80];
} camimg_t;
void data_want_camera(int max_w, int max_h);
camimg_t *data_take_camera(void);
void data_free_camera(camimg_t *c);

// ---------------------------------------------------------------- Letzte Meldung aus der Klipper-Konsole (z. B. Grund einer Pause)
void data_want_console(void);
bool data_take_console(char *out, int n);   // true = neue Antwort da (out kann leer sein)

void data_start(void);

// Anfordern (läuft im Hintergrund, Ergebnis über data_take_*)
void data_want_files(void);
void data_want_history(void);
void data_want_info(void);
void data_want_pd(void);
int data_kinpos(void); // Kennt der Drucker SET_KINEMATIC_POSITION? 0 unbekannt, 1 ja, 2 nein

// PrintDock-Aktionen (danach wird automatisch neu geladen)
void data_pd_start(const char *item_id, bool plate_confirmed);
void data_pd_assign(const char *slot_key, const char *spool_id); // spool_id NULL = Spule entfernen
void data_pd_maint_done(const char *task_id);
void data_pd_plate_clear(void);           // Druckplatte ist geräumt
void data_pd_update(void);                // neue Version aus PrintDock laden und einspielen
int data_update_state(char *msg, int n);  // 0 nichts, 1 läuft, 2 fertig (Neustart nötig), -1 Fehler

// Übernehmen: liefert NULL, wenn es nichts Neues gibt
files_t *data_take_files(void);
history_t *data_take_history(void);
devinfo_t *data_take_info(void);
pd_t *data_take_pd(void);
void data_free_files(files_t *f);
void data_free_history(history_t *h);

// Kurzer Zustand für die Statuszeile (ohne Übernahme)
void data_pd_status(bool *paired, bool *online, char *name, int n);
// Meldung der letzten PrintDock-Aktion (einmalig), sonst leer
bool data_pd_message(char *out, int n);

// Simulator: fertige Daten einspielen
void data_sim_inject(files_t *f, history_t *h, pd_t *p, devinfo_t *i);
