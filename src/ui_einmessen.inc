// Teil von ui.c: Einmessen – Düsenversatz und Resonanz mit Bild, und „Alles einmessen“ (Schrauben, Versatz, Bett, Resonanz)
// Entwurf: design/entwuerfe/einmessen.html

#define EM_VERSATZ_GELB 0.10f   // mm Änderung seit der letzten Messung
#define EM_RES_GELB 5.0f        // Hz Änderung seit der letzten Messung
enum { EK_SCHRAUBEN, EK_VERSATZ, EK_BETT, EK_RES };
enum { ES_OFFEN, ES_OK, ES_GELB, ES_NICHT };
static const char *const em_name[4] = { "Bettschrauben", "Düsenversatz", "Bett vermessen", "Resonanz" };

static void em_zeigen(int phase);
static void em_schritt(int ab);

// ---- letzte Messung merken (neben der Einstellungsdatei)
static struct { int hat_v, hat_r; float v[PDS_TOOLS][3]; float x, y; } EML, EMV; // L = gespeichert, V = vor dieser Messung
static void em_datei(char *p, size_t n) {
  p[0] = 0;
  if (!g_cfg.path[0] || !strcmp(g_cfg.path, "/dev/null")) return;
  const char *s = strrchr(g_cfg.path, '/');
  snprintf(p, n, "%.*seinmessen.txt", s ? (int)(s - g_cfg.path + 1) : 0, g_cfg.path);
}
static void em_laden(void) {
  static bool da;
  if (da) return;
  da = true;
  char p[300];
  em_datei(p, sizeof p);
  FILE *f = p[0] ? fopen(p, "r") : NULL;
  if (!f) return;
  bool ok = fscanf(f, "%d %d %f %f", &EML.hat_v, &EML.hat_r, &EML.x, &EML.y) == 4;
  for (int i = 0; ok && i < PDS_TOOLS; i++) ok = fscanf(f, "%f %f %f", &EML.v[i][0], &EML.v[i][1], &EML.v[i][2]) == 3;
  if (!ok) memset(&EML, 0, sizeof EML);
  fclose(f);
}
static void em_sichern(void) {
  char p[300], tmp[310];
  em_datei(p, sizeof p);
  if (!p[0]) return;
  snprintf(tmp, sizeof tmp, "%s.tmp", p);
  FILE *f = fopen(tmp, "w");
  if (!f) return;
  bool ok = fprintf(f, "%d %d %.2f %.2f\n", EML.hat_v, EML.hat_r, EML.x, EML.y) > 0;
  for (int i = 0; i < PDS_TOOLS; i++) ok = fprintf(f, "%.6f %.6f %.6f\n", EML.v[i][0], EML.v[i][1], EML.v[i][2]) > 0 && ok;
  fclose(f);
  if (ok) rename(tmp, p);
}

// „1,25“ statt „1.25“
static void em_komma(char *s) {
  char *p = strchr(s, '.');
  if (p) *p = ',';
}
static void em_delta(float v, char *out, size_t n) {
  if (fabsf(v) < 0.005f) snprintf(out, n, "0,00");
  else {
    snprintf(out, n, "%s%.2f", v > 0 ? "+" : "−", fabsf(v));
    em_komma(out);
  }
}
// Fehlertexte des U1 sind JSON: {"coded": "…", "msg":"…"}
static void em_grund(const char *roh, char *out, size_t n) {
  const char *a = strstr(roh, "\"msg\"");
  if (a) a = strchr(a + 5, '"');
  if (a) {
    a++;
    snprintf(out, n, "%.*s", (int)strcspn(a, "\""), a);
  } else snprintf(out, n, "%s", roh[0] ? roh : "unbekannter Fehler");
}

