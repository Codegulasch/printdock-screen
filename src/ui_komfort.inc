// Teil von ui.c: später starten, Leise-Modus, nach Stromausfall weiterdrucken

// ---------------------------------------------------------------- Später starten
// Unbeaufsichtigter Start: nur wenn die Platte bestätigt frei ist und seitdem nichts gelaufen ist. Gilt bis zum Neustart des Displays.
static struct {
  bool an;
  time_t wann;
  char path[200], name[96];
  jobinfo_t ji;
  int map[JI_MAX], pause;
  float pause_z;
  bool opt[3];
  lv_obj_t *uhr, *in;
  time_t wahl;
} SPT;
static void sp_uhr(char *o, size_t n, time_t t) {
  time_t jetzt = time(NULL);
  struct tm a = *localtime(&t), b = *localtime(&jetzt);
  char h[16];
  strftime(h, sizeof h, "%H:%M", &a);
  snprintf(o, n, "%s%s", a.tm_yday == b.tm_yday ? "um " : "morgen um ", h);
}
static void sp_zeigen(void) {
  char t[40], d[24];
  sp_uhr(t, sizeof t, SPT.wahl);
  if (t[0] == 'u') memmove(t, t + 3, strlen(t) - 2);
  lv_label_set_text(SPT.uhr, t);
  time_t j = time(NULL);
  fmt_dur(d, sizeof d, (float)(SPT.wahl - j));
  if (PR.ji && PR.ji->est > 0) {
    char f[40];
    sp_uhr(f, sizeof f, SPT.wahl + (time_t)PR.ji->est);
    lv_label_set_text_fmt(SPT.in, "in %s, fertig %s", d, f);
  } else lv_label_set_text_fmt(SPT.in, "in %s", d);
}
static void sp_schritt_cb(lv_event_t *e) {
  time_t neu = SPT.wahl + (intptr_t)lv_event_get_user_data(e) * 60, j = time(NULL);
  if (neu < j + 300 || neu > j + 23 * 3600) return;
  SPT.wahl = neu;
  sp_zeigen();
}
static void sp_um_cb(lv_event_t *e) { // nächstes Mal diese Stunde
  time_t j = time(NULL);
  struct tm t = *localtime(&j);
  t.tm_hour = (int)(intptr_t)lv_event_get_user_data(e);
  t.tm_min = t.tm_sec = 0;
  t.tm_isdst = -1;
  time_t w = mktime(&t);
  if (w < j + 300) t.tm_mday++, t.tm_isdst = -1, w = mktime(&t);
  if (w > j + 23 * 3600) return;
  SPT.wahl = w;
  sp_zeigen();
}
static void sp_merken(void) { // Platte ist bestätigt frei
  if (!PR.ji) return;
  SPT.ji = *PR.ji;
  snprintf(SPT.path, sizeof SPT.path, "%s", PR.path);
  snprintf(SPT.name, sizeof SPT.name, "%s", PR.name);
  memcpy(SPT.map, PR.map, sizeof SPT.map);
  memcpy(SPT.opt, PR.opt, sizeof SPT.opt);
  SPT.pause = PR.pause;
  SPT.pause_z = PR.pause_z;
  SPT.wann = SPT.wahl;
  SPT.an = true;
  char t[80], u[40];
  sp_uhr(u, sizeof u, SPT.wann);
  snprintf(t, sizeof t, "Druck startet %s", u);
  toast(t);
  ui_show(PAGE_START);
}
static void sp_ok_cb(lv_event_t *e) {
  (void)e;
  if (SPT.wahl < time(NULL) + 60) SPT.wahl = time(NULL) + 300;
  platte_frei(sp_merken, prep_back);
}
static void sp_zurueck_cb(lv_event_t *e) { (void)e; prep_back(); }
static void sp_open_cb(lv_event_t *e) {
  (void)e;
  if (!PR.ji) return;
  if (PR.schwer) {
    notice("Erst die Datei klären", PR.schwer_text);
    return;
  }
  time_t j = time(NULL);
  if (j < 1700000000) {
    notice("Uhrzeit fehlt", "Der Drucker kennt die Uhrzeit nicht, weil er keine Verbindung zum Netz hat.");
    return;
  }
  lv_obj_t *b = ov_open(22, "Später starten", true);
  lv_obj_remove_flag(b, LV_OBJ_FLAG_SCROLLABLE);
  lv_obj_set_flex_align(b, LV_FLEX_ALIGN_START, LV_FLEX_ALIGN_CENTER, LV_FLEX_ALIGN_CENTER);
  SPT.wahl = (j / 1800 + 3) * 1800; // auf halbe Stunden gerundet, mindestens eine Stunde voraus
  lv_obj_t *r = row(b, 10);
  lv_obj_set_flex_align(r, LV_FLEX_ALIGN_CENTER, LV_FLEX_ALIGN_CENTER, LV_FLEX_ALIGN_CENTER);
  lv_obj_t *m = button(r, ICON_MINUS, B_NORMAL, sp_schritt_cb, (void *)(intptr_t)-30);
  lv_obj_set_size(m, 60, 56);
  lv_obj_set_style_text_font(lv_obj_get_child(m, 0), &kz_icons_22, 0);
  SPT.uhr = label(r, "", &kz_30b, C_TINTE);
  lv_obj_set_width(SPT.uhr, 256);
  lv_obj_set_style_text_align(SPT.uhr, LV_TEXT_ALIGN_CENTER, 0);
  lv_obj_t *p = button(r, ICON_PLUS, B_NORMAL, sp_schritt_cb, (void *)(intptr_t)30);
  lv_obj_set_size(p, 60, 56);
  lv_obj_set_style_text_font(lv_obj_get_child(p, 0), &kz_icons_22, 0);
  SPT.in = label(b, "", &kz_13, C_MATT);
  r = row(b, 6);
  static const int h[4] = { 6, 10, 14, 22 };
  for (int i = 0; i < 4; i++) {
    char t[16];
    snprintf(t, sizeof t, "%d:00", h[i]);
    lv_obj_set_flex_grow(button(r, t, B_NORMAL, sp_um_cb, (void *)(intptr_t)h[i]), 1);
  }
  lv_obj_t *t = label(b, "Der Druck startet ohne dich. Lass die Platte frei und das Filament eingelegt. Läuft vorher etwas anderes, fällt der Start aus.", &kz_13, C_TINTE);
  lv_obj_set_width(t, lv_pct(100));
  lv_label_set_long_mode(t, LV_LABEL_LONG_WRAP);
  lv_obj_set_style_text_align(t, LV_TEXT_ALIGN_CENTER, 0);
  lv_obj_set_flex_grow(button(OV.foot, "Zurück", B_NORMAL, sp_zurueck_cb, NULL), 1);
  lv_obj_set_flex_grow(button(OV.foot, "Übernehmen", B_GO, sp_ok_cb, NULL), 2);
  sp_zeigen();
}
static void sp_absagen(const char *grund) {
  SPT.an = false;
  if (!grund) {
    toast("Geplanter Druck abgesagt");
    return;
  }
  char t[300];
  snprintf(t, sizeof t, "„%s“ ist nicht gestartet: %s", SPT.name, grund);
  notice("Geplanter Druck fällt aus", t);
}
static bool sp_plan(char *name, size_t n, char *wann, size_t w, float *dauer) { // für die Startseite
  if (!SPT.an) return false;
  snprintf(name, n, "%s", SPT.name);
  sp_uhr(wann, w, SPT.wann);
  *dauer = SPT.ji.est;
  return true;
}
static void sp_tick(const state_t *st) {
  if (!SPT.an) return;
  // Alles, was den Drucker bewegt oder die Platte belegen könnte, hebt den Plan auf
  if (st->job == JOB_PRINTING || st->job == JOB_PAUSED) {
    sp_absagen("inzwischen lief ein anderer Druck, die Platte ist vielleicht nicht mehr frei.");
    return;
  }
  if (time(NULL) < SPT.wann) return;
  if (time(NULL) > SPT.wann + 900) {
    sp_absagen("der Drucker war zur geplanten Zeit nicht bereit.");
    return;
  }
  bool ruhig = !st->main_state[0] || !strcmp(st->main_state, "IDLE");
  if (st->klippy != KLIPPY_READY || !st->mr_online || !ruhig || M.running || dlg || (OV.root && OV.kind == 20)) return; // bis zu 15 Minuten warten
  if (st->nexc > 0) {
    sp_absagen("der U1 meldet ein Problem.");
    return;
  }
  for (int i = 0; i < SPT.ji.n; i++)
    if (SPT.ji.f[i].used && !st->slot[SPT.map[i]].loaded) {
      char g[80];
      snprintf(g, sizeof g, "Kopf %d ist leer.", SPT.map[i] + 1);
      sp_absagen(g);
      return;
    }
  static sz_info_t z;
  memset(&z, 0, sizeof z);
  befund_t b[6];
  int n = datei_check(&SPT.ji, SPT.map, st, &z, b);
  for (int i = 0; i < n; i++)
    if (b[i].art == 2) {
      sp_absagen(b[i].text);
      return;
    }
  SPT.an = false;
  free(PR.ji);
  PR.ji = malloc(sizeof *PR.ji);
  if (!PR.ji) return;
  *PR.ji = SPT.ji;
  snprintf(PR.path, sizeof PR.path, "%s", SPT.path);
  snprintf(PR.name, sizeof PR.name, "%s", SPT.name);
  memcpy(PR.map, SPT.map, sizeof PR.map);
  memcpy(PR.opt, SPT.opt, sizeof PR.opt);
  PR.pause = SPT.pause;
  PR.pause_z = SPT.pause_z;
  prep_start_do();
}

