// Teil von ui.c: Wartung – Zustand der Köpfe, Anleitungen Schritt für Schritt, Hilfe bei Störungen
// Abläufe nach dem Snapmaker-Wiki (Hotend wechseln, Cold Pull, Pflege der Bauteile).

// ---------------------------------------------------------------- Verschleiß der Düsen
// Gramm Filament je Kopf, raues Material (Fasern, Glow, Holz, Metall) zählt sechsfach, ab 260 °C 1,8-fach.
// Eine Schätzung, keine Messung: Der U1 selbst zählt nur die Kopfwechsel.
#define DUESE_GRENZE 3000.f
static struct { float v[PDS_TOOLS]; bool da; char datei[300]; } VS;
static void vs_laden(void) {
  if (VS.da) return;
  VS.da = true;
  if (!g_cfg.path[0] || !strcmp(g_cfg.path, "/dev/null")) return;
  snprintf(VS.datei, sizeof VS.datei, "%s", g_cfg.path);
  char *s = strrchr(VS.datei, '/');
  snprintf(s ? s + 1 : VS.datei, sizeof VS.datei - (size_t)(s ? s + 1 - VS.datei : 0), "duesen.txt");
  FILE *f = fopen(VS.datei, "r");
  if (!f) return;
  if (fscanf(f, "%f %f %f %f", &VS.v[0], &VS.v[1], &VS.v[2], &VS.v[3]) != 4) memset(VS.v, 0, sizeof VS.v);
  fclose(f);
}
static void vs_sichern(void) {
  if (!VS.datei[0]) return;
  char tmp[310];
  snprintf(tmp, sizeof tmp, "%s.tmp", VS.datei);
  FILE *f = fopen(tmp, "w");
  if (!f) return;
  bool ok = fprintf(f, "%.1f %.1f %.1f %.1f\n", VS.v[0], VS.v[1], VS.v[2], VS.v[3]) > 0;
  fclose(f);
  if (ok) rename(tmp, VS.datei);
}
static float rauheit(const char *t) {
  static const char *const rau[] = { "CF", "GF", "Glow", "GLOW", "Wood", "WOOD", "Metal", "METAL", "Marble", "Sparkle" };
  for (size_t i = 0; i < sizeof rau / sizeof *rau; i++)
    if (strstr(t, rau[i])) return 6;
  return 1;
}
static void vs_tick(const state_t *st) { // am Ende jedes Drucks den Verbrauch den Köpfen zuschlagen
  static job_t vorher = JOB_IDLE;
  static float weit;
  static char datei[128];
  vs_laden();
  bool druck = st->job == JOB_PRINTING || st->job == JOB_PAUSED;
  if (druck) weit = st->progress, snprintf(datei, sizeof datei, "%s", st->filename);
  bool ende = !druck && (vorher == JOB_PRINTING || vorher == JOB_PAUSED);
  vorher = st->job;
  if (!ende || !LI || !LI->ok || strcmp(LI->path, datei)) return;
  if (st->job == JOB_COMPLETE) weit = 1;
  for (int i = 0; i < LI->n && i < st->nmap; i++) {
    const ji_fil_t *f = &LI->f[i];
    if (f->grams <= 0) continue;
    float r = rauheit(f->type), k = rauheit(st->slot[st->map[i]].material);
    VS.v[st->map[i]] += f->grams * weit * (r > k ? r : k) * (f->temp >= 260 ? 1.8f : 1);
  }
  vs_sichern();
}