// ---- Bilder (Koordinaten wie im Entwurf, Bildfeld 206 × 162)
typedef struct { float x, y, s; } em_o_t;
static pkt_t em_p(em_o_t o, float u, float v, float z) {
  return (pkt_t){ o.x + (u + v - 1) * o.s - 14, o.y + (u - v) * o.s * .577f - z - 56 };
}
static void em_vier(bild_t *b, pkt_t a, pkt_t c, pkt_t d, pkt_t e, uint32_t f) { bild_flaeche(b, (pkt_t[]){ a, c, d, e }, 4, f); }
static void em_klotz(bild_t *b, em_o_t o, float u, float v, float a, float t, float z, float h, const uint32_t c[3]) {
  em_vier(b, em_p(o, u, v, z), em_p(o, u + a, v, z), em_p(o, u + a, v, z + h), em_p(o, u, v, z + h), c[1]);
  em_vier(b, em_p(o, u + a, v, z), em_p(o, u + a, v + t, z), em_p(o, u + a, v + t, z + h), em_p(o, u + a, v, z + h), c[2]);
  em_vier(b, em_p(o, u, v, z + h), em_p(o, u + a, v, z + h), em_p(o, u + a, v + t, z + h), em_p(o, u, v + t, z + h), c[0]);
}
static const uint32_t em_grau[3] = { 0x565D57, 0x454B46, 0x353A36 }, em_platte[3] = { 0xC4CAC4, 0x9DA49E, 0x7C847D };
static void em_netz(bild_t *b, em_o_t o, float z, uint32_t grund) {
  uint32_t f = farbe_mix(grund, 0xFFFFFF, 30);
  for (int i = 1; i < 6; i++) {
    bild_linie(b, (pkt_t[]){ em_p(o, i / 6.f, 0, z), em_p(o, i / 6.f, 1, z) }, 2, 1, f);
    bild_linie(b, (pkt_t[]){ em_p(o, 0, i / 6.f, z), em_p(o, 1, i / 6.f, z) }, 2, 1, f);
  }
}
static void em_spitze(bild_t *b, pkt_t a, pkt_t z, uint32_t f) {
  float w = atan2f(z.y - a.y, z.x - a.x);
  bild_flaeche(b, (pkt_t[]){ { z.x + cosf(w) * 9, z.y + sinf(w) * 9 }, { z.x + cosf(w + 2.35f) * 10, z.y + sinf(w + 2.35f) * 10 },
                             { z.x + cosf(w - 2.35f) * 10, z.y + sinf(w - 2.35f) * 10 } }, 3, f);
}
// Druckplatte wird abgehoben (ab) oder aufgelegt
static void em_bild_platte(bild_t *b, bool ab) {
  em_o_t unten = { 117, 158, 82 }, oben = { 117, 112, 82 };
  em_klotz(b, unten, 0, 0, 1, 1, -12, 12, em_grau);
  em_netz(b, unten, 0, em_grau[0]);
  em_klotz(b, oben, .02f, .02f, .96f, .96f, 0, 4, em_platte);
  em_netz(b, oben, 4, em_platte[0]);
  if (ab) {
    bild_linie(b, (pkt_t[]){ { 103, 28 }, { 103, 10 } }, 2, 6, C_AKZENT);
    em_spitze(b, (pkt_t){ 103, 28 }, (pkt_t){ 103, 10 }, C_AKZENT);
  } else {
    bild_linie(b, (pkt_t[]){ { 103, 94 }, { 103, 114 } }, 2, 6, 0xFFFFFF);
    em_spitze(b, (pkt_t){ 103, 94 }, (pkt_t){ 103, 114 }, 0xFFFFFF);
  }
}
// Vier Köpfe: an = in Arbeit (-1 keiner), fertig = so viele sind durch
static void em_bild_koepfe(bild_t *b, int an, bool messen) {
  if (messen) {
    em_vier(b, (pkt_t){ 12, 140 }, (pkt_t){ 22, 132 }, (pkt_t){ 200, 132 }, (pkt_t){ 190, 140 }, em_grau[0]);
    em_vier(b, (pkt_t){ 12, 140 }, (pkt_t){ 190, 140 }, (pkt_t){ 190, 152 }, (pkt_t){ 12, 152 }, em_grau[1]);
    em_vier(b, (pkt_t){ 190, 140 }, (pkt_t){ 200, 132 }, (pkt_t){ 200, 144 }, (pkt_t){ 190, 152 }, em_grau[2]);
  }
  for (int i = 0; i < PDS_TOOLS; i++) {
    float x = 10 + i * 47, y = i == an ? (messen ? 56 : 44) : 22;
    bool dunkel = i <= an;
    uint32_t c0 = dunkel ? 0x6D746E : 0xA3AAA4, c1 = dunkel ? 0x525953 : 0x8A928B, c2 = dunkel ? 0x3B413C : 0x747C75;
    em_vier(b, (pkt_t){ x, y }, (pkt_t){ x + 6, y - 6 }, (pkt_t){ x + 42, y - 6 }, (pkt_t){ x + 36, y }, c0);
    em_vier(b, (pkt_t){ x, y }, (pkt_t){ x + 36, y }, (pkt_t){ x + 36, y + 48 }, (pkt_t){ x, y + 48 }, c1);
    em_vier(b, (pkt_t){ x + 36, y }, (pkt_t){ x + 42, y - 6 }, (pkt_t){ x + 42, y + 42 }, (pkt_t){ x + 36, y + 48 }, c2);
    em_vier(b, (pkt_t){ x + 10, y + 48 }, (pkt_t){ x + 26, y + 48 }, (pkt_t){ x + 26, y + 56 }, (pkt_t){ x + 10, y + 56 }, 0x8F6E25);
    em_vier(b, (pkt_t){ x + 12, y + 56 }, (pkt_t){ x + 24, y + 56 }, (pkt_t){ x + 20, y + 65 }, (pkt_t){ x + 16, y + 65 }, i == an && !messen ? 0xF07A1F : 0xC9A24A);
    if (i == an) bild_ellipse(b, x + 18, y + 24, 13, 13, 0xFFFFFF);
    else if (i < an) {
      bild_ellipse(b, x + 18, y + 24, 11, 11, C_GUT);
      bild_linie(b, (pkt_t[]){ { x + 12.5f, y + 24 }, { x + 16.5f, y + 28 }, { x + 23.5f, y + 20 } }, 3, 2.4f, 0xFFFFFF);
    }
    if (i == an && messen) {
      bild_ellipse(b, x + 18, 135, 15, 4, 0xFFFFFF);
      bild_ellipse(b, x + 18, 135, 12, 2.5f, em_grau[0]);
      em_vier(b, (pkt_t){ x + 15, 124 }, (pkt_t){ x + 21, 124 }, (pkt_t){ x + 21, 134 }, (pkt_t){ x + 15, 134 }, 0xE9ECE8);
    }
    if (i == an && !messen) {
      for (int k = 0; k < 9; k++) bild_linie(b, (pkt_t[]){ { x - 2 + k * 5, 128 }, { x - 2 + k * 5, 113 } }, 2, 2, 0x7E6A52);
      em_vier(b, (pkt_t){ x - 6, 128 }, (pkt_t){ x + 42, 128 }, (pkt_t){ x + 42, 138 }, (pkt_t){ x - 6, 138 }, 0xB08A5F);
    }
  }
}
// Kopf schwingt: achse 0 noch nicht, 1 links/rechts, 2 vor/zurück
static void em_bild_resonanz(bild_t *b, int achse) {
  static const uint32_t dk[3] = { 0x6D746E, 0x525953, 0x3B413C };
  em_o_t w = { 117, 156, 76 };
  em_klotz(b, w, 0, 0, 1, 1, -12, 10, em_grau);
  em_klotz(b, w, .02f, .02f, .96f, .96f, 0, 4, em_platte);
  em_netz(b, w, 4, em_platte[0]);
  uint32_t geist[3];
  for (int i = 0; i < 3; i++) geist[i] = farbe_mix(dk[i], 0xC4CAC4, 72);
  float pos[3][2] = { { .38f, .42f }, { .38f, .42f }, { .38f, .42f } };
  if (achse == 2) pos[0][0] = pos[1][0] = pos[2][0] = .3f, pos[0][1] = .56f, pos[1][1] = .28f;
  else pos[0][0] = .24f, pos[1][0] = .52f;
  for (int i = 0; i < 3; i++) em_klotz(b, w, pos[i][0], pos[i][1], .24f, .2f, 14, 46, i < 2 ? geist : dk);
  pkt_t a = achse == 2 ? em_p(w, .86f, .18f, 6) : em_p(w, .18f, .12f, 6), z = achse == 2 ? em_p(w, .86f, .82f, 6) : em_p(w, .82f, .12f, 6);
  bild_linie(b, (pkt_t[]){ a, z }, 2, 5, C_AKZENT);
  em_spitze(b, a, z, C_AKZENT);
  em_spitze(b, z, a, C_AKZENT);
}