// ---------------------------------------------------------------- Leise-Modus: halbes Tempo, dadurch leiser
#define LEISE_TEMPO 50
static struct { bool hand, wirkt; uint32_t zuletzt; } LS;
static bool leise_hand(void) { return LS.hand; }
static const int leise_zeiten[4][2] = { { -1, -1 }, { 20, 6 }, { 22, 6 }, { 22, 8 } };
static bool leise_zeit(void) {
  int v = g_cfg.quiet_from, b = g_cfg.quiet_to;
  if (v < 0 || b < 0 || v == b) return false;
  time_t j = time(NULL);
  int h = localtime(&j)->tm_hour;
  return v < b ? h >= v && h < b : h >= v || h < b;
}
static void leise_tick(const state_t *st) {
  if (st->job != JOB_PRINTING && st->job != JOB_PAUSED) {
    LS.wirkt = LS.hand = false; // am Druckende stellt der U1 das Tempo selbst zurück
    return;
  }
  if (st->job != JOB_PRINTING || st->layer < 1) return; // PRINT_START setzt das Tempo auf 100 %
  if (LS.zuletzt && lv_tick_elaps(LS.zuletzt) < 5000) return; // warten, bis der Wert zurückgemeldet ist
  static bool ausgesetzt; // von Hand anders eingestellt: bis zum nächsten Wechsel in Ruhe lassen
  bool soll = LS.hand || leise_zeit();
  int ist = (int)(st->speed_factor * 100 + 0.5f);
  if (LS.wirkt && soll && ist != LEISE_TEMPO) LS.wirkt = false, ausgesetzt = true, LS.hand = false;
  if (!soll) ausgesetzt = false;
  if (soll && !LS.wirkt && !ausgesetzt) {
    if (ist == 100) mr_gcode("M220 S%d", LEISE_TEMPO), LS.zuletzt = lv_tick_get(), LS.wirkt = true;
    else ausgesetzt = true;
  } else if (!soll && LS.wirkt) {
    if (ist == LEISE_TEMPO) mr_gcode("M220 S100"), LS.zuletzt = lv_tick_get();
    LS.wirkt = false;
  }
}
static void leise_text(void) {
  char t[32];
  if (g_cfg.quiet_from < 0) snprintf(t, sizeof t, "aus");
  else snprintf(t, sizeof t, "%d bis %d Uhr", g_cfg.quiet_from, g_cfg.quiet_to);
  lv_label_set_text(E.leise_btn, t);
}
static void leise_zeit_cb(lv_event_t *e) {
  (void)e;
  int k = 0;
  for (int i = 0; i < 4; i++)
    if (leise_zeiten[i][0] == g_cfg.quiet_from && leise_zeiten[i][1] == g_cfg.quiet_to) k = i;
  k = (k + 1) % 4;
  g_cfg.quiet_from = leise_zeiten[k][0];
  g_cfg.quiet_to = leise_zeiten[k][1];
  leise_text();
  config_save();
}
static void leise_hand_cb(lv_event_t *e) {
  LS.hand = !LS.hand;
  btn_text(lv_event_get_target_obj(e), LS.hand ? "Leise: an" : "Leise: aus");
  toast(LS.hand ? "Druckt leiser mit halbem Tempo" : "Wieder normales Tempo");
}

