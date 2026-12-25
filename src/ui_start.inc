// Teil von ui.c: sicher starten – Datei-Check, „Ist die Platte frei?“, Blick auf die erste Schicht

// ---- Datei-Check: Düse, Temperatur, Bettgröße
typedef struct { int art; char text[150]; } befund_t; // art 0 passt, 1 Hinweis, 2 Problem
static const struct { const char *typ; int von, bis; } temp_bereich[] = {
  { "PLA", 185, 245 }, { "PETG", 215, 275 }, { "PCTG", 230, 280 }, { "TPU", 195, 255 }, { "ABS", 220, 285 }, { "ASA", 225, 285 },
  { "PVA", 180, 230 }, { "BVOH", 180, 230 }, { "HIPS", 215, 260 }, { "PC", 240, 300 }, { "PA", 235, 300 }, { "PET", 250, 300 }, { "PP", 200, 260 },
};
static void komma(char *t) { for (; *t; t++) if (*t == '.') *t = ','; }
static int befund(befund_t *b, int n, int art, const char *fmt, ...) {
  if (n >= 6) return n;
  va_list a;
  va_start(a, fmt);
  vsnprintf(b[n].text, sizeof b[n].text, fmt, a);
  va_end(a);
  b[n].art = art;
  return n + 1;
}
static int datei_check(const jobinfo_t *j, const int *map, const state_t *st, const sz_info_t *z, befund_t *b) {
  int n = 0;
  bool duese_ok = false, temp_ok = false;
  for (int i = 0; i < j->n; i++) {
    const ji_fil_t *f = &j->f[i];
    if (!f->used) continue;
    int t = map[i];
    const slot_t *s = &st->slot[t];
    if (f->nozzle > 0 && st->nozzle[t] > 0) {
      if (fabsf(f->nozzle - st->nozzle[t]) > 0.01f) {
        char x[16], y[16];
        snprintf(x, sizeof x, "%.1f", f->nozzle), snprintf(y, sizeof y, "%.1f", st->nozzle[t]);
        komma(x), komma(y);
        n = befund(b, n, 2, "Kopf %d hat eine Düse mit %s mm, die Datei braucht %s mm.", t + 1, y, x);
      } else duese_ok = true;
    }
    if (f->temp > 0 && s->loaded && s->type_raw[0])
      for (size_t k = 0; k < sizeof temp_bereich / sizeof *temp_bereich; k++) {
        size_t l = strlen(temp_bereich[k].typ);
        if (strncmp(s->type_raw, temp_bereich[k].typ, l) || (s->type_raw[l] && s->type_raw[l] != '-' && s->type_raw[l] != ' ')) continue;
        if (f->temp < temp_bereich[k].von) n = befund(b, n, 2, "%d° sind zu kalt für %s an Kopf %d.", f->temp, s->material, t + 1);
        else if (f->temp > temp_bereich[k].bis) n = befund(b, n, 2, "%d° sind zu heiß für %s an Kopf %d.", f->temp, s->material, t + 1);
        else temp_ok = true;
        break;
      }
  }
  if (z->ok) {
    const float rand = 0.6f;
    const char *wo = z->gx0 < -rand ? "links" : z->gx1 > GV_BED + rand ? "rechts" : z->gy0 < -rand ? "vorne" : z->gy1 > GV_BED + rand ? "hinten" : NULL;
    if (wo) n = befund(b, n, 2, "Der Druck ragt %s über das Bett hinaus.", wo);
    if (z->hoehe > GV_BED + rand) n = befund(b, n, 2, "Das Teil ist %.0f mm hoch, der U1 schafft %.0f mm.", z->hoehe, GV_BED);
    if (!n) {
      char t[60] = "";
      snprintf(t, sizeof t, "%s%s", duese_ok ? "Düse, " : "", temp_ok ? "Temperatur, " : "");
      size_t l = strlen(t);
      if (l) t[l - 2] = 0;
      n = befund(b, n, 0, l ? "%s und Bettgröße passen." : "%sBettgröße passt.", t);
    }
  } else if (z->fehler) n = befund(b, n, 1, "Die Datei enthält keine Schichten, Größe und Vorschau fehlen.");
  else n = befund(b, n, 1, "Datei wird geprüft …");
  return n;
}
// Oben: Teil im Raum, daneben Name, Zeit, Gewicht und Maße; darunter die Prüfung
static void prep_kopfteil(lv_obj_t *b, const jobinfo_t *j) {
  char t[160], d[32], u[16];
  lv_obj_t *r = row(b, 12);
  lv_obj_t *c = card(r);
  lv_obj_set_size(c, SZ_W, SZ_H);
  lv_obj_set_style_pad_all(c, 0, 0);
  lv_obj_set_style_clip_corner(c, true, 0);
  PR.bild = bild_neu(c, SZ_W, SZ_H, &PR.b);
  bild_spule(PR.b, 56, 16, 86, j->n && j->f[0].has_color ? j->f[0].color : C_SPUR, 0.8f, false);
  PR.seq = 0;
  lv_obj_t *k = col(r, 2);
  lv_obj_set_flex_grow(k, 1);
  lv_obj_set_height(k, SZ_H);
  lv_obj_t *n = label(k, PR.name, &kz_15b, C_TINTE);
  lv_obj_set_width(n, lv_pct(100));
  lv_label_set_long_mode(n, LV_LABEL_LONG_WRAP);
  lv_obj_set_style_max_height(n, 38, 0);
  if (j->est > 0) {
    fmt_dur(d, sizeof d, j->est);
    label(k, d, &kz_30b, C_TINTE);
    time_t end = time(NULL) + (time_t)j->est;
    strftime(u, sizeof u, "%H:%M", localtime(&end));
    snprintf(t, sizeof t, "fertig gegen %s", u);
    label(k, t, &kz_13, C_MATT);
  }
  if (j->weight > 0) {
    snprintf(t, sizeof t, "%.0f g Filament", j->weight);
    label(k, t, &kz_13, C_MATT);
  }
  PR.masse = label(k, "", &kz_13, C_MATT);
  PR.pruef = card(b);
  lv_obj_set_size(PR.pruef, lv_pct(100), LV_SIZE_CONTENT);
  lv_obj_set_style_pad_hor(PR.pruef, 10, 0);
  lv_obj_set_style_pad_ver(PR.pruef, 8, 0);
  lv_obj_set_flex_flow(PR.pruef, LV_FLEX_FLOW_COLUMN);
  lv_obj_set_style_pad_row(PR.pruef, 4, 0);
  PR.pruef_alt[0] = 0;
}
static void prep_pruefen(const state_t *st) {
  if (!PR.pruef || !PR.ji || !PR.ji->ok) return;
  static sz_info_t z;
  sz_info(&z);
  if (z.ok && z.seq != PR.seq) {
    PR.seq = z.seq;
    sz_bild(bild_punkte(PR.b));
    lv_obj_invalidate(PR.bild);
    lv_label_set_text_fmt(PR.masse, "%.0f × %.0f × %.0f mm", z.x1 - z.x0, z.y1 - z.y0, z.hoehe);
  }
  befund_t b[6];
  int n = datei_check(PR.ji, PR.map, st, &z, b);
  char neu[700] = "";
  PR.schwer = false;
  PR.schwer_text[0] = 0;
  for (int i = 0; i < n; i++) {
    size_t l = strlen(neu);
    snprintf(neu + l, sizeof neu - l, "%d%s", b[i].art, b[i].text);
    if (b[i].art < 2) continue;
    PR.schwer = true;
    l = strlen(PR.schwer_text);
    snprintf(PR.schwer_text + l, sizeof PR.schwer_text - l, "%s%s", l ? "\n" : "", b[i].text);
  }
  if (!strcmp(neu, PR.pruef_alt)) return;
  snprintf(PR.pruef_alt, sizeof PR.pruef_alt, "%s", neu);
  lv_obj_clean(PR.pruef);
  for (int i = 0; i < n; i++) {
    lv_obj_t *r = row(PR.pruef, 8);
    lv_obj_set_flex_align(r, LV_FLEX_ALIGN_START, LV_FLEX_ALIGN_CENTER, LV_FLEX_ALIGN_CENTER);
    label(r, b[i].art == 0 ? ICON_OK : ICON_WARN, &kz_icons_14, b[i].art == 0 ? C_GUT : b[i].art == 1 ? C_MATT : C_FEHL);
    lv_obj_t *t = label(r, b[i].text, b[i].art == 2 ? &kz_13b : &kz_13, b[i].art == 2 ? C_FEHL : C_TINTE);
    lv_obj_set_flex_grow(t, 1);
    lv_label_set_long_mode(t, LV_LABEL_LONG_WRAP);
  }
}

