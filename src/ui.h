// PrintDock Screen – Oberfläche im Kunststoffzeugs-Design (hell)
#pragma once
#include "lvgl.h"

typedef enum { PAGE_START, PAGE_FILAMENT, PAGE_JOBS, PAGE_CONTROL, PAGE_MAINT, PAGE_SETTINGS, PAGE_COUNT } page_t;

void ui_splash(void);
void ui_create(void);
void ui_show(page_t p);
void ui_update(bool force);   // Werte aus g_state übernehmen
int ui_exit_request(void);    // != 0: Programm soll mit diesem Code enden
void ui_sleep_tick(void);     // Ruhe: dimmen, Bildschirmschoner, nachts aus
void ui_wake(void);
void ui_debug_open(int what); // Simulator: 0 Verbindungen, 1 Filament-Editor, 2 schließen, 3 Anpassen, 4 Datei, 5 Spule, 10–12 Reiter
int ui_spool_step(int how);
int ui_komfort_test(void);
int ui_steuern_test(void);
int ui_endless_test(void);
int ui_endless_live(void);
int ui_pause_test(const char *file);
int ui_busy_test(void);
int ui_einmess_step(bool abbrechen); // Ablauf-Test „Alles einmessen“; 4 = fertig
int ui_flow_step(bool abort_second); // nur für den Ablauf-Test; 4 = zu Ende