// ---------------------------------------------------------------- Köpfe (19)
static struct { lv_obj_t *karte[PDS_TOOLS]; } KO;
static void koepfe_open(lv_event_t *e);
static void an_duese(lv_event_t *e);
static void tausender(char *o, size_t n, int v) {
  if (v >= 1000) snprintf(o, n, "%d.%03d", v / 1000, v % 1000);
  else snprintf(o, n, "%d", v);
}
static void ko_reset_do(void) {
  mr_gcode("RESET_EXTRUDER_MAINTENANCE_COUNT");
  toast("Zähler aller Köpfe stehen wieder auf null");
  ov_close(NULL);
}
static void ko_reset(lv_event_t *e) {
  (void)e;
  confirm("Wartung erledigt?", "Kontakte und Kugeln der Köpfe sind sauber? Der U1 setzt dann den Zähler für alle vier Köpfe zurück.", "Erledigt", B_GO, ko_reset_do);
}
static void koepfe_open(lv_event_t *e) {
  (void)e;
  vs_laden();
  lv_obj_t *b = ov_open(19, "Köpfe", true);
  state_t st;
  state_lock();
  memcpy(&st, &g_state, sizeof st);
  state_unlock();
  lv_obj_t *r = row(b, 6);
  char t[64], z[24];
  const char *rat = NULL;
  static char rt[160];
  for (int i = 0; i < PDS_TOOLS; i++) {
    lv_obj_t *c = card(r);
    lv_obj_set_flex_grow(c, 1);
    lv_obj_set_height(c, 158);
    lv_obj_set_style_pad_all(c, 0, 0);
    snprintf(t, sizeof t, "Kopf %d", i + 1);
    lv_obj_set_pos(label(c, t, &kz_13b, C_TINTE), 8, 6);
    bild_t *bi;
    lv_obj_t *o = bild_neu(c, 44, 60, &bi);
    lv_obj_set_pos(o, 64, 4);
    zeichne_kopf(bi, 22, 2, 18, st.ext[i].temp > 50);
    if (st.nozzle[i] > 0) snprintf(t, sizeof t, "%.1f mm", st.nozzle[i]), komma(t);
    else snprintf(t, sizeof t, "Düse ?");
    lv_obj_set_pos(label(c, t, &kz_15b, C_TINTE), 8, 24);
    if (st.highflow[i]) lv_obj_set_pos(label(c, "High Flow", &kz_12, C_MATT), 8, 43);
    tausender(z, sizeof z, st.kopf[i].seit);
    snprintf(t, sizeof t, "%s", st.kopf[i].ok ? z : "–");
    lv_obj_set_pos(label(c, t, &kz_15b, C_TINTE), 8, 66);
    lv_obj_set_pos(label(c, "Wechsel", &kz_12, C_MATT), 8, 84);
    int fehl = st.kopf[i].wieder + st.kopf[i].fehler;
    bool viel = st.kopf[i].ok && fehl >= 5 && fehl * 100 > st.kopf[i].wechsel;
    if (st.kopf[i].ok) {
      snprintf(t, sizeof t, "%d %s", fehl, fehl == 1 ? "Fehlgriff" : "Fehlgriffe");
      lv_obj_set_pos(label(c, t, &kz_12, viel ? C_FEHL : C_MATT), 8, 99);
    }
    int v = (int)(VS.v[i] * 100 / DUESE_GRENZE + 0.5f);
    lv_obj_t *l = bar(c, 6);
    lv_obj_set_pos(l, 8, 122);
    lv_obj_set_width(l, 94);
    lv_bar_set_value(l, LV_MIN(v, 100) * 10, LV_ANIM_OFF);
    lv_obj_set_style_bg_color(l, C(v >= 100 ? C_FEHL : v >= 80 ? C_WARN : C_AKZENT), LV_PART_INDICATOR);
    snprintf(t, sizeof t, "Düse etwa %d %%", v);
    lv_obj_set_pos(label(c, t, &kz_12, v >= 100 ? C_FEHL : C_MATT), 8, 134);
    if (viel && !rat) snprintf(rt, sizeof rt, "Kopf %d greift öfter daneben. Meist helfen saubere Kontakte: Wartung, Anleitungen, „Kontakte reinigen“.", i + 1), rat = rt;
    else if (v >= 100 && !rat) snprintf(rt, sizeof rt, "Die Düse von Kopf %d hat viel Material gesehen. Bei unsauberen Drucken ist ein Wechsel dran.", i + 1), rat = rt;
  }
  lv_obj_t *h = label(b, rat ? rat : "Verschleiß ist geschätzt aus Gewicht und Material. Mitgezählt wird, seit dieser Screen läuft.", &kz_13, rat ? C_WARN : C_MATT);
  lv_obj_set_width(h, lv_pct(100));
  lv_label_set_long_mode(h, LV_LABEL_LONG_WRAP);
  lv_obj_set_flex_grow(button(OV.foot, "Wartung erledigt", B_NORMAL, ko_reset, NULL), 1);
  lv_obj_set_flex_grow(button(OV.foot, "Düse wechseln", B_GO, an_duese, NULL), 1);
}