// ---- Bausteine
static lv_obj_t *em_txt(lv_obj_t *p, int x, int y, int w, const char *t, const lv_font_t *f, uint32_t farbe) {
  lv_obj_t *l = label(p, t, f, farbe);
  lv_obj_set_pos(l, x, y);
  if (w) {
    lv_obj_set_width(l, w);
    lv_label_set_long_mode(l, LV_LABEL_LONG_WRAP);
  }
  return l;
}
static lv_obj_t *em_knopf(int x, int w, const char *t, btn_kind_t kind, lv_event_cb_t cb) {
  lv_obj_t *b = button(EM.root, t, kind, cb, NULL);
  lv_obj_set_size(b, w, 44);
  lv_obj_set_pos(b, x, 266);
  return b;
}
static void em_stufen(const char *const n[4], int an) {
  for (int i = 0; i < 4; i++) {
    lv_obj_t *l = label(EM.root, n[i], &kz_13, i == an ? C_TINTE : C_MATT);
    lv_obj_set_pos(l, 14 + i * 115, 228);
    lv_obj_set_width(l, 107);
    lv_obj_set_style_border_width(l, 6, 0);
    lv_obj_set_style_border_side(l, LV_BORDER_SIDE_TOP, 0);
    lv_obj_set_style_pad_top(l, 4, 0);
    lv_obj_set_style_border_color(l, C(i <= an ? C_AKZENT : C_SPUR), 0);
  }
}
static void em_feld(void) {
  lv_obj_t *k = card(EM.root);
  lv_obj_set_pos(k, 14, 56);
  lv_obj_set_size(k, 206, 162);
  lv_obj_set_style_pad_all(k, 0, 0);
  EM.bild = bild_neu(k, 206, 162, &EM.b);
  EM.bild_was = -1;
}
static void em_ziffern(int an, bool messen) { // Nummern auf den Köpfen
  for (int i = 0; i < PDS_TOOLS; i++) {
    char n[2] = { (char)('1' + i), 0 };
    int y = i == an ? (messen ? 56 : 44) : 22;
    lv_obj_t *k = lv_obj_get_parent(EM.bild);
    if (i < an) continue;
    lv_obj_t *l = label(k, n, &kz_15b, i == an ? C_AKZENT : 0xFFFFFF);
    lv_obj_set_pos(l, 10 + i * 47 + 14, y + 15);
  }
}
static void em_zahl(void) { // große Zahl mit Zusatz und Balken
  EM.gross = em_txt(EM.root, 236, 96, 0, "", &kz_48b, C_TINTE);
  EM.klein = em_txt(EM.root, 236, 123, 0, "", &kz_15b, C_TINTE);
  EM.bar = bar(EM.root, 12);
  lv_obj_set_width(EM.bar, 230);
  lv_obj_set_pos(EM.bar, 236, 156);
}
static const char *em_schritt_text(void) { // „Schritt 2 von 4“
  static char t[24];
  t[0] = 0;
  if (!EM.kette) return t;
  int n = 0, i = 0;
  for (int k = 0; k < 4; k++) {
    if (!EM.wahl[k]) continue;
    n++;
    if (k <= EM.k) i = n;
  }
  snprintf(t, sizeof t, "Schritt %d von %d", i, n);
  return t;
}

static void em_weg(void) {
  if (EM.root) lv_obj_delete_async(EM.root);
  EM.root = NULL;
}
static void em_ende(void) {
  em_weg();
  EM.phase = E_AUS;
  EM.kette = false;
  EM.aus_uebersicht = false;
  EM.pruef = 0;
}

// ---- Ablauf
static void em_exit(void) { // Düsenversatz im U1 beenden
  mr_gcode("EXTRUDER_OFFSET_ACTION_EXIT");
  M.running = 0;
  M.wait = NULL;
}
static void em_abschluss(void) {
  EM.dauer = (int)(lv_tick_elaps(EM.seit) / 1000);
  for (int i = 0; i < 4; i++)
    if (EM.wahl[i] && EM.stand[i] == ES_OFFEN) EM.stand[i] = ES_NICHT, snprintf(EM.erg[i], sizeof EM.erg[i], "nicht gemacht");
  EM.kette = false;
  alarm_close();
  em_zeigen(E_FERTIG);
}
static void em_fertig_schritt(int k, int stand, const char *erg) { // ein Schritt ist durch
  EM.stand[k] = stand;
  snprintf(EM.erg[k], sizeof EM.erg[k], "%s", erg);
  if (EM.kette) em_schritt(k + 1);
}
static void em_abbrechen_fertig(void) {
  em_exit();
  EM.abbruch = false;
  toast("Einmessen abgebrochen");
  if (EM.kette) em_abschluss();
  else em_ende();
}

static void em_reinigen_weiter(void);
static void em_versatz_start(void) {
  em_laden();
  state_lock();
  for (int i = 0; i < PDS_TOOLS; i++) EM.geladen[i] = g_state.slot[i].loaded;
  state_unlock();
  EM.k = EK_VERSATZ;
  EM.kopf = -1;
  EM.abbruch = false;
  EM.pruef = 0;
  M.wait = NULL;
  M.running = TAG_XY1;
  mr_gcode_tag(TAG_XY1, "EXTRUDER_OFFSET_ACTION_PRESTART");
  em_zeigen(E_REINIGEN);
}
static void em_platte_ab(void) {
  M.running = TAG_XY1;
  M.wait = "wartet: Druckplatte abnehmen";
  em_zeigen(E_AB);
  alarm_show(false, "Druckplatte abnehmen", "Danach auf „Platte ist ab“ tippen.");
}
static void em_reinigen_weiter(void) { // jeder Kopf als eigener Befehl, so lässt sich dazwischen abbrechen
  int i = EM.kopf + 1;
  while (i < PDS_TOOLS && !EM.geladen[i]) i++;
  if (i >= PDS_TOOLS) {
    em_platte_ab();
    return;
  }
  EM.kopf = i;
  M.running = TAG_XY1;
  mr_gcode_tag(TAG_XY1, "EXTRUDER_OFFSET_ACTION_HEAT TOOL_ID=T%d\nEXTRUDER_OFFSET_ACTION_AUTO_CLEAN TOOL_ID=T%d SAFE_MOVE_Y_POS=250\nEXTRUDER_OFFSET_ACTION_WAIT_COOL TOOL_ID=T%d TEMP=140",
               i, i, i);
  em_zeigen(E_REINIGEN);
}
static void em_messen(int kopf) {
  EM.kopf = kopf;
  M.wait = NULL;
  M.running = TAG_XY2;
  mr_gcode_tag(TAG_XY2, "EXTRUDER_OFFSET_ACTION_PROBE_CALIBRATE TOOL_ID=T%d", kopf);
  em_zeigen(E_VERSATZ);
}
static void em_fehler(int k, const char *titel, const char *text) {
  EM.k = k;
  EM.pruef = 0;
  M.running = 0;
  M.wait = NULL;
  alarm_close();
  snprintf(EM.f_titel, sizeof EM.f_titel, "%s", titel);
  snprintf(EM.f_text, sizeof EM.f_text, "%s", text);
  em_zeigen(E_FEHLER);
}
static void em_versatz_fehler(const char *roh) {
  char titel[64], grund[120], text[240];
  mr_gcode("EXTRUDER_OFFSET_ACTION_EXIT");
  em_grund(roh, grund, sizeof grund);
  if (EM.kopf >= 0) {
    snprintf(titel, sizeof titel, "Kopf %d ließ sich nicht vermessen", EM.kopf + 1);
    snprintf(text, sizeof text, "Meist klebt ein Rest an der Düse. Von außen säubern, dann „Nochmal“.\n\n%s", grund);
  } else {
    snprintf(titel, sizeof titel, "Düsenversatz fehlgeschlagen");
    snprintf(text, sizeof text, "%s", grund);
  }
  em_fehler(EK_VERSATZ, titel, text);
}
// alle vier gemessen: auswerten, merken, U1 freigeben
static void em_versatz_auswerten(const state_t *st) {
  em_laden();
  EMV = EML;
  float max = 0;
  int kopf = 0;
  for (int i = 0; i < PDS_TOOLS; i++)
    for (int k = 0; k < 3; k++) EML.v[i][k] = st->off[i][k] - st->off[0][k];
  EML.hat_v = 1;
  for (int i = 1; EMV.hat_v && i < PDS_TOOLS; i++)
    for (int k = 0; k < 3; k++)
      if (fabsf(EML.v[i][k] - EMV.v[i][k]) > max) max = fabsf(EML.v[i][k] - EMV.v[i][k]), kopf = i;
  em_sichern();
  if (!EMV.hat_v) snprintf(EM.erg[EK_VERSATZ], sizeof EM.erg[0], "gemessen");
  else if (max < EM_VERSATZ_GELB) snprintf(EM.erg[EK_VERSATZ], sizeof EM.erg[0], "wie vorher");
  else {
    char v[12];
    snprintf(v, sizeof v, "%.2f", max);
    em_komma(v);
    snprintf(EM.erg[EK_VERSATZ], sizeof EM.erg[0], "Kopf %d um %s mm verschoben", kopf + 1, v);
  }
  EM.stand[EK_VERSATZ] = EMV.hat_v && max >= EM_VERSATZ_GELB ? ES_GELB : ES_OK;
  em_exit();
  M.wait = "wartet: Druckplatte auflegen";
  em_zeigen(E_AUF);
  alarm_show(false, "Druckplatte wieder auflegen", "Vorher nicht drucken.");
}

