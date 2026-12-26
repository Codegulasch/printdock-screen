// Teil von ui.c: Seite Steuern – Drucker von vorne, Pfeile, Köpfe holen und ablegen

// Das Bett des U1 fährt in Z, der Kopf in X und Y. Z ist der Abstand Düse zu Bett: Z größer = Bett nach UNTEN.
// Ein Pfeil zeigt immer dorthin, wohin sich das Teil am Drucker wirklich bewegt.
static const struct { const lv_image_dsc_t *bild; int achse, dir; const char *text; } pfeile[6] = {
  { &sym_hoch, 1, 1, "nach hinten" }, { &sym_links, 0, -1, "nach links" }, { &sym_rechts, 0, 1, "nach rechts" }, { &sym_runter, 1, -1, "nach vorne" },
  { &sym_hoch, 2, -1, "Bett hoch" }, { &sym_runter, 2, 1, "Bett runter" } };
#define ST_MAX 270.f   // Druckfläche und Höhe
#define ST_HALT 5.f    // so weit vor der Düse halten große Schritte an
#define ST_HUB 20.f    // Abstand zum Bett beim Kopfwechsel
#define DR_W 186
#define DR_H 172

static struct {
  lv_obj_t *step_btn[4], *pfeil[6], *kopf_btn[5], *home_btn, *bild, *pos;
  bild_t *b;
  uint32_t gezeigt;
  int step;
  bool busy;              // Kopfwechsel läuft
  int will;               // Kopf 0–3 holen, -1 ablegen
  float ziel[3];
  uint32_t ziel_ms[3];
  lv_obj_t *fan_btn[3], *light_btn;
  int fan_sel;
} K;
static const float steps[4] = { 0.1f, 1, 10, 50 };

static void step_cb(lv_event_t *e) {
  K.step = (int)(intptr_t)lv_event_get_user_data(e);
  for (int i = 0; i < 4; i++) {
    lv_obj_remove_style(K.step_btn[i], &st_btn_go, 0);
    if (i == K.step) lv_obj_add_style(K.step_btn[i], &st_btn_go, 0);
  }
}
// Ziel eines Schritts innerhalb der Grenzen. NULL = darf fahren, sonst der Grund, warum nicht
static const char *jog_ziel(const float *p, int achse, int dir, float mm, float *z) {
  if (p[1] > ST_MAX && !(achse == 1 && dir < 0) && achse != 2) return "Erst nach vorne fahren, hier hängen die Köpfe";
  float min = achse == 2 && mm >= 10 ? ST_HALT : 0;
  *z = p[achse] + dir * mm;
  if (*z < min) *z = min;
  if (*z > ST_MAX) *z = ST_MAX;
  if ((*z - p[achse]) * dir > .001f) return NULL;
  if (achse != 2) return "Weiter geht es hier nicht";
  if (dir > 0) return "Das Bett ist ganz unten";
  return min > 0 && p[2] > 0 ? "Bett ist nah an der Düse, kleineren Schritt wählen" : "Das Bett ist ganz oben";
}
static void jog_cb(lv_event_t *e) {
  int i = (int)(intptr_t)lv_event_get_user_data(e), a = pfeile[i].achse;
  state_lock();
  bool homed = g_state.homed_xyz, da = g_state.has_pos;
  float p[3], z;
  memcpy(p, g_state.pos, sizeof p);
  state_unlock();
  if (K.busy) return;
  if (!homed || !da) {
    toast("Zuerst in die Grundstellung fahren");
    return;
  }
  // Der Drucker meldet die Position nur jede Sekunde: bei schnellem Tippen vom letzten Ziel aus weiterrechnen
  for (int k = 0; k < 3; k++)
    if (K.ziel_ms[k] && lv_tick_elaps(K.ziel_ms[k]) < 4000) p[k] = K.ziel[k];
  const char *nein = jog_ziel(p, a, pfeile[i].dir, steps[K.step], &z);
  if (nein) {
    toast(nein);
    return;
  }
  K.ziel[a] = z;
  K.ziel_ms[a] = lv_tick_get();
  if (!K.ziel_ms[a]) K.ziel_ms[a] = 1;
  // festes Ziel statt „um x mm weiter“: so kann auch ein doppelter Befehl nie über die Grenze fahren
  mr_gcode("G90\nG1 %c%.2f F%d", "XYZ"[a], z, a == 2 ? 600 : 6000);
}
static void home_cb(lv_event_t *e) { (void)e; memset(K.ziel_ms, 0, sizeof K.ziel_ms); mr_gcode("G28"); toast("Fährt in die Grundstellung …"); }
static void motors_cb(lv_event_t *e) { (void)e; memset(K.ziel_ms, 0, sizeof K.ziel_ms); mr_gcode("M84"); toast("Motoren aus"); }
static void fan_cb(lv_event_t *e) {
  static const char *g[3] = { "M107", "M106 S128", "M106 S255" };
  mr_gcode("%s", g[(int)(intptr_t)lv_event_get_user_data(e)]);
}