// ---------------------------------------------------------------- Anleitungen (20)
enum { AW_NICHTS, AW_KOPF, AW_LEER, AW_KALT, AW_AUS, AW_WELCHE, AW_HEISS, AW_SCHIEBEN, AW_70, AW_ENDE_COLD, AW_KALIB };
typedef struct { const char *titel, *text; int was, bild; } schritt_t; // bild: 0 Kopf, 1 heißer Kopf, 2 Spule, 3 Bett, 4 Stecker
static const schritt_t duese_schritte[] = {
  { "Welcher Kopf?", "Tippe den Kopf an, dessen Düse du wechselst. Du brauchst einen 2-mm-Inbus und das neue Hotend, etwa 15 Minuten.", AW_KOPF, 0 },
  { "Filament entladen", "Der Kopf muss leer sein, sonst sitzt die alte Düse fest.", AW_LEER, 2 },
  { "Abkühlen lassen", "Die Düse muss unter 40 °C sein.", AW_KALT, 1 },
  { "Kopf abnehmen", "Das Display geht gleich aus. Fotografiere diese und die nächsten drei Seiten.\n\nInbus in das Loch zwischen den zwei Passstiften stecken und drücken, bis es klickt. Dann löst sich der Kopf.", AW_NICHTS, 0 },
  { "Hotend tauschen", "Hintere Abdeckung abnehmen. Die zwei Stecker lösen, dabei die Klemme mit dem Inbus drücken. Zwei Schrauben heraus, neues Hotend hinein, Schrauben wieder fest.", AW_NICHTS, 0 },
  { "Wieder anschließen", "Heizung in die linke Buchse, Temperaturfühler in die rechte. Beide Kabel in die Klemme drücken, Abdeckung wieder drauf.", AW_NICHTS, 0 },
  { "Kopf einhängen", "Riegel mit dem Inbus drehen, bis zwei rote Marken zu sehen sind: bei Kopf 1 ganz nach links, bei Kopf 2 bis 4 ganz nach rechts. Dann den Kopf auf die Stifte schieben, bis er anliegt.", AW_NICHTS, 0 },
  { "Jetzt ausschalten", "Der U1 fährt herunter. Danach am Schalter ausschalten und den Stecker ziehen. Nach dem Einschalten geht es hier mit der neuen Düse weiter.", AW_AUS, 4 },
  { "Welche Düse sitzt jetzt drin?", "Der U1 muss die Größe kennen, sonst passt die Menge nicht.", AW_WELCHE, 0 },
  { "Neu einmessen", "Die neue Düse sitzt nie ganz gleich. Miss jetzt den Düsenversatz neu, sonst passen die Farben nicht aufeinander.", AW_KALIB, 3 },
};
static const schritt_t cold_schritte[] = {
  { "Welcher Kopf ist verstopft?", "Im Kopf muss Filament stecken, am besten PLA. Bei leichter Verstopfung hilft oft schon die Reinigungsnadel aus dem Werkzeugkasten (nicht bei 0,2er Düsen).", AW_KOPF, 0 },
  { "Aufheizen", "Der U1 nimmt den Kopf auf und heizt die Düse auf 230 °C. Nicht anfassen.", AW_HEISS, 1 },
  { "Filament durchdrücken", "Der U1 drückt Filament durch die Düse. Kommt etwas heraus, geht es weiter.", AW_SCHIEBEN, 1 },
  { "Auf 70 °C abkühlen", "Der Kopf wird abgelegt und kühlt ab. Das Filament packt dabei den Schmutz.", AW_70, 1 },
  { "Jetzt ziehen", "Runde Klemme oben am Kopf drücken und den Schlauch herausziehen. Orangen Hebel gedrückt halten und das Filament langsam und gleichmäßig herausziehen. Die Düse ist noch 70 °C warm.", AW_ENDE_COLD, 0 },
  { "Spitze ansehen", "Ist die Spitze sauber und nach der Düse geformt, ist sie frei. Sonst wiederhole den Ablauf. Danach Schlauch einstecken und Filament neu laden.", AW_NICHTS, 2 },
};
static const schritt_t kontakt_schritte[] = {
  { "Kontakte reinigen", "Alle vier bis sechs Monate, oder wenn ein Kopf danebengreift. Du brauchst ein fusselfreies Tuch und Alkohol (Isopropanol).", AW_NICHTS, 0 },
  { "Drucker ausschalten", "Alles abkühlen lassen, ausschalten und den Stecker ziehen.", AW_NICHTS, 4 },
  { "Kontakte abwischen", "Tuch fest um den Finger wickeln, damit es nichts vom Fett der Stahlkugeln aufnimmt. Die Kontaktstifte am Kopf und die Gegenseite in eine Richtung abwischen, nicht hin und her. Nie mit etwas Hartem kratzen.", AW_NICHTS, 0 },
  { "Stifte prüfen", "Jeden Stift einmal drücken. Er muss von selbst zurückfedern. Klemmt einer, muss die Platine im Kopf getauscht werden.", AW_NICHTS, 0 },
};
static const schritt_t pflege_schritte[] = {
  { "Führungen und Spindeln", "Vorher immer abkühlen lassen und ausschalten. Fett und Alkohol dürfen nicht an die Riemen kommen, und nimm kein WD-40.", AW_NICHTS, 4 },
  { "Jeden Monat: Wellen", "Mit fusselfreiem Tuch und Isopropanol abwischen, dann hauchdünn weißes Lithiumfett auftragen und die Achse einmal ganz durchschieben.", AW_NICHTS, 3 },
  { "Jeden Monat: Carbonstange (X)", "Nur mit Isopropanol abwischen. Niemals fetten oder ölen, sonst verschleißt sie schnell.", AW_NICHTS, 0 },
  { "Alle drei Monate: Spindeln", "Mit weicher Bürste säubern, dünn weißes Lithiumfett auftragen und das Bett ein paar Mal ganz hoch und runter fahren. Überschuss abwischen.", AW_NICHTS, 3 },
  { "Alle drei Monate: Stifte und Kugeln", "Passstifte und Stahlkugeln der Köpfe abwischen und dünn mit weißem Lithiumfett einreiben.", AW_NICHTS, 0 },
};
#define N_VON(a) (int)(sizeof a / sizeof *a)
static struct {
  const schritt_t *s;
  const char *titel;
  int n, i, kopf;
  bool heizt, gestartet;
  float duese;
  bool hf;
  lv_obj_t *wert, *weiter;
} AN;
static void an_zeigen(void);
static const char *heizer(int t) {
  static const char *n[PDS_TOOLS] = { "extruder", "extruder1", "extruder2", "extruder3" };
  return n[t];
}
static void an_kalt(void) { // Heizung aus, wenn die Anleitung mittendrin verlassen wird
  if (AN.heizt) mr_gcode("SET_HEATER_TEMPERATURE HEATER=%s TARGET=0", heizer(AN.kopf));
  AN.heizt = false;
}
static void an_start(const char *titel, const schritt_t *s, int n, int i, int kopf) {
  an_kalt();
  memset(&AN, 0, sizeof AN);
  AN.titel = titel;
  AN.s = s;
  AN.n = n;
  AN.i = i;
  AN.kopf = kopf;
  an_zeigen();
}
static void an_duese(lv_event_t *e) { (void)e; an_start("Düse wechseln", duese_schritte, N_VON(duese_schritte), 0, 0); }
static void an_fertig(void) {
  an_kalt();
  ov_close(NULL);
}
static void an_weiter_cb(lv_event_t *e) {
  (void)e;
  if (AN.i + 1 >= AN.n) {
    an_fertig();
    return;
  }
  AN.i++;
  AN.gestartet = false;
  an_zeigen();
}
static void an_zurueck_cb(lv_event_t *e) {
  (void)e;
  if (!AN.i) {
    an_fertig();
    return;
  }
  AN.i--;
  AN.gestartet = false;
  an_zeigen();
}
static void an_kopf_cb(lv_event_t *e) {
  AN.kopf = (int)(intptr_t)lv_event_get_user_data(e);
  an_weiter_cb(e);
}
static void an_entladen_cb(lv_event_t *e) {
  (void)e;
  if (!printer_ready()) {
    toast("Der Drucker ist gerade nicht bereit");
    return;
  }
  mr_gcode("AUTO_FEEDING EXTRUDER=%d UNLOAD=1", AN.kopf);
  toast("Filament wird entladen …");
}
static void an_aus_cb(lv_event_t *e) {
  (void)e;
  g_cfg.nozzle_change = AN.kopf + 1;
  config_save();
  do_shutdown();
}
static void an_ohne_aus_cb(lv_event_t *e) { an_weiter_cb(e); }
static void an_groesse_cb(lv_event_t *e) {
  static const float g[4] = { 0.2f, 0.4f, 0.6f, 0.8f };
  AN.duese = g[(int)(intptr_t)lv_event_get_user_data(e)];
  an_zeigen();
}
static void an_art_cb(lv_event_t *e) {
  AN.hf = (intptr_t)lv_event_get_user_data(e) != 0;
  an_zeigen();
}
static void an_eintragen_cb(lv_event_t *e) {
  if (!printer_ready()) {
    toast("Während eines Drucks geht das nicht");
    return;
  }
  mr_gcode("SET_NOZZLE_PROPERTIES EXTRUDER=%s DIAMETER=%.1f VOLUME_TYPE=%s", heizer(AN.kopf), AN.duese, AN.hf ? "high_flow" : "standard");
  vs_laden();
  VS.v[AN.kopf] = 0;
  vs_sichern();
  g_cfg.nozzle_change = 0;
  config_save();
  an_weiter_cb(e);
}
static void em_oeffnen(bool nur_versatz_bett);
static void an_kalib_cb(lv_event_t *e) {
  (void)e;
  ov_close(NULL);
  ui_show(PAGE_MAINT);
  em_oeffnen(true);
}
static bool an_darf(void) {
  if (printer_ready() && !M.running) return true;
  toast("Der Drucker ist gerade nicht bereit");
  return false;
}
static void an_heiss_cb(lv_event_t *e) {
  (void)e;
  if (!an_darf()) return;
  state_lock();
  bool home = g_state.homed_xyz;
  state_unlock();
  mr_gcode("%sT%d A0\nSET_HEATER_TEMPERATURE HEATER=%s TARGET=230", home ? "" : "G28\n", AN.kopf, heizer(AN.kopf));
  AN.heizt = AN.gestartet = true;
  an_zeigen();
}
static void an_schieben_cb(lv_event_t *e) {
  (void)e;
  if (!an_darf()) return;
  mr_gcode("MOVE_TO_DISCARD_FILAMENT_POSITION\nSAVE_GCODE_STATE NAME=pds_cold\nM83\nG1 E30 F150\nRESTORE_GCODE_STATE NAME=pds_cold\nM400");
  AN.gestartet = true;
  toast("Filament wird durchgedrückt …");
  an_zeigen();
}
static void an_70_cb(lv_event_t *e) {
  (void)e;
  if (!an_darf()) return;
  char k[4] = "";
  if (AN.kopf) snprintf(k, sizeof k, "%d", AN.kopf);
  mr_gcode("PARK_EXTRUDER%s\nSET_HEATER_TEMPERATURE HEATER=%s TARGET=70", k, heizer(AN.kopf));
  AN.gestartet = true;
  an_zeigen();
}
static void an_gezogen_cb(lv_event_t *e) {
  an_kalt();
  an_weiter_cb(e);
}
static void an_zeigen(void) {
  const schritt_t *s = &AN.s[AN.i];
  char t[96];
  snprintf(t, sizeof t, "%s, Schritt %d von %d", AN.titel, AN.i + 1, AN.n);
  lv_obj_t *b = ov_open(20, t, true);
  lv_obj_set_flex_flow(b, LV_FLEX_FLOW_ROW);
  lv_obj_set_style_pad_column(b, 14, 0);
  lv_obj_remove_flag(b, LV_OBJ_FLAG_SCROLLABLE);
  AN.wert = AN.weiter = NULL;
  state_t st;
  state_lock();
  memcpy(&st, &g_state, sizeof st);
  state_unlock();
  // Bild links
  lv_obj_t *c = card(b);
  lv_obj_set_size(c, 150, 204);
  bild_t *bi;
  lv_obj_center(bild_neu(c, 140, 160, &bi));
  uint32_t f = st.slot[AN.kopf].has_color ? st.slot[AN.kopf].color : 0xFF7A1A;
  if (s->bild <= 1) zeichne_kopf(bi, 70, 16, 46, s->bild == 1);
  else if (s->bild == 2) bild_spule(bi, 14, 12, 112, f, 0.8f, false);
  else if (s->bild == 3) bild_quader(bi, 70, 44, 72, 72, 8, 0x6D716E);
  else { // Stecker
    bild_quader(bi, 70, 30, 40, 40, 34, 0x59615B);
    bild_linie(bi, (pkt_t[]){ { 56, 84 }, { 56, 108 } }, 2, 6, 0xB98A3A);
    bild_linie(bi, (pkt_t[]){ { 84, 84 }, { 84, 108 } }, 2, 6, 0xB98A3A);
    bild_linie(bi, (pkt_t[]){ { 70, 34 }, { 70, 10 } }, 2, 7, 0x3A3F3C);
  }
  // Text rechts
  lv_obj_t *r = col(b, 6);
  lv_obj_set_flex_grow(r, 1);
  lv_obj_set_height(r, 204);
  lv_obj_t *h = label(r, s->titel, &kz_18b, C_TINTE);
  lv_obj_set_width(h, lv_pct(100));
  lv_label_set_long_mode(h, LV_LABEL_LONG_WRAP);
  h = label(r, s->text, &kz_13, C_TINTE);
  lv_obj_set_width(h, lv_pct(100));
  lv_label_set_long_mode(h, LV_LABEL_LONG_WRAP);
  lv_obj_set_flex_grow(button(OV.foot, AN.i ? "Zurück" : "Abbrechen", B_NORMAL, an_zurueck_cb, NULL), 1);
  const char *wt = AN.i + 1 >= AN.n ? "Fertig" : "Weiter";
  switch (s->was) {
    case AW_KOPF: {
      lv_obj_set_flex_grow(box(r), 1);
      lv_obj_t *k = row(r, 6);
      for (int i = 0; i < PDS_TOOLS; i++) {
        snprintf(t, sizeof t, "%d", i + 1);
        lv_obj_t *kb = button(k, t, B_NORMAL, an_kopf_cb, (void *)(intptr_t)i);
        lv_obj_set_flex_grow(kb, 1);
        lv_obj_set_height(kb, 50);
      }
      return;
    }
    case AW_LEER:
      AN.wert = label(r, "", &kz_15b, C_TINTE);
      lv_obj_set_flex_grow(button(OV.foot, "Entladen", B_NORMAL, an_entladen_cb, NULL), 1);
      break;
    case AW_KALT:
      AN.wert = label(r, "", &kz_30b, C_TINTE);
      if (st.ext[AN.kopf].target > 0 && printer_ready()) mr_gcode("SET_HEATER_TEMPERATURE HEATER=%s TARGET=0", heizer(AN.kopf));
      break;
    case AW_AUS:
      lv_obj_set_flex_grow(button(OV.foot, "Schon gewechselt", B_NORMAL, an_ohne_aus_cb, NULL), 1);
      lv_obj_set_flex_grow(button(OV.foot, "Herunterfahren", B_GO, an_aus_cb, NULL), 1);
      return;
    case AW_WELCHE: {
      static const char *g[4] = { "0,2", "0,4", "0,6", "0,8" };
      static const float gv[4] = { 0.2f, 0.4f, 0.6f, 0.8f };
      if (AN.duese <= 0) AN.duese = st.nozzle[AN.kopf] > 0 ? st.nozzle[AN.kopf] : 0.4f, AN.hf = st.highflow[AN.kopf];
      snprintf(t, sizeof t, "Kopf %d, Durchmesser in mm", AN.kopf + 1);
      label(r, t, &kz_13b, C_MATT);
      lv_obj_t *k = row(r, 6);
      for (int i = 0; i < 4; i++) lv_obj_set_flex_grow(button(k, g[i], fabsf(gv[i] - AN.duese) < 0.01f ? B_GO : B_NORMAL, an_groesse_cb, (void *)(intptr_t)i), 1);
      k = row(r, 6);
      lv_obj_set_flex_grow(button(k, "Standard", AN.hf ? B_NORMAL : B_GO, an_art_cb, (void *)0), 1);
      lv_obj_set_flex_grow(button(k, "High Flow", AN.hf ? B_GO : B_NORMAL, an_art_cb, (void *)1), 1);
      lv_obj_set_flex_grow(button(OV.foot, "Eintragen", B_GO, an_eintragen_cb, NULL), 1);
      return;
    }
    case AW_KALIB:
      lv_obj_set_flex_grow(button(OV.foot, "Später", B_NORMAL, an_weiter_cb, NULL), 1);
      lv_obj_set_flex_grow(button(OV.foot, "Jetzt einmessen", B_GO, an_kalib_cb, NULL), 1);
      return;
    case AW_HEISS:
      AN.wert = label(r, "", &kz_30b, C_HEISS);
      if (!AN.gestartet) {
        lv_obj_set_flex_grow(button(OV.foot, "Aufheizen", B_GO, an_heiss_cb, NULL), 1);
        return;
      }
      break;
    case AW_SCHIEBEN:
      lv_obj_set_flex_grow(button(OV.foot, AN.gestartet ? "Nochmal" : "Durchdrücken", AN.gestartet ? B_NORMAL : B_GO, an_schieben_cb, NULL), 1);
      if (!AN.gestartet) return;
      break;
    case AW_70:
      AN.wert = label(r, "", &kz_30b, C_TINTE);
      if (!AN.gestartet) {
        lv_obj_set_flex_grow(button(OV.foot, "Ablegen und kühlen", B_GO, an_70_cb, NULL), 1);
        return;
      }
      break;
    case AW_ENDE_COLD:
      lv_obj_set_flex_grow(button(OV.foot, "Ist draußen", B_GO, an_gezogen_cb, NULL), 1);
      return;
    default: break;
  }
  AN.weiter = button(OV.foot, wt, B_GO, an_weiter_cb, NULL);
  lv_obj_set_flex_grow(AN.weiter, 1);
}
static void an_tick(const state_t *st) {
  bool offen = OV.root && OV.kind == 20;
  if (!offen) {
    if (AN.heizt) an_kalt();
    // Nach dem Wechsel und dem Einschalten weitermachen
    static bool gefragt;
    if (g_cfg.nozzle_change > 0 && g_cfg.nozzle_change <= PDS_TOOLS && !gefragt && st->klippy == KLIPPY_READY && st->job != JOB_PRINTING && st->job != JOB_PAUSED && !OV.root && !dlg) {
      gefragt = true;
      an_start("Düse wechseln", duese_schritte, N_VON(duese_schritte), 8, g_cfg.nozzle_change - 1);
    }
    return;
  }
  float t = st->ext[AN.kopf].temp;
  switch (AN.s[AN.i].was) {
    case AW_LEER: {
      bool leer = !st->slot[AN.kopf].exist && !st->slot[AN.kopf].loaded;
      lv_label_set_text_fmt(AN.wert, leer ? "Kopf %d ist leer" : "In Kopf %d steckt noch Filament", AN.kopf + 1);
      lv_obj_set_style_text_color(AN.wert, C(leer ? C_GUT : C_WARN), 0);
      break;
    }
    case AW_KALT:
      lv_label_set_text_fmt(AN.wert, "%.0f°", t);
      lv_obj_set_style_text_color(AN.wert, C(t < 40 ? C_GUT : C_HEISS), 0);
      enable(AN.weiter, t < 40);
      break;
    case AW_HEISS:
      lv_label_set_text_fmt(AN.wert, "%.0f°", t);
      if (AN.weiter) enable(AN.weiter, t >= 226);
      break;
    case AW_70:
      lv_label_set_text_fmt(AN.wert, "%.0f°", t);
      if (AN.weiter) enable(AN.weiter, t <= 73);
      break;
    default: break;
  }
}

