// PrintDock Screen – Einstellungen (JSON-Datei neben dem Programm)
#pragma once
#include <stdbool.h>

typedef struct {
  char path[256];
  char moonraker[128];   // http://127.0.0.1:7125
  char display[16];      // auto | drm | fb
  char drm_device[64];   // /dev/dri/card0
  char fb_device[64];    // /dev/fb0
  char touch_device[64]; // /dev/input/event0
  char backlight[128];   // /sys/class/backlight/backlight
  int rotation;          // 0, 90, 180, 270
  int brightness;        // 10..255
  int sleep_min;         // Ruhe nach … Minuten ohne Berührung, 0 = nie
  int sleep_mode;        // 0 dunkler, 1 Fortschritt groß (Schoner), 2 ganz aus
  int night_from, night_to; // nachts Display aus (Stunden), -1 = aus
  int accent;            // Akzentfarbe 0xRRGGBB, in der Datei als "#RRGGBB"
  int nozzle_change;     // Kopf (1–4), dessen Düse gerade gewechselt wird: nach dem Einschalten geht der Assistent weiter
  int quiet_from, quiet_to; // leise drucken (Stunden), -1 = aus
  int power_resume;      // nach Stromausfall von selbst weiter, solange das Bett noch warm ist
  int first_layer;       // nach der ersten Schicht Kamerabild zeigen und nachfragen
  int endless_geprueft;  // der Mensch hat einmal bestätigt, dass der Kopf richtig hinter den Teilen steht
  int endless_temp;      // Endless Print: Platte bis auf … °C abkühlen lassen, dann abräumen
  int alarm;             // großer Alarm bei Störung und ungeplanter Pause
  char light_on[96];     // G-Code für Licht an (leer = Knopf ausblenden)
  char light_off[96];
  int preheat_pla[2];    // Düse, Bett
  int preheat_petg[2];
  // PrintDock (leer = Kopplung aus PrintDock übernehmen, die als Datei in der Klipper-Konfiguration liegt)
  char pd_url[128];
  char pd_key[80];
  char pd_printer[48];
} config_t;

extern config_t g_cfg;

void config_defaults(void);
bool config_load(const char *path);
bool config_save(void);