// ---------------------------------------------------------------- Nach einem Stromausfall
// Von selbst nur, wenn es eingeschaltet ist und das Bett noch warm ist: auf einem kalten Bett hat sich das Teil meist gelöst.
#define PL_WARTEN_MS 120000u
#define PL_BETT_WARM 45.f
static uint32_t pl_seit;
static bool pl_lauf;
static void pl_ja(void) {
  pl_lauf = false;
  pl_restore();
}
static void pl_nein(void) {
  pl_lauf = false;
  pl_clear();
}
static void pl_fragen(const state_t *st) {
  bool warm = st->bed.temp >= PL_BETT_WARM;
  char t[300];
  if (g_cfg.power_resume && warm) {
    pl_lauf = true;
    pl_seit = lv_tick_get();
    snprintf(t, sizeof t, "Der Strom war weg. Das Bett hat noch %.0f°, das Teil sitzt also wohl noch fest. In zwei Minuten geht es von selbst weiter.", st->bed.temp);
    confirm_ex("Druck geht weiter", t, "Sofort weiter", B_GO, pl_ja, "Verwerfen", pl_nein);
    return;
  }
  if (warm) snprintf(t, sizeof t, "Der letzte Druck wurde unterbrochen, etwa durch einen Stromausfall. Das Bett hat noch %.0f°. Soll er weiterlaufen? Die Druckplatte nicht anfassen.", st->bed.temp);
  else snprintf(t, sizeof t, "Der letzte Druck wurde unterbrochen, etwa durch einen Stromausfall. Das Bett ist mit %.0f° schon abgekühlt. Prüfe erst, ob das Teil noch fest sitzt, ohne es zu verschieben.", st->bed.temp);
  confirm_ex("Druck fortsetzen?", t, "Fortsetzen", B_GO, pl_restore, "Verwerfen", pl_clear);
}
static void pl_tick(const state_t *st) {
  if (!pl_lauf) return;
  if (!st->pl_valid || st->klippy != KLIPPY_READY || st->job == JOB_PRINTING) {
    pl_lauf = false;
    return;
  }
  if (st->bed.temp < 38) { // zu kalt geworden: nicht mehr von selbst, sondern fragen
    pl_lauf = false;
    if (dlg) dlg_close(NULL);
    pl_fragen(st);
    return;
  }
  if (lv_tick_elaps(pl_seit) < PL_WARTEN_MS) return;
  pl_lauf = false;
  if (dlg) dlg_close(NULL);
  pl_restore();
}
static void pl_sw_cb(lv_event_t *e) {
  g_cfg.power_resume = lv_obj_has_state(lv_event_get_target_obj(e), LV_STATE_CHECKED);
  config_save();
}
