// Anbindung an Moonraker (läuft auf dem U1 selbst): Status abfragen, Befehle senden
#pragma once
#include <stdbool.h>

void mr_start(const char *base_url, const char *dump_path);
void mr_stop(void);

// Befehle laufen im Hintergrund-Thread der Reihe nach ab
void mr_gcode(const char *fmt, ...);
// wie mr_gcode; wenn der Befehl fertig ist, stehen tag, Erfolg und Meldung in g_state.done_*
void mr_gcode_tag(int tag, const char *fmt, ...);
void mr_post(const char *path); // z. B. "/printer/print/pause"
// sofort, an der Reihe vorbei – für Befehle, während ein langer Ablauf läuft (z. B. „nächste Schraube“)
void mr_post_now(const char *path);
void mr_delete(const char *path); // z. B. "/server/files/gcodes/teil.gcode"
void mr_konsole(bool an);          // Meldungen der Resonanzmessung mitlesen
const char *mr_base(void);        // z. B. "http://127.0.0.1:7125"
// Adresse des Kamera-Standbilds (leer = keine Kamera); n Zeichen Platz in out
void mr_cam_url(char *out, int n);