static void em_res_start(void) {
  em_laden();
  EM.k = EK_RES;
  mr_konsole(true);
  do_shaper();
  em_zeigen(E_RES);
}
static void em_res_auswerten(const state_t *st) {
  mr_konsole(false);
  EMV = EML;
  if (st->res_x > 0) EML.x = st->res_x;
  if (st->res_y > 0) EML.y = st->res_y;
  bool werte = st->res_x > 0 && st->res_y > 0;
  if (werte) EML.hat_r = 1, em_sichern();
  EM.res_x = st->res_x, EM.res_y = st->res_y;
  bool gelb = werte && EMV.hat_r && (fabsf(st->res_x - EMV.x) >= EM_RES_GELB || fabsf(st->res_y - EMV.y) >= EM_RES_GELB);
  char t[48];
  if (werte) snprintf(t, sizeof t, "X %.0f Hz, Y %.0f Hz", st->res_x, st->res_y);
  else snprintf(t, sizeof t, "gemessen");
  EM.stand[EK_RES] = gelb ? ES_GELB : ES_OK;
  snprintf(EM.erg[EK_RES], sizeof EM.erg[0], "%s", t);
  if (EM.kette) em_schritt(EK_RES + 1);
  else em_zeigen(E_ERG_RES);
}

static void em_schritt(int ab) { // nächsten gewählten Schritt starten
  int k = ab;
  while (k < 4 && !EM.wahl[k]) k++;
  if (k >= 4) {
    em_abschluss();
    return;
  }
  EM.k = k;
  if (k == EK_SCHRAUBEN) {
    em_weg();
    EM.phase = E_SCHRAUBEN;
    do_screws();
  } else if (k == EK_VERSATZ) em_versatz_start();
  else if (k == EK_BETT) {
    em_weg();
    EM.phase = E_BETT;
    do_mesh();
  } else em_res_start();
}

// Meldungen aus den Abläufen in ui.c
static void em_schrauben_ende(bool gerade) {
  if (!EM.kette || EM.phase != E_SCHRAUBEN) return;
  if (gerade) em_fertig_schritt(EK_SCHRAUBEN, ES_OK, "alle vier passen");
  else em_abschluss();
}
static void em_bett_ende(bool ok) {
  if (EM.phase != E_BETT) return;
  if (!ok) {
    if (EM.kette) em_abschluss();
    else em_ende();
    return;
  }
  EM.mesh_seit = lv_tick_get();
  EM.pruef = 3;
  mesh_want();
}

// Ergebnis eines Versatz- oder Resonanz-Befehls (aus cal_check)
static void em_antwort(const state_t *st) {
  if (st->done_tag == TAG_XY1) {
    if (EM.phase != E_REINIGEN) return;
    if (EM.abbruch) em_abbrechen_fertig();
    else if (!st->done_ok) {
      EM.kopf = -1;
      em_versatz_fehler(st->done_msg);
    } else em_reinigen_weiter();
  } else if (st->done_tag == TAG_XY_PLATE) {
    if (EM.phase != E_AB) return;
    if (st->done_ok) em_messen(0);
    else if (strstr(st->done_msg, "plate")) {
      M.running = TAG_XY1;
      M.wait = "wartet: Druckplatte abnehmen";
      EM.noch = true;
      em_zeigen(E_AB);
    } else {
      EM.kopf = -1;
      em_versatz_fehler(st->done_msg);
    }
  } else if (st->done_tag == TAG_XY2) {
    if (EM.phase != E_VERSATZ) return;
    if (EM.abbruch) em_abbrechen_fertig();
    else if (!st->done_ok) em_versatz_fehler(st->done_msg);
    else EM.pruef = 1, EM.pruef_seit = lv_tick_get(); // das Ergebnis steht erst in der nächsten Abfrage
  } else if (st->done_tag == TAG_SHAPER) {
    M.running = 0;
    if (!st->done_ok) {
      char g[160];
      mr_konsole(false);
      em_grund(st->done_msg, g, sizeof g);
      em_fehler(EK_RES, "Resonanz nicht gemessen", g);
    } else EM.pruef = 2, EM.pruef_seit = lv_tick_get();
  }
}

