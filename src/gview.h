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