// ---- Köpfe. Die Firmware fährt beim Wechsel quer über das Bett, ohne es abzusenken: das macht PDS vorher.
static void kopf_befehl(char *g, size_t n, int kopf, bool homed, const float *p) {
  char hub[32] = "", t[24];
  if (!homed || p[2] < ST_HUB) snprintf(hub, sizeof hub, "G90\nG1 Z%.1f F600\n", ST_HUB);
  if (kopf < 0) snprintf(t, sizeof t, "PARK_EXTRUDER");
  else snprintf(t, sizeof t, "T%d A0", kopf); // A0: der echte Kopf, ohne Zuordnung aus dem letzten Druck
  snprintf(g, n, "%s%s%s\nM400", homed ? "" : "G28\n", hub, t);
}
static void kopf_los(void) {
  if (K.busy || !printer_ready() || M.running) {
    toast("Der Drucker ist gerade nicht bereit");
    return;
  }
  char g[160], t[64];
  state_lock();
  kopf_befehl(g, sizeof g, K.will, g_state.homed_xyz, g_state.pos);
  state_unlock();
  memset(K.ziel_ms, 0, sizeof K.ziel_ms);
  K.busy = true;
  mr_gcode_tag(TAG_KOPF, "%s", g);
  if (K.will < 0) snprintf(t, sizeof t, "Kopf wird abgelegt …");
  else snprintf(t, sizeof t, "Kopf %d wird geholt …", K.will + 1);
  toast(t);
}
static void kopf_cb(lv_event_t *e) {
  int k = (int)(intptr_t)lv_event_get_user_data(e);
  state_lock();
  bool homed = g_state.homed_xyz, schon = k >= 0 && g_state.halter[k] == 2, leer = true;
  for (int i = 0; i < PDS_TOOLS; i++) leer &= g_state.halter[i] == 1;
  state_unlock();
  if (K.busy) return;
  if (schon || (k < 0 && leer)) {
    toast(schon ? "Der Kopf ist schon im Schlitten" : "Alle Köpfe sind abgelegt");
    return;
  }
  K.will = k;
  if (homed) kopf_los();
  else confirm(k < 0 ? "Kopf ablegen?" : "Kopf holen?", "Der Drucker fährt zuerst in die Grundstellung und tastet dabei das Bett an, meist in der Mitte. Die Platte muss frei sein.", "Weiter", B_GO, kopf_los);
}
static void kopf_fertig(const state_t *st) {
  K.busy = false;
  if (st->done_ok) {
    toast(K.will < 0 ? "Kopf ist abgelegt" : "Kopf ist im Schlitten");
    return;
  }
  char t[320];
  snprintf(t, sizeof t, "Der Kopf wurde nicht richtig %s. Sieh nach, ob alle Köpfe gerade in ihren Ablagen hängen, und fahre dann in die Grundstellung.\n\nMeldung: %s",
           K.will < 0 ? "abgelegt" : "geholt", st->done_msg[0] ? st->done_msg : "keine");
  notice(K.will < 0 ? "Ablegen hat nicht geklappt" : "Holen hat nicht geklappt", t);
}