// ---- Knöpfe
static void em_ausblenden_cb(lv_event_t *e) { (void)e; em_weg(); }
static void em_zu_cb(lv_event_t *e) { (void)e; em_ende(); }
static void em_abbrechen_do(void) {
  if (EM.phase == E_AB) {
    alarm_close();
    em_abbrechen_fertig();
  } else if (EM.phase == E_REINIGEN || EM.phase == E_VERSATZ) {
    EM.abbruch = true;
    if (EM.phase == E_VERSATZ) {
      if (EM.pruef == 1) {
        EM.pruef = 0;
        em_abbrechen_fertig();
        return;
      }
      mr_post_now("/printer/extruder_offset_calibration/probe_abort");
    }
    toast("Wird abgebrochen …");
  }
}
static void em_abbrechen_cb(lv_event_t *e) {
  (void)e;
  confirm("Einmessen abbrechen?", "Die alten Werte bleiben gültig.", "Abbrechen", B_RED, em_abbrechen_do);
}
static void em_ist_ab_cb(lv_event_t *e) {
  (void)e;
  alarm_close();
  M.wait = NULL;
  M.running = TAG_XY_PLATE; // Prüfung läuft, der Knopf ist solange gesperrt
  mr_gcode_tag(TAG_XY_PLATE, "EXTRUDER_OFFSET_ACTION_DETECT_PLATE PRESENCE=0");
  EM.noch = false;
  em_zeigen(E_AB);
  toast("Druckplatte wird geprüft …");
}
static void em_liegt_cb(lv_event_t *e) {
  (void)e;
  alarm_close();
  M.wait = NULL;
  if (EM.kette) em_schritt(EK_VERSATZ + 1);
  else em_zeigen(E_ERG_VERSATZ);
}
static void em_hier_cb(lv_event_t *e) {
  (void)e;
  alarm_close();
  M.wait = NULL;
  em_abschluss();
}
static void em_nochmal_cb(lv_event_t *e) {
  (void)e;
  if (!printer_ready() || M.running) {
    toast("Der Drucker ist gerade nicht bereit");
    return;
  }
  if (EM.k == EK_RES) em_res_start();
  else em_versatz_start();
}
static void em_fehler_zu_cb(lv_event_t *e) {
  (void)e;
  if (!EM.kette) {
    em_ende();
    return;
  }
  EM.stand[EM.k] = ES_NICHT;
  snprintf(EM.erg[EM.k], sizeof EM.erg[0], "nicht geklappt");
  em_abschluss();
}
static void em_wahl_cb(lv_event_t *e) {
  int k = (int)(intptr_t)lv_event_get_user_data(e);
  EM.wahl[k] = !EM.wahl[k];
  em_zeigen(E_START);
}
static void em_los_cb(lv_event_t *e) {
  (void)e;
  if (!printer_ready() || M.running) {
    toast("Der Drucker ist gerade nicht bereit");
    return;
  }
  if (!(EM.wahl[0] || EM.wahl[1] || EM.wahl[2] || EM.wahl[3])) {
    toast("Erst einen Schritt antippen");
    return;
  }
  memset(EM.stand, 0, sizeof EM.stand);
  memset(EM.erg, 0, sizeof EM.erg);
  EM.kette = true;
  EM.seit = lv_tick_get();
  em_schritt(0);
}
static void em_karte_cb(lv_event_t *e) {
  (void)e;
  em_ende();
  mesh_open(NULL);
}
static void em_detail_cb(lv_event_t *e) {
  int k = (int)(intptr_t)lv_event_get_user_data(e);
  if (EM.stand[k] == ES_NICHT) return;
  EM.aus_uebersicht = k == EK_VERSATZ || k == EK_RES;
  if (k == EK_VERSATZ) em_zeigen(E_ERG_VERSATZ);
  else if (k == EK_RES) em_zeigen(E_ERG_RES);
  else if (k == EK_BETT) em_karte_cb(e);
}
static void em_zurueck_cb(lv_event_t *e) {
  (void)e;
  if (EM.aus_uebersicht) {
    EM.aus_uebersicht = false;
    em_zeigen(E_FERTIG);
  } else em_ende();
}

// Start-Ansicht: was eingemessen werden soll
static void em_oeffnen(bool nur_versatz_bett) {
  if (EM.kette || M.running) {
    if (EM.phase != E_AUS) em_zeigen(EM.phase);
    else toast("Es läuft schon eine Kalibrierung");
    return;
  }
  for (int i = 0; i < 4; i++) EM.wahl[i] = !nur_versatz_bett || i == EK_VERSATZ || i == EK_BETT;
  memset(EM.stand, 0, sizeof EM.stand);
  em_zeigen(E_START);
}

static void em_reihe(int i, const char *rechts, uint32_t farbe, bool an, lv_event_cb_t cb) {
  lv_obj_t *k = card(EM.root);
  lv_obj_set_pos(k, 14, 54 + i * 50);
  lv_obj_set_size(k, 452, 46);
  lv_obj_set_style_pad_all(k, 0, 0);
  if (cb) {
    lv_obj_add_flag(k, LV_OBJ_FLAG_CLICKABLE);
    lv_obj_add_event_cb(k, cb, LV_EVENT_CLICKED, (void *)(intptr_t)i);
  }
  lv_obj_t *p = box(k);
  lv_obj_set_size(p, 18, 18);
  lv_obj_set_pos(p, 11, 14);
  lv_obj_set_style_radius(p, LV_RADIUS_CIRCLE, 0);
  if (an) {
    lv_obj_set_style_bg_color(p, C(C_GUT), 0);
    lv_obj_set_style_bg_opa(p, LV_OPA_COVER, 0);
    static const lv_point_precise_t haken[3] = { { 4, 9 }, { 8, 13 }, { 14, 6 } };
    lv_obj_t *h = lv_line_create(p);
    lv_line_set_points(h, haken, 3);
    lv_obj_set_style_line_width(h, 2, 0);
    lv_obj_set_style_line_color(h, C(0xFFFFFF), 0);
    lv_obj_set_style_line_rounded(h, true, 0);
  } else {
    lv_obj_set_style_border_width(p, 2, 0);
    lv_obj_set_style_border_color(p, C(C_LINIE), 0);
  }
  em_txt(k, 40, 14, 0, em_name[i], &kz_15b, C_TINTE);
  lv_obj_t *r = label(k, rechts, &kz_13, farbe);
  lv_obj_align(r, LV_ALIGN_RIGHT_MID, -12, 0);
}