// ---------------------------------------------------------------- Was ist los? (21)
enum { H_KEINE, H_FILAMENT, H_KAMERA, H_KONTAKT, H_COLD, H_SCHRAUBEN, H_VERSATZ, H_ANPASSEN };
typedef struct { const char *titel; const char *grund[4]; int tun; const char *knopf; } hilfe_t;
static const hilfe_t hilfen[] = {
  { "Filament fehlt", { "Spule leer? Dann eine neue einlegen, der Assistent führt dich durch.", "Filament gerissen? Rest aus dem Schlauch ziehen, Ende schräg abschneiden, neu einstecken.", "Steckt es noch? Dann rutscht der Einzug durch, meist ist das Ende verbogen oder angefressen.", NULL }, H_FILAMENT, "Zum Filament" },
  { "Filament hängt", { "Spule von Hand ein Stück zurückdrehen. Liegt eine Schlaufe über der anderen, darunter durchziehen.", "Dreht sich die Spule leicht? Pappspulen klemmen gern am Halter.", "Schlauch auf Knicke prüfen.", "Kommt der Hinweis ohne Grund, die Empfindlichkeit unter Einstellungen senken." }, H_FILAMENT, "Zum Filament" },
  { "Spaghetti", { "Hat sich ein Teil gelöst? Unter „Anpassen“ nur dieses Teil überspringen, der Rest druckt weiter.", "Alles lose? Stoppen, Platte mit Isopropanol reinigen, Bett neu vermessen.", "Steht der Druck sauber da, war es ein Fehlalarm: einfach fortsetzen.", NULL }, H_ANPASSEN, "Anpassen" },
  { "Filament klebt am Kopf", { "Nicht fortsetzen, bevor der Kopf frei ist. Die Düse ist heiß.", "Reste mit einer Pinzette abziehen, solange sie weich sind. Nicht an den Kabeln ziehen.", "Ursache ist meist eine erste Schicht, die nicht haftet. Platte reinigen, bevor du neu startest.", NULL }, H_KAMERA, "Kamera" },
  { "Platte ist nicht leer", { "Altes Teil und Reste abnehmen, auch die Linien am Rand.", "Platte sauber und frei? Dann stört Licht oder ein Muster die Kamera. Fortsetzen geht trotzdem.", NULL, NULL }, H_KAMERA, "Kamera" },
  { "Kopfwechsel klappt nicht", { "Sitzt der Kopf gerade in seiner Halterung? Von Hand bis zum Anschlag hineindrücken.", "Kontakte verschmutzt? Das ist die häufigste Ursache, abwischen dauert zwei Minuten.", "Liegt etwas im Weg, etwa ein Filamentrest an der Ablage?", NULL }, H_KONTAKT, "Kontakte reinigen" },
  { "Es kommt kein Filament", { "Düse 10 bis 20 °C wärmer stellen und nochmal laden.", "Reinigungsnadel aus dem Werkzeugkasten von unten einführen, nicht bei 0,2er Düsen.", "Hilft das nicht, ist ein Cold Pull dran.", NULL }, H_COLD, "Cold Pull" },
  { "Erste Schicht haftet nicht", { "Platte mit Isopropanol abwischen, Fingerabdrücke sind die häufigste Ursache.", "Haftet sie nur an einer Ecke nicht, stehen die Bettschrauben ungleich.", "Haftet sie nirgends, unter „Anpassen“ den Z-Offset etwas senken.", NULL }, H_SCHRAUBEN, "Bettschrauben" },
  { "Farben sind versetzt", { "Düsenversatz neu messen, vor allem nach einem Düsenwechsel.", "Vorher die Düsen außen säubern, Reste verfälschen die Messung.", NULL, NULL }, H_VERSATZ, "Einmessen" },
};
static void hilfe_tun_cb(lv_event_t *e) {
  int k = (int)(intptr_t)lv_event_get_user_data(e);
  ov_close(NULL);
  state_lock();
  int t = g_state.active_tool < 0 ? 0 : g_state.active_tool;
  state_unlock();
  switch (k) {
    case H_FILAMENT: start_filament(t); break;
    case H_KAMERA: cam_open(NULL); break;
    case H_KONTAKT: an_start("Kontakte", kontakt_schritte, N_VON(kontakt_schritte), 0, 0); break;
    case H_COLD: an_start("Cold Pull", cold_schritte, N_VON(cold_schritte), 0, t); break;
    case H_SCHRAUBEN: ui_show(PAGE_MAINT), cal_ask(4); break;
    case H_VERSATZ: ui_show(PAGE_MAINT), cal_ask(1); break;
    case H_ANPASSEN: tune_open(NULL); break;
    default: break;
  }
}
static void hilfe_open(int i) {
  const hilfe_t *h = &hilfen[i];
  lv_obj_t *b = ov_open(21, h->titel, true);
  for (int k = 0; k < 4 && h->grund[k]; k++) {
    lv_obj_t *c = card(b);
    lv_obj_set_size(c, lv_pct(100), LV_SIZE_CONTENT);
    lv_obj_set_style_pad_all(c, 9, 0);
    lv_obj_set_flex_flow(c, LV_FLEX_FLOW_ROW);
    lv_obj_set_style_pad_column(c, 10, 0);
    char n[8];
    snprintf(n, sizeof n, "%d", k + 1);
    label(c, n, &kz_18b, C_AKZENT);
    lv_obj_t *t = label(c, h->grund[k], &kz_13, C_TINTE);
    lv_obj_set_flex_grow(t, 1);
    lv_label_set_long_mode(t, LV_LABEL_LONG_WRAP);
  }
  state_lock();
  bool druck = g_state.job == JOB_PRINTING || g_state.job == JOB_PAUSED, kam = g_state.camera >= 0;
  state_unlock();
  lv_obj_set_flex_grow(button(OV.foot, "Schließen", B_NORMAL, ov_close, NULL), 1);
  bool geht = h->tun == H_KAMERA ? kam : h->tun == H_FILAMENT || (h->tun == H_ANPASSEN) == druck;
  if (geht) lv_obj_set_flex_grow(button(OV.foot, h->knopf, B_GO, hilfe_tun_cb, (void *)(intptr_t)h->tun), 1);
}
// Passende Hilfe zur laufenden Störung
static int hilfe_wahl(const state_t *st) {
  if (st->pexc_id == 532) return st->pexc_code == 2 ? 2 : st->pexc_code == 1 ? 4 : 3;
  if (strstr(pause_kurz, "hängt")) return 1;
  if (strstr(pause_kurz, "fehlt") || strstr(pause_kurz, "leer")) return 0;
  for (int i = 0; i < st->nexc; i++) {
    if (st->exc[i].id == 523 && strstr(st->exc[i].msg, "tangle")) return 1;
    if (strstr(st->exc[i].msg, "pick") || strstr(st->exc[i].msg, "park")) return 5;
  }
  return -1;
}
static void hilfe_liste(lv_event_t *e);
static void start_hilfe_cb(lv_event_t *e) {
  state_t st;
  state_lock();
  memcpy(&st, &g_state, sizeof st);
  state_unlock();
  int h = hilfe_wahl(&st);
  if (h < 0) hilfe_liste(e);
  else hilfe_open(h);
}
static void liste_cb(lv_event_t *e) {
  int k = (int)(intptr_t)lv_event_get_user_data(e);
  if (k < 100) hilfe_open(k);
  else if (k == 100) an_duese(e);
  else if (k == 101) an_start("Cold Pull", cold_schritte, N_VON(cold_schritte), 0, 0);
  else if (k == 102) an_start("Kontakte", kontakt_schritte, N_VON(kontakt_schritte), 0, 0);
  else an_start("Pflege", pflege_schritte, N_VON(pflege_schritte), 0, 0);
}
static void liste_zeile(lv_obj_t *b, const char *t, const char *u, int k) {
  lv_obj_t *c = card(b);
  lv_obj_set_size(c, lv_pct(100), u ? 54 : 46);
  lv_obj_set_style_pad_hor(c, 12, 0);
  lv_obj_set_flex_flow(c, LV_FLEX_FLOW_ROW);
  lv_obj_set_flex_align(c, LV_FLEX_ALIGN_START, LV_FLEX_ALIGN_CENTER, LV_FLEX_ALIGN_CENTER);
  lv_obj_add_style(c, &st_btn_pr, LV_STATE_PRESSED);
  tippbar(c, liste_cb, (void *)(intptr_t)k);
  lv_obj_t *x = col(c, 0);
  lv_obj_set_flex_grow(x, 1);
  lv_obj_set_height(x, LV_SIZE_CONTENT);
  label(x, t, &kz_13b, C_TINTE);
  if (u) label(x, u, &kz_13, C_MATT);
  label(c, ICON_NEXT, &kz_icons_14, C_LINIE);
}
static void hilfe_liste(lv_event_t *e) {
  (void)e;
  lv_obj_t *b = ov_open(21, "Was ist los?", false);
  for (int i = 0; i < N_VON(hilfen); i++) liste_zeile(b, hilfen[i].titel, NULL, i);
}
static void anleitungen_open(lv_event_t *e) {
  (void)e;
  lv_obj_t *b = ov_open(21, "Anleitungen", false);
  liste_zeile(b, "Düse wechseln", "Hotend tauschen, Größe eintragen, einmessen", 100);
  liste_zeile(b, "Cold Pull", "Verstopfte Düse von innen reinigen", 101);
  liste_zeile(b, "Kontakte reinigen", "Alle vier bis sechs Monate", 102);
  liste_zeile(b, "Führungen und Spindeln", "Jeden Monat und alle drei Monate", 103);
}