static lv_obj_t *small_btn(lv_obj_t *parent, const char *txt, btn_kind_t k, lv_event_cb_t cb, void *ud, int w, int h) {
  lv_obj_t *b = button(parent, txt, k, cb, ud);
  lv_obj_set_size(b, w, h);
  return b;
}
// Beschriftung und eine Reihe gleich breiter Knöpfe
static lv_obj_t *wahl(lv_obj_t *parent, const char *txt) {
  lv_obj_t *c = col(parent, 3);
  lv_obj_set_size(c, lv_pct(100), LV_SIZE_CONTENT);
  lv_obj_t *l = label(c, txt, &kz_13, C_MATT);
  lv_obj_set_width(l, lv_pct(100));
  return row(c, 4);
}
static lv_obj_t *wahl_btn(lv_obj_t *r, const char *txt, lv_event_cb_t cb, void *ud) {
  lv_obj_t *b = small_btn(r, txt, B_NORMAL, cb, ud, 10, 42);
  lv_obj_set_flex_grow(b, 1);
  return b;
}

// ---- Bild: Drucker von vorne. Links/rechts, hoch/runter stimmen mit den Pfeilen überein, hinten ist kleiner.
static void rechteck(bild_t *b, float x, float y, float w, float h, uint32_t c) {
  pkt_t p[4] = { { x, y }, { x + w, y }, { x + w, y + h }, { x, y + h } };
  bild_flaeche(b, p, 4, c);
}
static float dr_x(float x, float y) { return DR_W / 2.f + (x / ST_MAX - .5f) * (126 - 34 * y / ST_MAX); }
static void dr_kopf(bild_t *b, float x, float y, float k, uint32_t farbe, bool hat, bool heiss) {
  float w = 20 * k, h = 26 * k;
  pkt_t d[4] = { { x - 4 * k, y + h }, { x + 4 * k, y + h }, { x + 1.2f * k, y + h + 6 * k }, { x - 1.2f * k, y + h + 6 * k } };
  bild_flaeche(b, d, 4, heiss ? C_HEISS : 0x3C423E);
  pkt_t o[4] = { { x - w / 2, y }, { x + w / 2, y }, { x + w / 2 - 3 * k, y - 4 * k }, { x - w / 2 + 3 * k, y - 4 * k } };
  bild_flaeche(b, o, 4, 0xB9BFBA);
  rechteck(b, x - w / 2, y, w, h, 0x8C948D);
  rechteck(b, x + w / 2 - 4 * k, y, 4 * k, h, 0x6A726C);
  if (hat) rechteck(b, x - w / 2 + 3 * k, y + 5 * k, w - 9 * k, 9 * k, farbe);
}
static void dr_zeichnen(const state_t *st) {
  bild_t *b = K.b;
  bild_leeren(b);
  bool da = st->homed_xyz && st->has_pos;
  float x = da ? st->pos[0] : ST_MAX / 2, y = da ? st->pos[1] : ST_MAX / 2, z = da ? st->pos[2] : 100;
  x = LV_CLAMP(0, x, ST_MAX), y = LV_CLAMP(0, y, ST_MAX), z = LV_CLAMP(0, z, ST_MAX);
  // Gehäuse
  rechteck(b, 8, 4, DR_W - 16, 162, 0x59615B);
  rechteck(b, 16, 12, DR_W - 32, 146, 0xDDE0DB);
  pkt_t boden[4] = { { 16, 158 }, { DR_W - 16, 158 }, { DR_W - 36, 138 }, { 36, 138 } };
  bild_flaeche(b, boden, 4, 0xC9CEC8);
  // Ablagen hinten mit den Köpfen, die dort hängen
  rechteck(b, 28, 14, DR_W - 56, 5, 0x6A726C);
  int aktiv = -1;
  for (int i = 0; i < PDS_TOOLS; i++) {
    float kx = 45 + i * 32;
    if (st->halter[i] == 2 || (st->halter[i] == 0 && st->active_tool == i)) {
      aktiv = i;
      rechteck(b, kx - 6, 19, 12, 3, 0xA9B0AA); // leerer Platz
    } else dr_kopf(b, kx, 24, .72f, st->slot[i].color, st->slot[i].loaded, st->ext[i].temp > 60);
  }
  // Bett: Höhe aus Z, Düse steht fest
  const float duese = 86;
  float by = duese + z * .2f;
  pkt_t h = { dr_x(0, ST_MAX), by - 11 }, r = { dr_x(ST_MAX, ST_MAX), by - 11 }, v = { dr_x(ST_MAX, 0), by + 13 }, l = { dr_x(0, 0), by + 13 };
  pkt_t platte[4] = { h, r, v, l };
  rechteck(b, DR_W / 2.f - 5, by + 13, 10, LV_MAX(0, 156 - by - 13), 0x9AA09B); // Führung
  rechteck(b, l.x, l.y, v.x - l.x, 5, st->bed.temp > 45 ? 0x9C4A22 : 0x3F4541);
  bild_flaeche(b, platte, 4, st->bed.temp > 45 ? 0xE0935E : 0x747C75);
  for (int i = 1; i < 5; i++) {
    float t = i * ST_MAX / 5;
    pkt_t a[2] = { { dr_x(t, 0), by + 13 }, { dr_x(t, ST_MAX), by - 11 } }, q[2] = { { dr_x(0, t), by + 13 - t / ST_MAX * 24 }, { dr_x(ST_MAX, t), by + 13 - t / ST_MAX * 24 } };
    bild_linie(b, a, 2, .8f, 0xA7ADA8);
    bild_linie(b, q, 2, .8f, 0xA7ADA8);
  }
  // Schlitten mit Kopf, die Düse trifft bei Z 0 genau auf das Bett
  float k = 1.15f - .3f * y / ST_MAX, dy = duese + 13 - y / ST_MAX * 24, hx = dr_x(x, y), oben = dy - 32 * k;
  if (da) bild_ellipse(b, hx, by + 13 - y / ST_MAX * 24, 9 * k, 2.6f * k, 0x4E544F);
  rechteck(b, 16, oben + 2 * k, DR_W - 32, 3, 0x59615B);
  if (aktiv >= 0) dr_kopf(b, hx, oben, k, st->slot[aktiv].color, st->slot[aktiv].loaded, st->ext[aktiv].temp > 60);
  else rechteck(b, hx - 9 * k, oben - 3 * k, 18 * k, 12 * k, 0x3C423E);
  lv_obj_invalidate(K.bild);
}