static void em_zeigen(int phase) {
  EM.phase = phase;
  if (EM.root) lv_obj_delete_async(EM.root);
  EM.root = box(lv_layer_top());
  lv_obj_add_flag(EM.root, LV_OBJ_FLAG_CLICKABLE);
  lv_obj_set_size(EM.root, lv_pct(100), lv_pct(100));
  lv_obj_set_style_bg_color(EM.root, C(C_GRUND), 0);
  lv_obj_set_style_bg_opa(EM.root, LV_OPA_COVER, 0);
  EM.bild = NULL;
  EM.gross = EM.klein = EM.bar = EM.step = EM.kopfzeile = NULL;
  static const char *const V[4] = { "Reinigen", "Platte ab", "Vermessen", "Platte auf" };
  static const char *const W[4] = { "Startposition", "Links, rechts", "Vor, zurück", "Auswerten" };
  static const char *const K[4] = { "Schrauben", "Düsenversatz", "Bett", "Resonanz" };
  const char *titel = phase == E_START ? "Alles einmessen" : phase == E_AB ? "Druckplatte abnehmen" : phase == E_AUF ? "Druckplatte auflegen"
                      : phase == E_RES ? "Resonanz" : phase == E_ERG_VERSATZ ? "Düsenversatz gemessen" : phase == E_ERG_RES ? "Resonanz gemessen"
                      : phase == E_FERTIG ? "Alles eingemessen" : "Düsenversatz";
  char rechts[32] = "";
  if (phase == E_START) snprintf(rechts, sizeof rechts, "etwa %d min", EM.wahl[0] * 8 + EM.wahl[1] * 20 + EM.wahl[2] * 10 + EM.wahl[3] * 5);
  else if (phase == E_FERTIG) snprintf(rechts, sizeof rechts, "%d min", (EM.dauer + 30) / 60);
  else if (phase == E_ERG_RES || phase == E_ERG_VERSATZ) snprintf(rechts, sizeof rechts, "gespeichert");
  else snprintf(rechts, sizeof rechts, "%s", em_schritt_text());

  if (phase == E_FEHLER) {
    lv_obj_set_style_bg_color(EM.root, C(C_FEHL), 0);
    em_txt(EM.root, 24, 20, 432, EM.f_titel, &kz_22b, 0xFFFFFF);
    lv_obj_t *k = card(EM.root);
    lv_obj_set_pos(k, 24, 66);
    lv_obj_set_size(k, 432, 186);
    em_txt(k, 8, 6, 396, EM.f_text, &kz_15b, C_TINTE);
    lv_obj_t *a = em_knopf(24, 208, "Beenden", B_NORMAL, em_fehler_zu_cb), *n = em_knopf(248, 208, "Nochmal", B_NORMAL, em_nochmal_cb);
    lv_obj_set_style_bg_color(a, C(C_FLAECHE), 0);
    lv_obj_set_style_bg_color(n, C(C_FLAECHE), 0);
    if (dlg) lv_obj_move_foreground(dlg);
    return;
  }

  EM.kopfzeile = kopf(EM.root, titel, NULL);
  lv_obj_set_width(EM.kopfzeile, 320);
  lv_obj_t *re = label(lv_obj_get_parent(EM.kopfzeile), rechts, &kz_13, g_akz.matt);
  lv_obj_align(re, LV_ALIGN_RIGHT_MID, -14, 0);

  switch (phase) {
    case E_START: {
      static const char *const z[4] = { "du drehst mit", "20 min, Platte einmal ab", "10 min, läuft allein", "5 min, läuft allein, laut" };
      for (int i = 0; i < 4; i++) em_reihe(i, z[i], C_MATT, EM.wahl[i], em_wahl_cb);
      em_knopf(14, 148, "Zurück", B_NORMAL, em_zu_cb);
      em_knopf(170, 296, "Starten", B_GO, em_los_cb);
      break;
    }
    case E_REINIGEN: {
      em_feld();
      em_bild_koepfe(EM.b, EM.kopf, false);
      em_ziffern(EM.kopf, false);
      char t[48];
      if (EM.kopf < 0) snprintf(t, sizeof t, "Der Drucker bereitet vor");
      else snprintf(t, sizeof t, "Kopf %d wird gereinigt", EM.kopf + 1);
      EM.step = em_txt(EM.root, 236, 68, 230, t, &kz_18b, C_TINTE);
      em_zahl();
      em_txt(EM.root, 236, 180, 230, "Düse ist heiß. Nicht hineingreifen.", &kz_13, C_TINTE);
      em_stufen(V, 0);
      em_knopf(14, 214, "Abbrechen", B_RED, em_abbrechen_cb);
      em_knopf(236, 230, "Ausblenden", B_NORMAL, em_ausblenden_cb);
      break;
    }
    case E_AB: {
      em_feld();
      em_bild_platte(EM.b, true);
      em_txt(EM.root, 236, 62, 230, EM.noch ? "Die Platte liegt noch" : "Jetzt die Platte abnehmen", &kz_18b, C_TINTE);
      em_txt(EM.root, 236, 114, 230, "Die vier Düsen werden direkt am Bett vermessen.", &kz_13, C_TINTE);
      em_txt(EM.root, 236, 160, 230, "Das Bett ist etwa 55° warm.", &kz_13b, C_WARN);
      em_stufen(EM.kette ? K : V, 1);
      em_knopf(14, 148, "Abbrechen", B_RED, em_abbrechen_cb);
      lv_obj_t *b = em_knopf(170, 296, "Platte ist ab", B_GO, em_ist_ab_cb);
      enable(b, M.wait != NULL);
      break;
    }
    case E_VERSATZ: {
      em_feld();
      em_bild_koepfe(EM.b, EM.kopf, true);
      em_ziffern(EM.kopf, true);
      char t[48];
      snprintf(t, sizeof t, "Kopf %d wird vermessen", EM.kopf + 1);
      EM.step = em_txt(EM.root, 236, 68, 230, t, &kz_18b, C_TINTE);
      em_zahl();
      em_txt(EM.root, 236, 180, 230, "Bitte nicht hineingreifen.", &kz_13, C_TINTE);
      em_stufen(V, 2);
      em_knopf(14, 214, "Abbrechen", B_RED, em_abbrechen_cb);
      em_knopf(236, 230, "Ausblenden", B_NORMAL, em_ausblenden_cb);
      break;
    }
    case E_AUF: {
      em_feld();
      em_bild_platte(EM.b, false);
      em_txt(EM.root, 236, 62, 230, "Platte wieder auflegen", &kz_18b, C_TINTE);
      em_txt(EM.root, 236, 114, 230, "Sauber und leer.", &kz_13, C_TINTE);
      bool mehr = EM.kette && (EM.wahl[EK_BETT] || EM.wahl[EK_RES]);
      char t[80];
      if (mehr) snprintf(t, sizeof t, "Danach läuft es allein weiter, noch etwa %d min.", EM.wahl[EK_BETT] * 10 + EM.wahl[EK_RES] * 5);
      else snprintf(t, sizeof t, "Vorher nicht drucken und nicht leveln.");
      em_txt(EM.root, 236, 140, 230, t, &kz_13, C_TINTE);
      em_stufen(EM.kette ? K : V, EM.kette ? 2 : 3);
      if (mehr) {
        em_knopf(14, 148, "Hier aufhören", B_NORMAL, em_hier_cb);
        em_knopf(170, 296, "Platte liegt", B_GO, em_liegt_cb);
      } else em_knopf(170, 296, "Platte liegt", B_GO, em_liegt_cb);
      break;
    }
    case E_RES: {
      em_feld();
      em_bild_resonanz(EM.b, 1);
      EM.bild_was = 1;
      EM.step = em_txt(EM.root, 236, 68, 230, "Der Drucker fährt in Position", &kz_18b, C_TINTE);
      em_zahl();
      em_txt(EM.root, 236, 180, 230, "Das wird laut, das ist normal.", &kz_13, C_TINTE);
      for (int i = 0; i < 4; i++) {
        lv_obj_t *l = label(EM.root, W[i], &kz_13, C_MATT);
        lv_obj_set_pos(l, 14 + i * 115, 228);
        lv_obj_set_width(l, 107);
        lv_obj_set_style_border_width(l, 6, 0);
        lv_obj_set_style_border_side(l, LV_BORDER_SIDE_TOP, 0);
        lv_obj_set_style_pad_top(l, 4, 0);
        lv_obj_set_style_border_color(l, C(C_SPUR), 0);
        EM.stufe[i] = l;
      }
      em_knopf(236, 230, "Ausblenden", B_NORMAL, em_ausblenden_cb);
      break;
    }
    case E_ERG_VERSATZ: {
      lv_obj_t *k = card(EM.root);
      lv_obj_set_pos(k, 14, 54);
      lv_obj_set_size(k, 452, 150);
      lv_obj_set_style_pad_all(k, 0, 0);
      static const char *const achse[3] = { "X", "Y", "Z" };
      for (int a = 0; a < 3; a++) em_txt(k, 184 + a * 106, 10, 0, achse[a], &kz_13b, C_MATT);
      int gross = -1;
      float max = 0;
      for (int i = 0; i < PDS_TOOLS; i++) {
        char n[12];
        snprintf(n, sizeof n, "Kopf %d", i + 1);
        em_txt(k, 14, 38 + i * 28, 0, n, &kz_15b, C_TINTE);
        if (!i) {
          em_txt(k, 160, 38, 0, "Bezug", &kz_15b, C_MATT);
          continue;
        }
        for (int a = 0; a < 3; a++) {
          float w = EMV.hat_v ? EML.v[i][a] - EMV.v[i][a] : EML.v[i][a];
          char v[16];
          em_delta(w, v, sizeof v);
          bool gelb = EMV.hat_v && fabsf(w) >= EM_VERSATZ_GELB;
          if (gelb && fabsf(w) > max) max = fabsf(w), gross = i;
          em_txt(k, 160 + a * 106, 38 + i * 28, 0, v, gelb ? &kz_15b : &kz_15b, gelb ? C_WARN : C_TINTE);
        }
      }
      char t[120];
      if (!EMV.hat_v) snprintf(t, sizeof t, "Abstand zu Kopf 1 in mm.");
      else if (gross < 0) snprintf(t, sizeof t, "Änderung seit der letzten Messung in mm. Alles im Rahmen.");
      else snprintf(t, sizeof t, "Änderung in mm. Kopf %d hat sich verschoben, das ist jetzt ausgeglichen.", gross + 1);
      em_txt(EM.root, 14, 214, 452, t, &kz_13, C_TINTE);
      em_knopf(236, 230, "Fertig", B_GO, em_zurueck_cb);
      break;
    }
    case E_ERG_RES: {
      bool gelb = false;
      for (int i = 0; i < 2; i++) {
        float neu = i ? EM.res_y : EM.res_x, alt = i ? EMV.y : EMV.x;
        bool g = EMV.hat_r && neu > 0 && fabsf(neu - alt) >= EM_RES_GELB;
        gelb |= g;
        lv_obj_t *k = card(EM.root);
        lv_obj_set_pos(k, 14 + i * 230, 56);
        lv_obj_set_size(k, 222, 126);
        lv_obj_set_style_pad_all(k, 0, 0);
        em_txt(k, 16, 12, 0, i ? "Vor und zurück" : "Links und rechts", &kz_15b, C_TINTE);
        char t[32];
        if (neu > 0) snprintf(t, sizeof t, "%.0f", neu);
        else snprintf(t, sizeof t, "-");
        lv_obj_t *z = em_txt(k, 16, 40, 0, t, &kz_48b, g ? C_WARN : C_TINTE);
        lv_obj_update_layout(z);
        if (neu > 0) em_txt(k, 24 + lv_obj_get_width(z), 67, 0, "Hz", &kz_18b, g ? C_WARN : C_TINTE);
        if (EMV.hat_r) snprintf(t, sizeof t, "vorher %.0f Hz", alt);
        else snprintf(t, sizeof t, "erste Messung");
        em_txt(k, 16, 100, 0, t, &kz_13, C_MATT);
      }
      em_txt(EM.root, 14, 196, 452, gelb ? "Deutlich anders als beim letzten Mal." : EM.res_x > 0 ? "Gemessen und gespeichert." : "Gemessen. Die Werte hat der U1 nicht gemeldet.", &kz_15b, C_TINTE);
      em_txt(EM.root, 14, 222, 452, gelb ? "Riemenspannung prüfen und ob der Drucker fest steht." : "Der U1 gleicht diese Schwingungen beim Drucken aus.", &kz_13, C_TINTE);
      em_knopf(236, 230, "Fertig", B_GO, em_zurueck_cb);
      break;
    }
    case E_FERTIG: {
      for (int i = 0; i < 4; i++)
        em_reihe(i, EM.wahl[i] ? EM.erg[i] : "übersprungen", EM.stand[i] == ES_GELB ? C_WARN : C_MATT, EM.stand[i] == ES_OK || EM.stand[i] == ES_GELB,
                 EM.wahl[i] ? em_detail_cb : NULL);
      if (EM.stand[EK_BETT] == ES_OK) em_knopf(14, 214, "Bettkarte ansehen", B_NORMAL, em_karte_cb);
      em_knopf(236, 230, "Fertig", B_GO, em_zu_cb);
      break;
    }
    default: break;
  }
  if (dlg) lv_obj_move_foreground(dlg);
}

