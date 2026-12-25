// Kleiner Zeichner für die räumlichen Bilder: geglättete Flächen, Linien und Spulen in jeder Farbe
#pragma once
#include <stdbool.h>
#include "lvgl.h"

typedef struct { float x, y; } pkt_t;
typedef struct bild bild_t;

lv_obj_t *bild_neu(lv_obj_t *parent, int w, int h, bild_t **b); // gibt seinen Speicher mit dem Objekt frei
void bild_leeren(bild_t *b);
uint32_t *bild_punkte(bild_t *b);                                 // direkt füllen, ARGB8888, w × h
void bild_flaeche(bild_t *b, const pkt_t *p, int n, uint32_t farbe);
void bild_linie(bild_t *b, const pkt_t *p, int n, float dicke, uint32_t farbe);
void bild_ellipse(bild_t *b, float x, float y, float rx, float ry, uint32_t farbe);
void bild_quader(bild_t *b, float x, float y, float a, float t, float h, uint32_t farbe); // x, y: hintere obere Ecke; a, t: Kanten; h: Höhe
// Spule schräg von vorn, passt in w × 1,14 w. voll 0..1, leer = nur der Kern
void bild_spule(bild_t *b, float x, float y, float w, uint32_t farbe, float voll, bool leer);
// Balken mit runden Enden, eine Farbe je Spalte (n = Breite)
void bild_streifen(bild_t *b, int y, int h, const uint32_t *farbe, int n);
void bild_pfeil(bild_t *b, const pkt_t *p, int n, float dicke, uint32_t farbe); // Linie mit Spitze am Ende
void bild_foto(bild_t *b, const lv_image_dsc_t *q, int x, int y, int w, int h); // ARGB8888, eingepasst und gemittelt