// ---- Mehr: Vorheizen, Lüfter, Licht, Motoren
static void mehr_open(lv_event_t *e) {
  (void)e;
  lv_obj_t *b = ov_open(23, "Heizen, Lüfter, Licht", false);
  lv_obj_t *hr = wahl(b, "Vorheizen");
  wahl_btn(hr, "PLA", pla_cb, NULL);
  wahl_btn(hr, "PETG", petg_cb, NULL);
  wahl_btn(hr, "Aus", cool_cb, NULL);
  lv_obj_t *lr = wahl(b, "Lüfter");
  static const char *ll[] = { "Aus", "50 %", "100 %" };
  for (int i = 0; i < 3; i++) K.fan_btn[i] = wahl_btn(lr, ll[i], fan_cb, (void *)(intptr_t)i);
  K.fan_sel = -1;
  lv_obj_t *br = row(b, 6);
  K.light_btn = button(br, "Licht", B_NORMAL, light_cb, NULL);
  lv_obj_set_flex_grow(K.light_btn, 1);
  lv_obj_set_flex_grow(button(br, "Motoren aus", B_NORMAL, motors_cb, NULL), 1);
}
static void mehr_update(const state_t *st) {
  if (!(OV.root && OV.kind == 23)) return;
  show(K.light_btn, light_available(st));
  btn_text(K.light_btn, st->light == 1 ? "Licht aus" : "Licht an");
  int f = st->fan < 0.01f ? 0 : st->fan < 0.75f ? 1 : 2;
  if (f == K.fan_sel) return;
  K.fan_sel = f;
  for (int i = 0; i < 3; i++) {
    lv_obj_remove_style(K.fan_btn[i], &st_btn_go, 0);
    if (i == f) lv_obj_add_style(K.fan_btn[i], &st_btn_go, 0);
  }
}