static void em_tick(const state_t *st) {
  if (EM.phase == E_AUS) return;
  bool laeuft = EM.phase == E_REINIGEN || EM.phase == E_AB || EM.phase == E_VERSATZ || EM.phase == E_RES || EM.phase == E_BETT || EM.phase == E_SCHRAUBEN;
  if (laeuft && (st->klippy != KLIPPY_READY || st->job == JOB_PRINTING || st->job == JOB_PAUSED)) {
    M.running = 0;
    M.wait = NULL;
    SC.pending = 0;
    mr_konsole(false);
    alarm_close();
    em_ende();
    toast("Einmessen abgebrochen, der Drucker ist nicht mehr bereit");
    return;
  }
  if (EM.pruef == 1 && lv_tick_elaps(EM.pruef_seit) > 2200) { // ist der Wert des Kopfes angekommen?
    if (st->off_ok[EM.kopf]) {
      EM.pruef = 0;
      if (EM.kopf < PDS_TOOLS - 1) em_messen(EM.kopf + 1);
      else {
        bool alle = true;
        for (int i = 0; i < PDS_TOOLS; i++) alle &= st->off_ok[i];
        if (alle) em_versatz_auswerten(st);
        else em_versatz_fehler("Nicht alle Köpfe haben ein Ergebnis.");
      }
    } else if (lv_tick_elaps(EM.pruef_seit) > 8000) {
      EM.pruef = 0;
      em_versatz_fehler("Der U1 hat kein Ergebnis gemeldet.");
    }
    return;
  }
  if (EM.pruef == 2 && lv_tick_elaps(EM.pruef_seit) > 2200) {
    EM.pruef = 0;
    em_res_auswerten(st);
    return;
  }
  if (EM.pruef == 3) { // Höhenkarte für „Unterschied … mm“
    static mesh_t m;
    bool da = mesh_take(&m);
    if (!da && lv_tick_elaps(EM.mesh_seit) < 8000) return;
    EM.pruef = 0;
    char t[48] = "vermessen";
    if (da && m.ok) {
      char v[12];
      snprintf(v, sizeof v, "%.2f", m.hi - m.lo);
      em_komma(v);
      snprintf(t, sizeof t, "Unterschied %s mm", v);
    }
    EM.stand[EK_BETT] = ES_OK;
    snprintf(EM.erg[EK_BETT], sizeof EM.erg[0], "%s", t);
    if (EM.kette) em_schritt(EK_BETT + 1);
    return;
  }
  if (!EM.root) return;
  char g[16] = "", k[40] = "";
  int wert = -1;
  if (EM.phase == E_REINIGEN && EM.kopf >= 0) {
    const heater_t *h = &st->ext[EM.kopf];
    const char *t = !strcmp(st->action_code, "COOL_NOZZLE") ? "kühlt ab" : h->target > 0 && h->temp < h->target - 3 ? "heizt auf" : "wird gereinigt";
    char s[48];
    snprintf(s, sizeof s, "Kopf %d %s", EM.kopf + 1, t);
    lv_label_set_text(EM.step, s);
    snprintf(g, sizeof g, "%.0f°", h->temp);
    if (h->target > 0) snprintf(k, sizeof k, "von %.0f°", h->target), wert = (int)(1000 * h->temp / h->target);
  } else if (EM.phase == E_VERSATZ) {
    snprintf(g, sizeof g, "%d", EM.kopf + 1);
    snprintf(k, sizeof k, "von %d Köpfen", PDS_TOOLS);
    wert = 1000 * (EM.kopf * 2 + 1) / (PDS_TOOLS * 2);
  } else if (EM.phase == E_RES) {
    int a = st->res_phase; // 0 Start, 1 X, 2 Y, 3 auswerten
    lv_label_set_text(EM.step, a == 1 ? "Links und rechts" : a == 2 ? "Vor und zurück" : a == 3 ? "Werte werden berechnet" : "Der Drucker fährt in Position");
    if ((a == 1 || a == 2) && st->res_hz > 0) {
      snprintf(g, sizeof g, "%.0f", st->res_hz);
      snprintf(k, sizeof k, "Schwingungen/s");
      wert = (int)(1000 * st->res_hz / 100);
    }
    for (int i = 0; i < 4; i++) {
      lv_obj_set_style_text_color(EM.stufe[i], C(i == a ? C_TINTE : C_MATT), 0);
      lv_obj_set_style_border_color(EM.stufe[i], C(i <= a ? C_AKZENT : C_SPUR), 0);
    }
    int bw = a == 2 ? 2 : 1;
    if (bw != EM.bild_was) {
      EM.bild_was = bw;
      bild_leeren(EM.b);
      em_bild_resonanz(EM.b, bw);
      lv_obj_invalidate(EM.bild);
    }
  }
  if (!EM.gross) return;
  lv_label_set_text(EM.gross, g);
  lv_label_set_text(EM.klein, k);
  lv_obj_update_layout(EM.gross);
  lv_obj_set_x(EM.klein, 236 + (g[0] ? lv_obj_get_width(EM.gross) + 8 : 0));
  show(EM.bar, wert >= 0);
  if (wert >= 0) lv_bar_set_value(EM.bar, wert > 1000 ? 1000 : wert, LV_ANIM_OFF);
}

