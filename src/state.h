// PrintDock Screen – gemeinsamer Zustand (Netz-Thread schreibt, Oberfläche liest)
#pragma once
#include <pthread.h>
#include <stdbool.h>
#include <stdint.h>

#define PDS_VERSION "0.18.2"
#define PDS_TOOLS 4

typedef enum { KLIPPY_UNKNOWN, KLIPPY_READY, KLIPPY_STARTUP, KLIPPY_SHUTDOWN, KLIPPY_ERROR, KLIPPY_OFFLINE } klippy_t;
typedef enum { JOB_IDLE, JOB_PRINTING, JOB_PAUSED, JOB_COMPLETE, JOB_CANCELLED, JOB_ERROR } job_t;

typedef struct {
  float temp, target;
  bool present;
} heater_t;

typedef struct {
  bool loaded;            // Material bekannt
  char material[24];      // z. B. "PLA", "PETG HF"
  char vendor[32];        // Hersteller
  uint32_t color;         // 0xRRGGBB
  bool has_color;
  int weight_g;           // Rest laut Tag (<0 = unbekannt)
  bool from_tag;          // Daten kommen vom RFID-Tag
  bool soft;              // weiches Filament (TPU): nicht durch den Einzug
  bool exist;             // laut U1 steckt Filament (Kopf oder Einzug)
  bool official;          // Original-Spule (Snapmaker-Tag): am Drucker nicht änderbar
  char type_raw[16];      // so wie der U1 es speichert (für den Editor)
  char sub_raw[24];
  char vendor_raw[32];
} slot_t;

typedef struct {
  bool present;           // WLAN-Schnittstelle vorhanden
  bool up;                // verbunden
  char ifname[16];
  char ssid[40];
  char ip[20];
  int dbm;                // Signal in dBm (0 = unbekannt)
  int quality;            // 0..100
} wifi_t;

// Einzug (filament_feed) je Werkzeug: steckt Filament, was macht er gerade
typedef struct {
  bool present;           // Einzugsmodul vorhanden
  bool detected;          // Filament steckt im Einzug
  bool auto_off;          // automatisches Laden für diesen Kopf ausgeschaltet
  char state[28];         // z. B. "load_feeding", "unload_finish"
  char err[20];           // letzter Fehler: ok, no_filament, residual_filament, wheel_speed …
} feed_t;

// Meldung des U1 (exception_manager), z. B. Filament leer, Spule verheddert
typedef struct {
  int id, index, code, level;
  char msg[160];
} exc_t;

typedef struct {
  pthread_mutex_t lock;

  // Verbindung
  bool mr_online;          // Moonraker erreichbar
  klippy_t klippy;
  char klippy_msg[160];

  // Druck
  job_t job;
  char filename[128];
  float progress;          // 0..1
  float print_duration;    // s
  float total_duration;    // s
  int layer, layer_total;
  int pause_layer;         // geplante Pause vor dieser Schicht (0 = keine)
  char message[96];
  char hinweis[120];       // M117 aus dem Slicer (display_status)

  heater_t ext[PDS_TOOLS];
  float nozzle[PDS_TOOLS]; // Düsendurchmesser, 0 = unbekannt
  bool highflow[PDS_TOOLS];
  struct { bool ok; int wechsel, seit, wieder, fehler; } kopf[PDS_TOOLS]; // Kopfwechsel gesamt und seit der Wartung, Wiederholungen, Fehler
  int vib;                 // Vibrationsausgleich: -1 kennt die Firmware nicht, 0 nicht eingemessen, 1 eingemessen, 2 aktiv
  heater_t bed;
  int active_tool;         // -1 unbekannt
  bool homed_xyz;
  float off[PDS_TOOLS][3];  // Düsenversatz: gemessene Lage je Kopf (extruder_offset_calibration), nur während der Kalibrierung
  bool off_ok[PDS_TOOLS];
  int res_phase;            // Resonanzmessung laut Konsole: 0 Start, 1 X, 2 Y, 3 auswerten
  float res_hz, res_x, res_y; // gerade geprüfte Frequenz, gewählte Werte
  float pos[3];            // Position in mm (gcode_move.gcode_position); Z = Abstand Düse zu Bett
  bool has_pos;
  int8_t halter[PDS_TOOLS]; // 0 unbekannt, 1 abgelegt, 2 im Schlitten, 3 sitzt nicht richtig
  float fan;               // 0..1
  float speed_factor;      // 1.0 = 100 %
  float extrude_factor;    // 1.0 = 100 %
  float z_offset;          // mm (homing_origin z)
  char main_state[24];     // U1: IDLE, PRINTING, AUTO_LOAD, BED_LEVELING …
  char action_code[32];
  int mesh_point, mesh_total;   // Bettvermessen: Messpunkt x von y
  float mesh_preheat_left;      // s, Durchwärmen (falls der U1 es meldet)
  feed_t feed[PDS_TOOLS];

  // Druck-Einstellungen des U1 (print_task_config)
  bool pref_bed_level, pref_flow_calib, pref_timelapse;
  bool pref_replenish, pref_replenish_any_color, pref_entangle, pref_end_led_off;
  char pref_entangle_sen[8];  // low, medium, high
  bool pref_end_unload[PDS_TOOLS];
  int map[16], nmap;          // welcher Kopf druckt Filament i der Datei (extruder_map_table), nmap 0 = unbekannt
  bool pl_valid;              // Druck nach Stromausfall fortsetzbar
  int nexc;
  exc_t exc[4];

  slot_t slot[PDS_TOOLS];

  wifi_t wifi;
  int camera;              // -1 keine Kamera eingerichtet, 0 aus, 1 läuft
  bool runout[PDS_TOOLS];
  // Objekte im laufenden Druck (Klipper exclude_object): zum Überspringen einzelner Teile
  int nobj;
  struct {
    char name[48];
    float cx, cy, x0, y0, x1, y1;  // Mitte und Umriss-Rechteck in mm
    bool has_box, excluded;
  } obj[24];
  char cur_obj[48];  // Bewegungssensor meldet: Filament steht (leer, gebrochen, hängt)
  // Bettschrauben einstellen (auto_screws_tilt_adjust). Reihenfolge: vorne links, vorne rechts, hinten rechts, hinten links
  struct {
    char step[32];         // adjust_…
    int point;             // aktuelle Schraube 1–4
    float base[4], target, need, tol, limit; // mm; need > 0: Ecke liegt zu tief
    bool has_base[4], has_target, has_need;
  } screws;
  // KI-Überwachung per Kamera (defect_detection)
  struct {
    bool present, main, on[3]; // 0 Spaghetti, 1 Platte nicht leer, 2 Kopf verklebt
    char sen[3][8];            // low, medium, high
  } ai;
  int pexc_id, pexc_code;  // Grund der letzten Pause laut print_stats (0 = keiner)
  uint32_t now_fail;       // steigt, wenn ein Sofort-Befehl (mr_post_now) scheitert
  int light;               // -1 unbekannt, 0 aus, 1 an

  // Ergebnis des letzten markierten Befehls (mr_gcode_tag): für mehrstufige Abläufe wie das Kalibrieren
  uint32_t done_seq;       // steigt mit jedem fertigen markierten Befehl
  int done_tag;
  bool done_ok;
  char done_msg[160];

  uint32_t revision;       // steigt bei jeder Änderung
} state_t;

extern state_t g_state;

void state_init(void);
void pds_log(const char *fmt, ...) __attribute__((format(printf, 1, 2)));
static inline void state_lock(void) { pthread_mutex_lock(&g_state.lock); }
static inline void state_unlock(void) { pthread_mutex_unlock(&g_state.lock); }