// ---- Ansicht mit Kamerabild, Satz und Knöpfen (17 Platte frei?, 18 erste Schicht)
static void cam_frage(int kind, const char *title, const char *text) {
  lv_obj_t *b = ov_open(kind, title, true);
  lv_obj_remove_flag(b, LV_OBJ_FLAG_SCROLLABLE);
  lv_obj_set_flex_align(b, LV_FLEX_ALIGN_START, LV_FLEX_ALIGN_CENTER, LV_FLEX_ALIGN_CENTER);
  lv_obj_t *c = card(b);
  lv_obj_set_size(c, 300, 172);
  lv_obj_set_style_pad_all(c, 0, 0);
  lv_obj_set_style_clip_corner(c, true, 0);
  CAM.obj = lv_image_create(c);
  lv_obj_center(CAM.obj);
  CAM.lbl = label(c, "Bild wird geladen …", &kz_13, C_MATT);
  lv_obj_center(CAM.lbl);
  lv_obj_t *t = label(b, text, &kz_13, C_TINTE);
  lv_obj_set_width(t, lv_pct(100));
  lv_label_set_long_mode(t, LV_LABEL_LONG_WRAP);
  lv_obj_set_style_text_align(t, LV_TEXT_ALIGN_CENTER, 0);
  CAM.pending = false;
  CAM.req = 0;
}
static confirm_cb_t pf_ja, pf_zurueck;
static void pf_ja_cb(lv_event_t *e) {
  (void)e;
  ov_close(NULL);
  if (pf_ja) pf_ja();
}
static void pf_nein_cb(lv_event_t *e) {
  (void)e;
  ov_close(NULL);
  if (pf_zurueck) pf_zurueck();
}
static void platte_frei(confirm_cb_t ja, confirm_cb_t zurueck) {
  state_lock();
  bool kam = g_state.camera >= 0;
  state_unlock();
  if (!kam) {
    confirm_ex("Ist die Platte frei?", "Die Druckplatte muss leer und sauber sein, sonst fährt der Kopf ins alte Teil.", "Ja, starten", B_GO, ja, "Zurück", NULL);
    return;
  }
  pf_ja = ja;
  pf_zurueck = zurueck;
  cam_frage(17, "Ist die Platte frei?", "Sie muss leer und sauber sein, sonst fährt der Kopf ins alte Teil.");
  lv_obj_set_flex_grow(button(OV.foot, "Zurück", B_NORMAL, pf_nein_cb, NULL), 1);
  lv_obj_set_flex_grow(button(OV.foot, "Ja, starten", B_GO, pf_ja_cb, NULL), 2);
}