// Simulator: 0 Start, 1 Reinigen, 2 Platte ab, 3 Vermessen, 4 Platte auf, 5/6 Resonanz, 7/8 Ergebnisse, 9 Fehler, 10 Übersicht, 11 Wartung
static void em_debug(int w) {
  if (w == 11) return;
  static const int wie[11] = { E_START, E_REINIGEN, E_AB, E_VERSATZ, E_AUF, E_RES, E_RES, E_ERG_VERSATZ, E_ERG_RES, E_FEHLER, E_FERTIG };
  for (int i = 0; i < 4; i++) EM.wahl[i] = true;
  EM.kette = w == 2 || w == 4 || w == 10 || w == 0;
  EM.k = w >= 5 && w <= 6 ? EK_RES : EK_VERSATZ;
  EM.kopf = w == 3 ? 2 : 1;
  M.wait = w == 2 || w == 4 ? "wartet" : NULL;
  memset(&EMV, 0, sizeof EMV);
  memset(&EML, 0, sizeof EML);
  EMV.hat_v = EMV.hat_r = EML.hat_v = 1;
  static const float neu[4][3] = { { 0 }, { .212f, -.085f, .041f }, { -.134f, .061f, -.018f }, { .087f, .203f, .066f } };
  static const float ab[4][3] = { { 0 }, { .02f, -.01f, 0 }, { .12f, -.03f, .01f }, { -.01f, .02f, 0 } };
  for (int i = 0; i < 4; i++)
    for (int k = 0; k < 3; k++) EML.v[i][k] = neu[i][k], EMV.v[i][k] = neu[i][k] - ab[i][k];
  EM.res_x = 52, EM.res_y = 41, EMV.x = 53, EMV.y = 40;
  snprintf(EM.f_titel, sizeof EM.f_titel, "Kopf 3 ließ sich nicht vermessen");
  snprintf(EM.f_text, sizeof EM.f_text, "Meist klebt ein Rest an der Düse. Von außen säubern, dann „Nochmal“.\n\nprobe triggered prior to movement");
  static const char *const erg[4] = { "alle vier passen", "Kopf 3 um 0,12 mm verschoben", "Unterschied 0,14 mm", "X 52 Hz, Y 41 Hz" };
  for (int i = 0; i < 4; i++) EM.stand[i] = i == 1 ? ES_GELB : ES_OK, snprintf(EM.erg[i], sizeof EM.erg[0], "%s", erg[i]);
  EM.dauer = 43 * 60;
  em_zeigen(wie[w]);
  state_lock();
  g_state.ext[1].temp = 182, g_state.ext[1].target = 200;
  g_state.res_phase = w == 6 ? 2 : 1;
  g_state.res_hz = w == 6 ? 38 : 64;
  state_unlock();
  state_t st;
  state_lock();
  memcpy(&st, &g_state, sizeof st);
  state_unlock();
  if (w == 1 || w == 3 || w == 5 || w == 6) em_tick(&st);
}
