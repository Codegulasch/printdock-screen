// Schicht-Ansicht: liest den G-Code direkt vom Drucker, zeichnet einzelne Schichten in ein Bild und verfolgt live,
// was die Düse gerade druckt. Läuft in einem eigenen Thread, der nur arbeitet, solange die Ansicht offen ist.
// Dazu die Höhenkarte des Betts (auf Anforderung).
#pragma once
#include <stdbool.h>
#include <stdint.h>

#define GV_PX 250                 // Kantenlänge des Bildes
#define GV_BED 270.0f             // Druckfläche des U1 in mm

typedef struct {
  int state;                      // 0 liest noch, 1 fertig, -1 Fehler
  int pct;                        // Lesefortschritt
  char err[96];
  int nlayers;
  int idx, number;                // gezeigte Schicht (Index ab 0) und ihre Nummer im G-Code
  float z;
  bool live;                      // folgt dem Druck
  bool live_ok;                   // Position ist bekannt
  float dot_x, dot_y;             // Düse in Bildpunkten
  uint32_t seq;                   // steigt mit jedem neuen Bild
} gv_info_t;

void gv_open(const char *path);   // relativ zu gcodes/
void gv_close(void);
void gv_show(int idx);            // feste Schicht zeigen (beendet live)
void gv_live(bool on);
void gv_zoom(float px, float py); // Lupe um diesen Bildpunkt; nochmal = wieder ganz
void gv_info(gv_info_t *out);
int gv_find(int number);          // Index der Schicht mit dieser Nummer (nächstliegende)
int gv_number(int idx);
bool gv_copy(uint32_t *dst, uint32_t *seq); // kopiert das Bild (GV_PX²), wenn es neuer als *seq ist

// ---- Räumliches Bild des Teils für die Startseite: gedruckt in Farbe, der Rest blass. Ruht, solange die Schicht-Ansicht offen ist.
#define SZ_W 198
#define SZ_H 132
#define SZ_STREIFEN 400
typedef struct {
  bool ok;                        // Bild ist fertig
  bool dunkel;                    // für die Ruhe-Anzeige gezeichnet
  bool fehler;                    // Datei ohne lesbare Schichten
  uint32_t seq;                   // steigt mit jedem neuen Bild
  int n, idx;                     // Schichten, aktuelle (Index, -1 = noch keine)
  int wechsel, wechsel_filament;  // Schicht mit dem nächsten Farbwechsel (0 = keiner), Filament im Slicer ab 0
  uint8_t filament[SZ_STREIFEN];  // Hauptfilament entlang des Zeitstrahls
  uint32_t farbe[16];             // Farben aus dem Slicer
  bool duese;                     // Düse ist über dem Teil …
  float dx, dy;                   // … an dieser Stelle im Bild
  float x0, y0, x1, y1, hoehe;    // Ausdehnung des Teils in mm, ohne Turm
  float gx0, gy0, gx1, gy1;       // alles Gedruckte, mit Turm und Rand
} sz_info_t;
void sz_zeige(const char *path, int number, bool fertig); // path "" = nichts mehr zeigen
int sz_minuten(int number);       // vom aktuellen Stand bis zum Beginn dieser Schicht laut Slicer (M73), -1 = unbekannt
void sz_bett(int waerme);         // 0 kalt … 8 heiß, färbt die Platte, solange noch nichts gedruckt ist
void sz_dunkel(bool an);          // dunkler Hintergrund für die Ruhe-Anzeige
void sz_ruhe(bool an);            // Startseite ist nicht zu sehen: nichts abfragen, nichts zeichnen
void sz_info(sz_info_t *out);
// Höhenraster des Gedruckten (alles außer Startcode), für Endless Print: SZ_RASTER² Felder, [y][x], y = 0 vorne, Höhe in 1/10 mm
#define SZ_RASTER 90
#define SZ_FELD 3.0f              // Kantenlänge eines Felds in mm
bool sz_raster(uint16_t *dst);
bool sz_bild(uint32_t *dst);      // SZ_W × SZ_H, ARGB8888

// ---- Höhenkarte
#define MESH_MAX 24
typedef struct {
  bool ok;
  char err[96], name[48];
  int nx, ny;
  float z[MESH_MAX][MESH_MAX];    // [y][x], y = 0 vorne
  float x0, y0, x1, y1;
  float lo, hi, mean;
} mesh_t;
void mesh_want(void);
bool mesh_take(mesh_t *out);
uint32_t mesh_color(const mesh_t *m, float z);           // 0xRRGGBB
void mesh_draw(const mesh_t *m, uint32_t *px, int size); // XRGB8888

// Simulator: ohne Moonraker eine Druckposition vorgeben (pos = Anteil der Schicht 0..1)
void gv_sim(int number, float pos);
void mesh_sim(const mesh_t *m);
