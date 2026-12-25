// Farben des gemeinsamen Designs. Werte: design/farben.json, Akzent: Einstellung „accent“
#pragma once
#include <stdint.h>
#include "farben_werte.h"

typedef struct {
  uint32_t akzent; // Knöpfe, Fortschritt
  uint32_t dunkel; // Leiste links, Kopfzeilen
  uint32_t matt;   // Nebentext auf dunkel
  uint32_t zart;   // Hinterlegung
} akzent_t;
typedef struct { const char *name; uint32_t farbe; } akzent_wahl_t;

extern akzent_t g_akz;
extern const akzent_wahl_t akzent_liste[F_AKZENTE];

void akzent_setzen(uint32_t farbe);
uint32_t farbe_mix(uint32_t a, uint32_t b, int prozent); // 0 = a, 100 = b