// Nach der ersten Schicht einmal nachfragen. Der Druck läuft weiter, die Ansicht schließt sich nach 90 Sekunden.
static void es_offset_cb(lv_event_t *e) {
  ov_close(NULL);
  tune_open(e);
}
static void es_stopp_cb(lv_event_t *e) {
  ov_close(NULL);
  stop_cb(e);
}
static void erste_schicht_zeigen(void) {
  cam_frage(18, "Erste Schicht", "Haftet sie überall und ist sie gleichmäßig? Der Druck läuft weiter.");
  lv_obj_set_flex_grow(button(OV.foot, "Stopp", B_RED, es_stopp_cb, NULL), 1);
  lv_obj_set_flex_grow(button(OV.foot, "Z-Offset", B_NORMAL, es_offset_cb, NULL), 1);
  lv_obj_set_flex_grow(button(OV.foot, "Sieht gut aus", B_GO, ov_close, NULL), 2);
}
static bool ansicht_ruht(void);
static void erste_schicht(const state_t *st) {
  static int vorher = -1;
  static uint32_t auf;
  if (OV.root && OV.kind == 18 && (st->job != JOB_PRINTING || lv_tick_elaps(auf) > 90000)) ov_close(NULL);
  int l = st->job == JOB_PRINTING ? st->layer : -1;
  bool jetzt = vorher == 1 && l == 2;
  vorher = l;
  if (!jetzt || !g_cfg.first_layer || st->camera < 0 || OV.root || dlg || ansicht_ruht()) return;
  erste_schicht_zeigen();
  auf = lv_tick_get();
}