static void page_control(lv_obj_t *p) {
  bool busy = K.busy; // beim Neuaufbau (Akzentfarbe) weiter gesperrt
  memset(&K, 0, sizeof K);
  K.busy = busy;
  lv_obj_t *c = col(p, 6);
  lv_obj_set_size(c, lv_pct(100), lv_pct(100));
  lv_obj_t *f = box(c);
  lv_obj_set_width(f, lv_pct(100));
  lv_obj_set_flex_grow(f, 1);
  static const int ort[6][2] = { { 48, 0 }, { 0, 48 }, { 96, 48 }, { 48, 96 }, { 346, 0 }, { 346, 96 } };
  for (int i = 0; i < 6; i++) {
    lv_obj_t *b = small_btn(f, "", B_NORMAL, jog_cb, (void *)(intptr_t)i, i < 4 ? 46 : 54, i < 4 ? 46 : 70);
    lv_obj_set_pos(b, ort[i][0], ort[i][1]);
    lv_obj_t *im = lv_image_create(b);
    lv_image_set_src(im, pfeile[i].bild);
    lv_obj_set_style_image_recolor(im, C(C_TINTE), 0);
    lv_obj_set_style_image_recolor_opa(im, LV_OPA_COVER, 0);
    lv_obj_center(im);
    K.pfeil[i] = b;
  }
  lv_obj_set_pos(label(f, "Kopf", &kz_13b, C_TINTE), 55, 63);
  lv_obj_t *l = label(f, "Bett", &kz_13b, C_TINTE);
  lv_obj_set_pos(l, 346, 75);
  lv_obj_set_width(l, 54);
  lv_obj_set_style_text_align(l, LV_TEXT_ALIGN_CENTER, 0);
  K.pos = label(f, "", &kz_12, C_MATT);
  lv_obj_set_pos(K.pos, 0, 150);
  K.bild = bild_neu(f, DR_W, DR_H, &K.b);
  lv_obj_set_pos(K.bild, 151, 0);
  // Köpfe
  lv_obj_t *kr = row(c, 5);
  for (int i = 0; i < 5; i++) {
    char t[12];
    snprintf(t, sizeof t, "Kopf %d", i + 1);
    K.kopf_btn[i] = wahl_btn(kr, i < 4 ? t : "Ablegen", kopf_cb, (void *)(intptr_t)(i < 4 ? i : -1));
  }
  // Schritt und Rest
  lv_obj_t *sr = row(c, 5);
  static const char *sl[] = { "0,1", "1", "10", "50 mm" };
  for (int i = 0; i < 4; i++) K.step_btn[i] = small_btn(sr, sl[i], B_NORMAL, step_cb, (void *)(intptr_t)i, i < 3 ? 42 : 60, 42);
  K.home_btn = wahl_btn(sr, "Grundstellung", home_cb, NULL);
  small_btn(sr, "Mehr", B_NORMAL, mehr_open, NULL, 62, 42);
  K.step = 2;
  lv_obj_add_style(K.step_btn[2], &st_btn_go, 0);
}

static void update_control(const state_t *st) {
  bool printing = st->job == JOB_PRINTING || st->job == JOB_PAUSED;
  bool ruhig = !st->main_state[0] || !strcmp(st->main_state, "IDLE");
  bool ok = st->klippy == KLIPPY_READY && !printing && ruhig && !K.busy && !M.running;
  for (int i = 0; i < 6; i++) enable(K.pfeil[i], ok);
  for (int i = 0; i < 5; i++) enable(K.kopf_btn[i], ok);
  enable(K.home_btn, ok);
  lv_label_set_text(title_lbl, printing ? "Steuern gesperrt, Druck läuft" : K.busy ? "Kopfwechsel läuft" : page_titles[PAGE_CONTROL]);
  // Bild und Knöpfe nur bei Änderung neu
  uint32_t h = 2166136261u;
#define MIX(v) h = (h ^ (uint32_t)(v)) * 16777619u
  MIX(st->homed_xyz), MIX(st->has_pos), MIX(st->bed.temp > 45), MIX(st->active_tool);
  for (int i = 0; i < 3; i++) MIX((int)(st->pos[i] * 10));
  for (int i = 0; i < PDS_TOOLS; i++) MIX(st->halter[i]), MIX(st->slot[i].color), MIX(st->slot[i].loaded), MIX(st->ext[i].temp > 60);
#undef MIX
  if (h == K.gezeigt) return;
  K.gezeigt = h;
  dr_zeichnen(st);
  for (int i = 0; i < 4; i++) {
    lv_obj_remove_style(K.kopf_btn[i], &st_btn_go, 0);
    if (st->halter[i] == 2) lv_obj_add_style(K.kopf_btn[i], &st_btn_go, 0);
  }
  char t[80];
  if (st->homed_xyz && st->has_pos) snprintf(t, sizeof t, "Bett %.1f mm unter Düse", st->pos[2]);
  else snprintf(t, sizeof t, "Erst Grundstellung");
  komma(t);
  lv_label_set_text(K.pos, t);
}
