#include "ui.h"
#include <math.h>
#include <stdlib.h>
#include <stdio.h>
#include <string.h>
#include <stdarg.h>
#include <time.h>
#include <unistd.h>
#include "config.h"
#include "data.h"
#include "bild.h"
#include "display.h"
#include "farben.h"
#include "gview.h"
#include "http.h"
#include "moonraker.h"
#include "state.h"

// ---------------------------------------------------------------- Gemeinsames Design (hell), Farben siehe farben.h

#define C_GRUND F_GRUND
#define C_FLAECHE F_FLAECHE
#define C_TINTE F_TINTE
#define C_MATT F_MATT
#define C_LINIE F_LINIE
#define C_SPUR F_SPUR
#define C_GUT F_GUT            // Status: läuft, in Ordnung (unabhängig vom Akzent)
#define C_WARN F_WARNUNG       // Status: wartet, knapp
#define C_FEHL F_STOERUNG      // Status: Störung
#define C_AKZENT g_akz.akzent  // Knöpfe, Fortschritt, Auswahl (Einstellung „Akzentfarbe“)
#define C_DUNKEL g_akz.dunkel  // Leiste links, Kopfzeilen

#define ICON_HOME "\xEF\x80\x95"     // f015
#define ICON_SPOOL "\xEF\x86\x92"    // f192
#define ICON_LIST "\xEF\x83\x8A"     // f0ca
#define ICON_MOVE "\xEF\x82\xB2"     // f0b2
#define ICON_WRENCH "\xEF\x82\xAD"   // f0ad
#define ICON_COG "\xEF\x80\x93"      // f013
#define ICON_WARN "\xEF\x81\xB1"     // f071
#define ICON_WIFI "\xEF\x87\xAB"     // f1eb
#define ICON_CAM "\xEF\x80\xB0"      // f030
#define ICON_PRINTER "\xEF\x80\xAF"  // f02f
#define ICON_CLOSE "\xEF\x80\x8D"    // f00d
#define ICON_EDIT "\xEF\x8C\x83"     // f303
#define ICON_MINUS "\xEF\x81\xA8"    // f068
#define ICON_PLUS "\xEF\x81\xA7"     // f067
#define ICON_TRASH "\xEF\x87\xB8"    // f1f8
#define ICON_NEXT "\xEF\x81\x94"     // f054
#define ICON_FILE "\xEF\x85\x9B"     // f15b
#define ICON_HISTORY "\xEF\x87\x9A"  // f1da
#define ICON_SLIDERS "\xEF\x87\x9E"  // f1de
#define ICON_OK "\xEF\x81\x98"       // f058
#define ICON_FAIL "\xEF\x81\x97"     // f057
#define ICON_REFRESH "\xEF\x80\xA1"  // f021
#define ICON_PLAY "\xEF\x81\x8B"     // f04b

LV_IMAGE_DECLARE(sym_home);
LV_IMAGE_DECLARE(sym_spule);
LV_IMAGE_DECLARE(sym_liste);
LV_IMAGE_DECLARE(sym_bewegen);
LV_IMAGE_DECLARE(sym_wartung);
LV_IMAGE_DECLARE(sym_regler);
LV_IMAGE_DECLARE(sym_hoch);
LV_IMAGE_DECLARE(sym_runter);
LV_IMAGE_DECLARE(sym_links);
LV_IMAGE_DECLARE(sym_rechts);

static lv_color_t C(uint32_t c) { return lv_color_hex(c); }

static lv_style_t st_card, st_btn, st_btn_pr, st_btn_go, st_btn_go_pr, st_btn_red, st_btn_dis, st_btn_weiss, st_chip;

static void styles_init(void) {
  lv_style_init(&st_card);
  lv_style_set_bg_color(&st_card, C(C_FLAECHE));
  lv_style_set_bg_opa(&st_card, LV_OPA_COVER);
  lv_style_set_radius(&st_card, 8);
  lv_style_set_pad_all(&st_card, 0);
  lv_style_set_clip_corner(&st_card, true);

  lv_style_init(&st_btn);
  lv_style_set_bg_color(&st_btn, C(C_FLAECHE));
  lv_style_set_bg_opa(&st_btn, LV_OPA_COVER);
  lv_style_set_radius(&st_btn, 8);
  lv_style_set_text_color(&st_btn, C(C_TINTE));
  lv_style_set_text_font(&st_btn, &kz_13b);
  lv_style_init(&st_btn_pr);
  lv_style_set_bg_color(&st_btn_pr, C(C_SPUR));

  lv_style_init(&st_btn_go);
  lv_style_set_bg_color(&st_btn_go, C(C_AKZENT));
  lv_style_set_text_color(&st_btn_go, C(0xFFFFFF));
  lv_style_init(&st_btn_go_pr);
  lv_style_set_bg_color(&st_btn_go_pr, C(C_DUNKEL));

  lv_style_init(&st_btn_red);
  lv_style_set_text_color(&st_btn_red, C(C_FEHL));

  lv_style_init(&st_btn_weiss);
  lv_style_set_bg_color(&st_btn_weiss, C(C_GRUND));

  lv_style_init(&st_btn_dis);
  lv_style_set_opa(&st_btn_dis, LV_OPA_40);

  lv_style_init(&st_chip);
  lv_style_set_bg_color(&st_chip, C(C_GRUND));
  lv_style_set_bg_opa(&st_chip, LV_OPA_COVER);
  lv_style_set_radius(&st_chip, 6);
  lv_style_set_pad_hor(&st_chip, 8);
  lv_style_set_pad_ver(&st_chip, 3);
  lv_style_set_text_font(&st_chip, &kz_12);
  lv_style_set_text_color(&st_chip, C(C_MATT));
}

// ---------------------------------------------------------------- Bausteine

static lv_obj_t *box(lv_obj_t *parent) {
  lv_obj_t *o = lv_obj_create(parent);
  lv_obj_remove_style_all(o);
  lv_obj_remove_flag(o, LV_OBJ_FLAG_SCROLLABLE);
  lv_obj_remove_flag(o, LV_OBJ_FLAG_CLICKABLE);
  return o;
}
static lv_obj_t *card(lv_obj_t *parent) {
  lv_obj_t *o = box(parent);
  lv_obj_add_style(o, &st_card, 0);
  return o;
}
static lv_obj_t *label(lv_obj_t *parent, const char *txt, const lv_font_t *font, uint32_t color) {
  lv_obj_t *l = lv_label_create(parent);
  lv_obj_set_style_text_font(l, font, 0);
  lv_obj_set_style_text_color(l, C(color), 0);
  lv_label_set_text(l, txt ? txt : "");
  return l;
}
static lv_obj_t *row(lv_obj_t *parent, int gap) {
  lv_obj_t *o = box(parent);
  lv_obj_set_flex_flow(o, LV_FLEX_FLOW_ROW);
  lv_obj_set_style_pad_column(o, gap, 0);
  lv_obj_set_width(o, lv_pct(100));
  lv_obj_set_height(o, LV_SIZE_CONTENT);
  return o;
}
static lv_obj_t *col(lv_obj_t *parent, int gap) {
  lv_obj_t *o = box(parent);
  lv_obj_set_flex_flow(o, LV_FLEX_FLOW_COLUMN);
  lv_obj_set_style_pad_row(o, gap, 0);
  return o;
}

// Weiße Knöpfe auf weißem Kasten wären unsichtbar, dort sind sie grau
static bool auf_weiss(lv_obj_t *o) {
  for (; o; o = lv_obj_get_parent(o))
    if (lv_obj_get_style_bg_opa(o, 0) > LV_OPA_50) return lv_color_to_u32(lv_obj_get_style_bg_color(o, 0)) == lv_color_to_u32(C(C_FLAECHE));
  return false;
}
typedef enum { B_NORMAL, B_GO, B_RED } btn_kind_t;
static lv_obj_t *button(lv_obj_t *parent, const char *txt, btn_kind_t kind, lv_event_cb_t cb, void *ud) {
  lv_obj_t *b = lv_obj_create(parent);
  lv_obj_remove_style_all(b);
  lv_obj_remove_flag(b, LV_OBJ_FLAG_SCROLLABLE);
  lv_obj_add_style(b, &st_btn, 0);
  if (auf_weiss(parent)) lv_obj_add_style(b, &st_btn_weiss, 0);
  lv_obj_add_style(b, &st_btn_pr, LV_STATE_PRESSED);
  if (kind == B_GO) {
    lv_obj_add_style(b, &st_btn_go, 0);
    lv_obj_add_style(b, &st_btn_go_pr, LV_STATE_PRESSED);
  } else if (kind == B_RED) lv_obj_add_style(b, &st_btn_red, 0);
  lv_obj_add_style(b, &st_btn_dis, LV_STATE_DISABLED);
  lv_obj_set_height(b, 44);
  lv_obj_t *l = lv_label_create(b);
  lv_label_set_text(l, txt);
  lv_obj_center(l);
  if (cb) lv_obj_add_event_cb(b, cb, LV_EVENT_CLICKED, ud);
  return b;
}
static void btn_text(lv_obj_t *b, const char *txt) { lv_label_set_text(lv_obj_get_child(b, 0), txt); }
static void enable(lv_obj_t *o, bool on) {
  if (on) lv_obj_remove_state(o, LV_STATE_DISABLED);
  else lv_obj_add_state(o, LV_STATE_DISABLED);
}
static void show(lv_obj_t *o, bool on) {
  if (on) lv_obj_remove_flag(o, LV_OBJ_FLAG_HIDDEN);
  else lv_obj_add_flag(o, LV_OBJ_FLAG_HIDDEN);
}
static lv_obj_t *bar(lv_obj_t *parent, int h) {
  lv_obj_t *b = lv_bar_create(parent);
  lv_obj_remove_style_all(b);
  lv_obj_set_height(b, h);
  lv_obj_set_style_bg_color(b, C(C_SPUR), LV_PART_MAIN);
  lv_obj_set_style_bg_opa(b, LV_OPA_COVER, LV_PART_MAIN);
  lv_obj_set_style_radius(b, h / 2, LV_PART_MAIN);
  lv_obj_set_style_bg_color(b, C(C_AKZENT), LV_PART_INDICATOR);
  lv_obj_set_style_bg_opa(b, LV_OPA_COVER, LV_PART_INDICATOR);
  lv_obj_set_style_radius(b, h / 2, LV_PART_INDICATOR);
  lv_bar_set_range(b, 0, 1000);
  return b;
}
static lv_obj_t *overline(lv_obj_t *parent, const char *txt) { return label(parent, txt, &kz_13b, C_MATT); }

// Zustand: Farbe und Form, damit er auch ohne Farbe erkennbar ist
#define C_HEISS 0xC8452E // glühend: Düse, Bett beim Aufheizen
typedef enum { Z_KEIN, Z_LAEUFT, Z_WARTET, Z_FREI, Z_STOERUNG } zustand_t;
static void zustand_zeigen(lv_obj_t *l, zustand_t z) {
  static const char *zeichen[] = { "", ICON_PLAY, "\xEF\x81\x8C", "", ICON_WARN };
  static const uint32_t farbe[] = { C_MATT, C_GUT, C_WARN, C_MATT, C_FEHL };
  lv_label_set_text_static(l, zeichen[z]);
  lv_obj_set_style_text_color(l, C(farbe[z]), 0);
  lv_obj_set_style_border_width(l, z == Z_FREI ? 3 : 0, 0);
  lv_obj_set_style_border_color(l, C(C_MATT), 0);
  lv_obj_set_style_radius(l, LV_RADIUS_CIRCLE, 0);
  lv_obj_set_size(l, z == Z_FREI ? 14 : LV_SIZE_CONTENT, z == Z_FREI ? 14 : LV_SIZE_CONTENT);
  if (z == Z_KEIN) lv_obj_add_flag(l, LV_OBJ_FLAG_HIDDEN);
  else lv_obj_remove_flag(l, LV_OBJ_FLAG_HIDDEN);
}
#define C_TEIL 0x8C948D // graue Druckerteile
// Druckkopf; x, y: hintere obere Ecke, k: Kantenlänge
static void zeichne_kopf(bild_t *b, float x, float y, float k, bool hot) {
  float u = y + k + k * 1.15f; // vordere untere Ecke
  pkt_t d[4] = { { x - k * .34f, u - k * .22f }, { x + k * .34f, u - k * .22f }, { x + k * .1f, u + k * .34f }, { x - k * .1f, u + k * .34f } };
  bild_flaeche(b, d, 4, hot ? C_HEISS : 0x59615B);
  bild_quader(b, x, y, k, k, k * 1.15f, C_TEIL);
  if (!hot) return;
  for (int i = -1; i <= 1; i++) { // Wärme neben und unter der Düse
    float wx = x + i * k * .55f, wy = u + k * (i ? .16f : .5f);
    pkt_t w[4] = { { wx, wy }, { wx - k * .09f, wy + k * .12f }, { wx + k * .09f, wy + k * .24f }, { wx, wy + k * .36f } };
    bild_linie(b, w, 4, k * .1f, C_HEISS);
  }
}
// Dunkle Kopfzeile der Vollbild-Ansichten; gibt die Überschrift zurück
static lv_obj_t *kopf(lv_obj_t *root, const char *title, lv_event_cb_t zu) {
  lv_obj_t *head = box(root);
  lv_obj_set_size(head, lv_pct(100), 44);
  lv_obj_set_style_bg_color(head, C(C_DUNKEL), 0);
  lv_obj_set_style_bg_opa(head, LV_OPA_COVER, 0);
  lv_obj_set_style_pad_left(head, 14, 0);
  lv_obj_t *t = label(head, title, &kz_18b, 0xFFFFFF);
  lv_obj_set_width(t, zu ? 404 : 450);
  lv_label_set_long_mode(t, LV_LABEL_LONG_DOT);
  lv_obj_align(t, LV_ALIGN_LEFT_MID, 0, 0);
  if (zu) {
    lv_obj_t *x = box(head);
    lv_obj_add_flag(x, LV_OBJ_FLAG_CLICKABLE);
    lv_obj_add_event_cb(x, zu, LV_EVENT_CLICKED, NULL);
    lv_obj_set_size(x, 52, 44);
    lv_obj_align(x, LV_ALIGN_RIGHT_MID, 0, 0);
    lv_obj_center(label(x, ICON_CLOSE, &kz_icons_22, 0xFFFFFF));
  }
  return t;
}

// ---------------------------------------------------------------- Rahmen

static lv_obj_t *scr, *rail_btn[PAGE_COUNT], *page[PAGE_COUNT], *title_lbl, *title_ic, *status_lbl, *ic_cam, *ic_wifi, *ic_prn, *toast_lbl;
static page_t cur_page = PAGE_START;
static int exit_code;
static uint32_t last_rev = 0xFFFFFFFF;
static const char *page_titles[PAGE_COUNT] = { "Druck", "Filament", "Aufträge", "Steuern", "Wartung", "Einstellungen" };
static const lv_image_dsc_t *page_icons[PAGE_COUNT] = { &sym_home, &sym_spule, &sym_liste, &sym_bewegen, &sym_wartung, &sym_regler };

static lv_timer_t *toast_timer;
static void toast_hide(lv_timer_t *t) {
  (void)t;
  show(toast_lbl, false);
  toast_timer = NULL;
}
static void toast(const char *txt) {
  lv_label_set_text(toast_lbl, txt);
  show(toast_lbl, true);
  lv_obj_move_foreground(toast_lbl);
  if (toast_timer) lv_timer_delete(toast_timer);
  toast_timer = lv_timer_create(toast_hide, 2500, NULL);
  lv_timer_set_repeat_count(toast_timer, 1);
}

// Rückfrage-Dialog
typedef void (*confirm_cb_t)(void);
static lv_obj_t *dlg;
static confirm_cb_t dlg_cb, dlg_cancel_cb;
// Ist schon ein Dialog offen, wartet der nächste hier – sonst ginge z. B. „Druckplatte abnehmen“ verloren
#define DLG_WAIT 6
static struct dlg_item {
  char title[64], text[300], ok[32], cancel[32];
  bool has_ok;
  btn_kind_t kind;
  confirm_cb_t cb, cancel_cb;
} dlg_wait[DLG_WAIT];
static int dlg_nwait;
static void confirm_ex(const char *title, const char *text, const char *ok, btn_kind_t kind, confirm_cb_t cb, const char *cancel, confirm_cb_t cancel_cb);
static void dlg_close(lv_event_t *e) {
  (void)e;
  if (dlg) lv_obj_delete_async(dlg);
  dlg = NULL;
  if (!dlg_nwait) return;
  struct dlg_item d = dlg_wait[0];
  memmove(dlg_wait, dlg_wait + 1, sizeof *dlg_wait * --dlg_nwait);
  confirm_ex(d.title, d.text, d.has_ok ? d.ok : NULL, d.kind, d.cb, d.cancel, d.cancel_cb);
}
static void dlg_cancel(lv_event_t *e) {
  confirm_cb_t cb = dlg_cancel_cb;
  dlg_close(e);
  if (cb) cb();
}
static void dlg_ok(lv_event_t *e) {
  confirm_cb_t cb = dlg_cb;
  dlg_close(e);
  if (cb) cb();
}
static void confirm(const char *title, const char *text, const char *ok, btn_kind_t kind, confirm_cb_t cb) {
  confirm_ex(title, text, ok, kind, cb, "Abbrechen", NULL);
}
// Hinweis mit nur einem Knopf
static void notice(const char *title, const char *text) { confirm_ex(title, text, NULL, B_GO, NULL, "OK", NULL); }
static void confirm_ex(const char *title, const char *text, const char *ok, btn_kind_t kind, confirm_cb_t cb, const char *cancel, confirm_cb_t cancel_cb) {
  ui_wake(); // ein Dialog im dunklen Display hilft niemandem
  if (dlg) {
    if (dlg_nwait >= DLG_WAIT) return;
    struct dlg_item *d = &dlg_wait[dlg_nwait++];
    snprintf(d->title, sizeof d->title, "%s", title);
    snprintf(d->text, sizeof d->text, "%s", text);
    snprintf(d->ok, sizeof d->ok, "%s", ok ? ok : "");
    snprintf(d->cancel, sizeof d->cancel, "%s", cancel);
    d->has_ok = ok != NULL;
    d->kind = kind;
    d->cb = cb;
    d->cancel_cb = cancel_cb;
    return;
  }
  dlg_cb = cb;
  dlg_cancel_cb = cancel_cb;
  dlg = box(lv_layer_top());
  lv_obj_add_flag(dlg, LV_OBJ_FLAG_CLICKABLE);
  lv_obj_set_size(dlg, lv_pct(100), lv_pct(100));
  lv_obj_set_style_bg_color(dlg, C(C_TINTE), 0);
  lv_obj_set_style_bg_opa(dlg, LV_OPA_40, 0);
  lv_obj_t *c = card(dlg);
  lv_obj_set_size(c, 320, LV_SIZE_CONTENT);
  lv_obj_center(c);
  lv_obj_set_style_pad_all(c, 16, 0);
  lv_obj_set_flex_flow(c, LV_FLEX_FLOW_COLUMN);
  lv_obj_set_style_pad_row(c, 8, 0);
  label(c, title, &kz_18b, C_TINTE);
  lv_obj_t *t = label(c, text, &kz_13, C_MATT);
  lv_obj_set_width(t, lv_pct(100));
  lv_label_set_long_mode(t, LV_LABEL_LONG_WRAP);
  lv_obj_t *r = row(c, 8);
  lv_obj_set_style_pad_top(r, 6, 0);
  lv_obj_t *b1 = button(r, cancel, ok ? B_NORMAL : B_GO, dlg_cancel, NULL);
  lv_obj_set_flex_grow(b1, 1);
  if (ok) lv_obj_set_flex_grow(button(r, ok, kind, dlg_ok, NULL), 1);
}

// ---------------------------------------------------------------- Vollbild-Ansicht (Details, Auswahl, Anpassen)

static struct {
  lv_obj_t *root, *body, *foot, *title;
  int kind; // 1 Anpassen, 2 Datei, 3 Verlauf, 4 PrintDock-Auftrag, 5 Spule wählen, 6 Vorbereiten, 7 Kamera, 8 Druck fertig, 9 Objekte, 10 Bettschrauben, 11 Pause planen, 12 Schichten, 13 Bettkarte, 14 Spule wechseln, 15 Mehr zum Filament
  int idx;
} OV;
static bool ly_pickmode;
static void prep_back(void);
static void sp_open_cb(lv_event_t *e);
static bool sp_plan(char *name, size_t n, char *wann, size_t w, float *dauer);
static void sp_absagen(const char *grund);
static void leise_hand_cb(lv_event_t *e);
static bool leise_hand(void);
static void do_shutdown(void);
static void koepfe_open(lv_event_t *e);
static void platte_frei(confirm_cb_t ja, confirm_cb_t zurueck);
static const char *action_text(const char *ac);
static bool el_an(void);
static void el_x_cb(void);
static void ov_close(lv_event_t *e) {
  if (e && OV.root && OV.kind == 24 && el_an()) { // Endless Print läuft: das Kreuz hält ihn an
    el_x_cb();
    return;
  }
  if (OV.root && OV.kind == 12 && ly_pickmode) {
    prep_back();
    return;
  }
  if (OV.root) lv_obj_delete_async(OV.root);
  OV.root = NULL;
  OV.kind = 0;
}
static lv_obj_t *ov_open(int kind, const char *title, bool with_foot) {
  if (OV.root) lv_obj_delete_async(OV.root);
  OV.kind = kind;
  OV.root = box(lv_layer_top());
  lv_obj_add_flag(OV.root, LV_OBJ_FLAG_CLICKABLE);
  lv_obj_set_size(OV.root, lv_pct(100), lv_pct(100));
  lv_obj_set_style_bg_color(OV.root, C(C_GRUND), 0);
  lv_obj_set_style_bg_opa(OV.root, LV_OPA_COVER, 0);
  OV.title = kopf(OV.root, title, ov_close);
  OV.body = col(OV.root, 6);
  lv_obj_set_pos(OV.body, 0, 44);
  lv_obj_set_size(OV.body, lv_pct(100), 320 - 44 - (with_foot ? 56 : 0));
  lv_obj_set_style_pad_hor(OV.body, 12, 0);
  lv_obj_set_style_pad_ver(OV.body, 8, 0);
  lv_obj_add_flag(OV.body, LV_OBJ_FLAG_SCROLLABLE | LV_OBJ_FLAG_CLICKABLE); // klickbar, sonst greift das Wischen nur über Knöpfen
  lv_obj_set_scroll_dir(OV.body, LV_DIR_VER);
  OV.foot = NULL;
  if (with_foot) {
    OV.foot = row(OV.root, 8);
    lv_obj_set_pos(OV.foot, 0, 320 - 54);
    lv_obj_set_style_pad_hor(OV.foot, 12, 0);
  }
  return OV.body;
}

// Zeile „Bezeichnung … Wert“ in Detailansichten
static lv_obj_t *kv(lv_obj_t *parent, const char *k, const char *v) {
  lv_obj_t *r = row(parent, 8);
  lv_obj_set_flex_align(r, LV_FLEX_ALIGN_SPACE_BETWEEN, LV_FLEX_ALIGN_CENTER, LV_FLEX_ALIGN_CENTER);
  lv_obj_set_style_border_color(r, C(C_LINIE), 0);
  lv_obj_set_style_border_width(r, 1, 0);
  lv_obj_set_style_border_side(r, LV_BORDER_SIDE_BOTTOM, 0);
  lv_obj_set_style_pad_bottom(r, 4, 0);
  label(r, k, &kz_13, C_MATT);
  lv_obj_t *l = label(r, v, &kz_13b, C_TINTE);
  lv_obj_set_style_max_width(l, 270, 0);
  lv_obj_set_style_text_align(l, LV_TEXT_ALIGN_RIGHT, 0);
  return l;
}

// Vorschaubild (oder Symbol, wenn es keins gibt)
static lv_obj_t *thumb_box(lv_obj_t *parent, const thumb_t *t, int size, const char *icon) {
  lv_obj_t *b = box(parent);
  lv_obj_set_size(b, size, size);
  lv_obj_set_style_radius(b, 8, 0);
  lv_obj_set_style_bg_color(b, C(C_GRUND), 0);
  lv_obj_set_style_bg_opa(b, LV_OPA_COVER, 0);
  lv_obj_set_style_clip_corner(b, true, 0);
  if (t && t->ok) {
    lv_obj_t *im = lv_image_create(b);
    lv_image_set_src(im, &t->dsc);
    int m = t->dsc.header.w > t->dsc.header.h ? t->dsc.header.w : t->dsc.header.h;
    lv_image_set_scale(im, (uint32_t)(256 * (size - 6) / (m ? m : 1)));
    lv_obj_center(im);
  } else {
    lv_obj_t *l = label(b, icon, size > 60 ? &kz_icons_22 : &kz_icons_14, C_LINIE);
    lv_obj_center(l);
  }
  return b;
}

// Listeneintrag: Bild, Titel, zwei Zeilen, Pfeil
static lv_obj_t *list_item(lv_obj_t *parent, const thumb_t *t, const char *icon, const char *title, const char *sub, const char *meta, uint32_t meta_color,
                           lv_event_cb_t cb, void *ud) {
  lv_obj_t *c = card(parent);
  lv_obj_set_size(c, lv_pct(100), 66);
  lv_obj_set_style_pad_all(c, 5, 0);
  lv_obj_set_style_pad_right(c, 8, 0);
  lv_obj_set_flex_flow(c, LV_FLEX_FLOW_ROW);
  lv_obj_set_flex_align(c, LV_FLEX_ALIGN_START, LV_FLEX_ALIGN_CENTER, LV_FLEX_ALIGN_CENTER);
  lv_obj_set_style_pad_column(c, 10, 0);
  lv_obj_add_flag(c, LV_OBJ_FLAG_CLICKABLE);
  lv_obj_add_style(c, &st_btn_pr, LV_STATE_PRESSED);
  thumb_box(c, t, 54, icon);
  lv_obj_t *tc = col(c, 1);
  lv_obj_set_flex_grow(tc, 1);
  lv_obj_set_height(tc, LV_SIZE_CONTENT);
  lv_obj_t *n = label(tc, title, &kz_15b, C_TINTE);
  lv_obj_set_width(n, lv_pct(100));
  lv_label_set_long_mode(n, LV_LABEL_LONG_DOT);
  lv_obj_t *s = label(tc, sub, &kz_13, C_MATT);
  lv_obj_set_width(s, lv_pct(100));
  lv_label_set_long_mode(s, LV_LABEL_LONG_DOT);
  if (meta && *meta) {
    lv_obj_t *m = label(tc, meta, &kz_12, meta_color);
    lv_obj_set_width(m, lv_pct(100));
    lv_label_set_long_mode(m, LV_LABEL_LONG_DOT);
  }
  label(c, ICON_NEXT, &kz_icons_14, C_LINIE);
  if (cb) lv_obj_add_event_cb(c, cb, LV_EVENT_CLICKED, ud);
  return c;
}

// Daten aus dem Hintergrund (gehören der Oberfläche, bis ein neuer Stand kommt)
static files_t *SF;
static history_t *SH;
static pd_t *SP;
static devinfo_t *SI;

static lv_obj_t *scroll_col(lv_obj_t *parent, int gap) {
  lv_obj_t *l = col(parent, gap);
  lv_obj_set_width(l, lv_pct(100));
  lv_obj_add_flag(l, LV_OBJ_FLAG_SCROLLABLE | LV_OBJ_FLAG_CLICKABLE); // klickbar, sonst greift das Wischen nur über Knöpfen
  lv_obj_set_scroll_dir(l, LV_DIR_VER);
  lv_obj_set_scrollbar_mode(l, LV_SCROLLBAR_MODE_ACTIVE);
  return l;
}

static void nav_cb(lv_event_t *e) { ui_show((page_t)(intptr_t)lv_event_get_user_data(e)); }

// ---------------------------------------------------------------- Großer Alarm: ganzes Display pulsiert, bis jemand tippt
static struct {
  lv_obj_t *root;
  uint32_t since, c0, c1;
  bool still;
} AL;
static void alarm_anim(void *o, int32_t v) { lv_obj_set_style_bg_color(o, lv_color_mix(C(AL.c1), C(AL.c0), (uint8_t)v), 0); }
static void alarm_close(void) {
  if (AL.root) lv_obj_delete_async(AL.root);
  AL.root = NULL;
}
static void alarm_cb(lv_event_t *e) {
  (void)e;
  alarm_close();
}
// red: Störung, sonst „braucht dich“ (gelb)
static void alarm_show(bool red, const char *title, const char *text) {
  if (!g_cfg.alarm) return;
  ui_wake();
  if (AL.root) lv_obj_delete(AL.root);
  AL.c0 = red ? C_FEHL : 0xF2B705;
  AL.c1 = red ? 0x6E1022 : 0xFFE07A;
  AL.since = lv_tick_get();
  AL.still = false;
  uint32_t fg = red ? 0xFFFFFF : C_TINTE;
  AL.root = box(lv_layer_sys());
  lv_obj_set_size(AL.root, lv_pct(100), lv_pct(100));
  lv_obj_set_style_bg_opa(AL.root, LV_OPA_COVER, 0);
  lv_obj_set_style_bg_color(AL.root, C(AL.c0), 0);
  lv_obj_set_style_pad_all(AL.root, 24, 0);
  lv_obj_set_style_pad_row(AL.root, 10, 0);
  lv_obj_set_flex_flow(AL.root, LV_FLEX_FLOW_COLUMN);
  lv_obj_set_flex_align(AL.root, LV_FLEX_ALIGN_CENTER, LV_FLEX_ALIGN_START, LV_FLEX_ALIGN_START);
  lv_obj_add_flag(AL.root, LV_OBJ_FLAG_CLICKABLE);
  lv_obj_add_event_cb(AL.root, alarm_cb, LV_EVENT_CLICKED, NULL);
  label(AL.root, ICON_WARN, &kz_icons_22, fg);
  lv_obj_t *t = label(AL.root, title, &kz_30b, fg);
  lv_obj_set_width(t, lv_pct(100));
  lv_label_set_long_mode(t, LV_LABEL_LONG_WRAP);
  t = label(AL.root, text, &kz_15b, fg);
  lv_obj_set_width(t, lv_pct(100));
  lv_label_set_long_mode(t, LV_LABEL_LONG_WRAP);
  lv_obj_set_style_max_height(t, 110, 0);
  lv_obj_set_style_margin_bottom(t, 8, 0);
  lv_obj_t *ab = box(AL.root); // die ganze Fläche nimmt die Berührung an
  lv_obj_set_size(ab, lv_pct(100), 50);
  lv_obj_set_style_radius(ab, 8, 0);
  lv_obj_set_style_bg_color(ab, C(C_FLAECHE), 0);
  lv_obj_set_style_bg_opa(ab, LV_OPA_COVER, 0);
  lv_obj_center(label(ab, "Verstanden", &kz_15b, red ? C_FEHL : C_TINTE));
  lv_anim_t a;
  lv_anim_init(&a);
  lv_anim_set_var(&a, AL.root);
  lv_anim_set_exec_cb(&a, alarm_anim);
  lv_anim_set_values(&a, 0, 255);
  lv_anim_set_duration(&a, 550);
  lv_anim_set_playback_duration(&a, 550);
  lv_anim_set_repeat_count(&a, LV_ANIM_REPEAT_INFINITE);
  lv_anim_start(&a);
}
// true = Display wach halten. Nach 10 Minuten hört das Pulsieren auf, nach 30 gilt wieder die normale Ruhe.
static bool alarm_tick(const state_t *st) {
  if (!AL.root) return false;
  uint32_t t = lv_tick_elaps(AL.since);
  if (st->job == JOB_PRINTING && st->nexc == 0 && t > 3000 && st->klippy == KLIPPY_READY) { // läuft wieder, z. B. aus PrintDock fortgesetzt
    alarm_close();
    return false;
  }
  if (t > 600000 && !AL.still) {
    AL.still = true;
    lv_anim_delete(AL.root, alarm_anim);
    lv_obj_set_style_bg_color(AL.root, C(AL.c0), 0);
  }
  return t < 1800000;
}

// ---------------------------------------------------------------- Seite: Druck

static struct {
  lv_obj_t *busy, *idle, *problem;
  // Druck läuft
  lv_obj_t *name, *sub, *pct, *eta, *fin, *gramm, *layer, *naechst, *btn_pause, *btn_mitte, *btn_hilfe, *btn_naechst, *btn_stopp, *bild, *kopf, *ring, *strahl, *grund, *zahl, *zahl_txt, *hbar;
  bild_t *b, *b_kopf, *b_strahl;
  uint32_t b_farbe, kopf_farbe, sz_seq, strahl_neu;
  int b_voll, kopf_nr;
  const void *b_quelle;
  char b_datei[128];
  int ansicht;          // was die Startseite im Druck zeigt (A_…)
  float dx, dy;         // letzte Stelle der Düse über dem Teil
  bool weg;             // fertiges Teil ist abgenommen
  bool raum;            // das räumliche Bild ist da (sonst Vorschaubild oder Spule)
  // Bereit
  lv_obj_t *bett;
  bild_t *b_bett;
  uint32_t bett_farbe;
  lv_obj_t *idle_vor, *idle_title, *idle_sub, *idle_go, *idle_ab, *idle_dot, *idle_mat, *heute, *danach;
  char go_id[48], go_path[200], go_name[120];
  bool wartung, geplant;
  // Köpfe und Bett (in beiden Zuständen)
  lv_obj_t *t_card[2][5], *t_val[2][5], *t_lbl[2][5], *t_sub[2][5];
  bild_t *t_b[2][5];
  uint32_t t_farbe[2][5];
  int t_voll[2][5];
  // Problem
  lv_obj_t *prob_title, *prob_text;
  lv_obj_t *light_busy, *light_idle, *cam_busy, *cam_idle;
} S;

static void light_cb(lv_event_t *e) {
  (void)e;
  state_lock();
  int on = g_state.light;
  state_unlock();
  mr_gcode("%s", on == 1 ? g_cfg.light_off : g_cfg.light_on);
}
static bool light_available(const state_t *st) { return st->light != -1 && g_cfg.light_on[0]; }
static char pause_kurz[130];     // dasselbe als Überschrift für die Startseite
static int pause_art;            // 0 selbst pausiert, 1 geplant oder Makro, 2 Störung
static char pause_reason[300];   // Grund der letzten Pause, die nicht vom Display kam
static uint32_t user_pause_tick; // wann der Nutzer selbst auf Pause getippt hat
static void pause_cb(lv_event_t *e) {
  (void)e;
  state_lock();
  job_t j = g_state.job;
  state_unlock();
  if (j != JOB_PAUSED) user_pause_tick = lv_tick_get();
  mr_post(j == JOB_PAUSED ? "/printer/print/resume" : "/printer/print/pause");
  toast(j == JOB_PAUSED ? "Druck wird fortgesetzt …" : "Druck wird pausiert …");
}
static void do_cancel(void) {
  mr_post("/printer/print/cancel");
  toast("Druck wird abgebrochen …");
}
static void stop_cb(lv_event_t *e) {
  (void)e;
  confirm("Druck abbrechen?", "Der laufende Druck wird beendet. Das lässt sich nicht rückgängig machen.", "Abbrechen", B_RED, do_cancel);
}

// ---------------------------------------------------------------- Kamera (Standbild, erneuert sich laufend)
static struct {
  camimg_t *img;      // zuletzt gezeigtes Bild (bleibt, bis ein neues kommt)
  lv_obj_t *obj, *lbl;
  bool pending;
  uint32_t req;
} CAM;
static void cam_open(lv_event_t *e) {
  (void)e;
  lv_obj_t *b = ov_open(7, "Kamera", false);
  lv_obj_remove_flag(b, LV_OBJ_FLAG_SCROLLABLE);
  lv_obj_set_flex_align(b, LV_FLEX_ALIGN_CENTER, LV_FLEX_ALIGN_CENTER, LV_FLEX_ALIGN_CENTER);
  CAM.obj = lv_image_create(b);
  CAM.lbl = label(b, "Bild wird geladen …", &kz_13, C_MATT);
  if (CAM.img && CAM.img->ok) {
    lv_image_set_src(CAM.obj, &CAM.img->dsc);
    lv_obj_add_flag(CAM.lbl, LV_OBJ_FLAG_HIDDEN);
  }
  CAM.pending = false;
  CAM.req = 0;
}
static bool el_kamera(camimg_t *c);
static void cam_tick(void) {
  camimg_t *c = data_take_camera();
  if (c && el_kamera(c)) c = NULL;
  bool open = OV.root && (OV.kind == 7 || OV.kind == 17 || OV.kind == 18);
  if (c) {
    CAM.pending = false;
    if (open && c->ok) {
      lv_image_set_src(CAM.obj, &c->dsc);
      lv_obj_add_flag(CAM.lbl, LV_OBJ_FLAG_HIDDEN);
      data_free_camera(CAM.img);
      CAM.img = c;
    } else {
      if (open) {
        lv_label_set_text(CAM.lbl, c->err);
        lv_obj_remove_flag(CAM.lbl, LV_OBJ_FLAG_HIDDEN);
      }
      data_free_camera(c);
    }
  }
  if (!open) return;
  if (CAM.pending && lv_tick_elaps(CAM.req) > 8000) CAM.pending = false;
  if (!CAM.pending && (!CAM.req || lv_tick_elaps(CAM.req) > 800)) {
    data_want_camera(OV.kind == 7 ? 456 : 300, OV.kind == 7 ? 256 : 172);
    CAM.pending = true;
    CAM.req = lv_tick_get();
  }
}

// ---------------------------------------------------------------- Druck anpassen (Geschwindigkeit, Fluss, Z-Offset, Temperaturen, Lüfter)

enum { TU_SPEED, TU_FLOW, TU_Z, TU_NOZZLE, TU_BED, TU_FAN, TU_N };
static struct {
  lv_obj_t *val[TU_N];
  float local[TU_N];
  uint32_t touched[TU_N];
} TU;
static const char *tu_names[TU_N] = { "Geschwindigkeit", "Fluss", "Z-Offset", "Düse", "Bett", "Bauteillüfter" };
static const float tu_steps[TU_N][4] = { { -10, 10, 0, 0 }, { -1, 1, 0, 0 }, { -0.05f, -0.01f, 0.01f, 0.05f }, { -5, 5, 0, 0 }, { -5, 5, 0, 0 }, { -10, 10, 0, 0 } };

static float tu_state_value(int i, const state_t *st) {
  int t = st->active_tool < 0 ? 0 : st->active_tool;
  switch (i) {
    case TU_SPEED: return st->speed_factor * 100;
    case TU_FLOW: return st->extrude_factor * 100;
    case TU_Z: return st->z_offset;
    case TU_NOZZLE: return st->ext[t].target;
    case TU_BED: return st->bed.target;
    default: return st->fan * 100;
  }
}
static void tu_show(const state_t *st) {
  uint32_t now = lv_tick_get();
  for (int i = 0; i < TU_N; i++) {
    if (!TU.val[i]) continue;
    if (now - TU.touched[i] > 3000) TU.local[i] = tu_state_value(i, st);
    char b[24];
    if (i == TU_Z) snprintf(b, sizeof b, "%+.2f mm", TU.local[i]);
    else if (i == TU_NOZZLE || i == TU_BED) snprintf(b, sizeof b, "%.0f °C", TU.local[i]);
    else snprintf(b, sizeof b, "%.0f %%", TU.local[i]);
    lv_label_set_text(TU.val[i], b);
  }
}
static void tu_cb(lv_event_t *e) {
  int code = (int)(intptr_t)lv_event_get_user_data(e);
  int i = code / 10, k = code % 10;
  float v = TU.local[i] + tu_steps[i][k];
  state_t st;
  state_lock();
  memcpy(&st, &g_state, sizeof st);
  state_unlock();
  static const char *names[PDS_TOOLS] = { "extruder", "extruder1", "extruder2", "extruder3" };
  int t = st.active_tool < 0 ? 0 : st.active_tool;
  switch (i) {
    case TU_SPEED: v = v < 10 ? 10 : v > 300 ? 300 : v; mr_gcode("M220 S%d", (int)(v + 0.5f)); break;
    case TU_FLOW: v = v < 50 ? 50 : v > 150 ? 150 : v; mr_gcode("M221 S%d", (int)(v + 0.5f)); break;
    case TU_Z: mr_gcode("SET_GCODE_OFFSET Z_ADJUST=%.3f MOVE=1", tu_steps[i][k]); break;
    case TU_NOZZLE: v = v < 0 ? 0 : v > 300 ? 300 : v; mr_gcode("SET_HEATER_TEMPERATURE HEATER=%s TARGET=%d", names[t], (int)v); break;
    case TU_BED: v = v < 0 ? 0 : v > 110 ? 110 : v; mr_gcode("SET_HEATER_TEMPERATURE HEATER=heater_bed TARGET=%d", (int)v); break;
    default: v = v < 0 ? 0 : v > 100 ? 100 : v; mr_gcode("M106 S%d", (int)(v * 255 / 100 + 0.5f)); break;
  }
  TU.local[i] = v;
  TU.touched[i] = lv_tick_get();
  tu_show(&st);
}
// ---------------------------------------------------------------- Teile überspringen (Klipper EXCLUDE_OBJECT)
#define OB_BED 270.0f   // Druckfläche des U1 in mm
#define OB_MAP 200      // Kantenlänge der Draufsicht in Pixeln
static struct {
  lv_obj_t *rect[24], *item[24], *tag[24];
  int n;
  char pending[48];
} OB;
// Klipper-Korrektur für das Überspringen (klipper-fix): 1 aktiv, 0 erst nach Neustart, -1 nicht möglich/aus
static int skip_fix(void) {
  char l[512];
  int r = -1;
  FILE *f = fopen("/proc/mounts", "r");
  while (f && fgets(l, sizeof l, f))
    if (strstr(l, "/klippy/extras/exclude_object.py ")) r = 1;
  if (f) fclose(f);
  if (r == 1) return 1;
  f = fopen("/userdata/printdock-screen/klipper-fix/status", "r");
  if (f) fclose(f); // Haken lief schon und hat sich dagegen entschieden
  else if (!access("/userdata/printdock-screen/klipper-fix/exclude_object.py", R_OK)) r = 0;
  return r;
}
static void ob_do(void) {
  if (!OB.pending[0]) return;
  if (strchr(OB.pending, ' ')) mr_gcode("EXCLUDE_OBJECT NAME=\"%s\"", OB.pending);
  else mr_gcode("EXCLUDE_OBJECT NAME=%s", OB.pending);
  toast("Teil wird übersprungen");
}
static void ob_short(const char *name, char *out, int n) {
  // Slicer-Namen kürzen: „Gehaeuse.stl_id_0_copy_0“ → „Gehaeuse“
  snprintf(out, n, "%s", name);
  char *p = strstr(out, ".stl");
  if (!p) p = strstr(out, ".3mf");
  if (!p) p = strstr(out, "_id_");
  if (p && p > out) *p = 0;
  for (char *q = out; *q; q++)
    if (*q == '_') *q = ' ';
}
static void ob_pick(lv_event_t *e) {
  int i = (int)(intptr_t)lv_event_get_user_data(e);
  state_lock();
  bool ok = i < g_state.nobj && !g_state.obj[i].excluded;
  char name[48], nice[64];
  if (ok) snprintf(name, sizeof name, "%s", g_state.obj[i].name);
  int left = 0;
  for (int k = 0; k < g_state.nobj; k++) left += !g_state.obj[k].excluded;
  state_unlock();
  if (!ok) return;
  if (left <= 1) {
    notice("Letztes Teil", "Das ist das letzte Teil im Druck. Um es nicht zu drucken, den Druck stoppen.");
    return;
  }
  snprintf(OB.pending, sizeof OB.pending, "%s", name);
  ob_short(name, nice, sizeof nice);
  char t[300];
  if (skip_fix() == 1) snprintf(t, sizeof t, "„%s“ wird ab jetzt nicht mehr gedruckt. Das lässt sich nicht rückgängig machen; die anderen Teile laufen weiter.", nice);
  else
    snprintf(t, sizeof t, "„%s“ wird nicht mehr gedruckt, das ist endgültig. Achtung: Die Korrektur für den U1 ist nicht aktiv. Bei mehrfarbigen Drucken lieber nicht überspringen, und danach nicht pausieren.", nice);
  confirm("Teil überspringen?", t, "Überspringen", B_RED, ob_do);
}
static void ob_show(const state_t *st) {
  if (!(OV.root && OV.kind == 9)) return;
  for (int i = 0; i < OB.n && i < st->nobj; i++) {
    bool ex = st->obj[i].excluded, cur = !ex && !strcmp(st->cur_obj, st->obj[i].name);
    uint32_t c = ex ? C_LINIE : cur ? C_AKZENT : C_WARN;
    if (OB.rect[i]) {
      lv_obj_set_style_bg_color(OB.rect[i], C(c), 0);
      lv_obj_set_style_bg_opa(OB.rect[i], ex ? LV_OPA_40 : LV_OPA_80, 0);
    }
    lv_label_set_text(OB.tag[i], ex ? "übersprungen" : cur ? "druckt gerade" : "");
    lv_obj_set_style_opa(OB.item[i], ex ? LV_OPA_50 : LV_OPA_COVER, 0);
  }
}
static void objects_open(lv_event_t *e) {
  (void)e;
  state_t st;
  state_lock();
  memcpy(&st, &g_state, sizeof st);
  state_unlock();
  lv_obj_t *b = ov_open(9, "Teil überspringen", false);
  memset(&OB, 0, sizeof OB);
  lv_obj_set_flex_flow(b, LV_FLEX_FLOW_ROW);
  lv_obj_set_style_pad_column(b, 10, 0);
  lv_obj_remove_flag(b, LV_OBJ_FLAG_SCROLLABLE);
  // Draufsicht der Druckplatte
  lv_obj_t *map = card(b);
  lv_obj_set_size(map, OB_MAP + 4, OB_MAP + 4);
  lv_obj_set_style_pad_all(map, 0, 0);
  lv_obj_remove_flag(map, LV_OBJ_FLAG_SCROLLABLE);
  float sc = OB_MAP / OB_BED;
  // rechts: Liste
  lv_obj_t *list = col(b, 4);
  lv_obj_set_flex_grow(list, 1);
  lv_obj_set_height(list, lv_pct(100));
  lv_obj_add_flag(list, LV_OBJ_FLAG_SCROLLABLE | LV_OBJ_FLAG_CLICKABLE);
  lv_obj_set_scroll_dir(list, LV_DIR_VER);
  OB.n = st.nobj;
  for (int i = 0; i < st.nobj; i++) {
    float x0 = st.obj[i].has_box ? st.obj[i].x0 : st.obj[i].cx - 5, x1 = st.obj[i].has_box ? st.obj[i].x1 : st.obj[i].cx + 5;
    float y0 = st.obj[i].has_box ? st.obj[i].y0 : st.obj[i].cy - 5, y1 = st.obj[i].has_box ? st.obj[i].y1 : st.obj[i].cy + 5;
    int px = (int)(x0 * sc), py = (int)((OB_BED - y1) * sc), w = (int)((x1 - x0) * sc), h = (int)((y1 - y0) * sc);
    if (w < 12) px -= (12 - w) / 2, w = 12;
    if (h < 12) py -= (12 - h) / 2, h = 12;
    lv_obj_t *rc = box(map);
    lv_obj_set_pos(rc, px + 2, py + 2);
    lv_obj_set_size(rc, w, h);
    lv_obj_set_style_radius(rc, 3, 0);
    lv_obj_set_style_border_color(rc, C(C_TINTE), 0);
    lv_obj_set_style_border_width(rc, 1, 0);
    lv_obj_set_ext_click_area(rc, 6);
    lv_obj_add_flag(rc, LV_OBJ_FLAG_CLICKABLE);
    lv_obj_add_event_cb(rc, ob_pick, LV_EVENT_CLICKED, (void *)(intptr_t)i);
    OB.rect[i] = rc;
    char nm[64], num[8];
    ob_short(st.obj[i].name, nm, sizeof nm);
    snprintf(num, sizeof num, "%d", i + 1);
    lv_obj_t *nl = label(rc, num, &kz_12, C_TINTE);
    lv_obj_center(nl);
    lv_obj_t *it = card(list);
    lv_obj_set_size(it, lv_pct(100), 40);
    lv_obj_set_style_pad_hor(it, 8, 0);
    lv_obj_set_flex_flow(it, LV_FLEX_FLOW_ROW);
    lv_obj_set_flex_align(it, LV_FLEX_ALIGN_START, LV_FLEX_ALIGN_CENTER, LV_FLEX_ALIGN_CENTER);
    lv_obj_set_style_pad_column(it, 6, 0);
    lv_obj_add_flag(it, LV_OBJ_FLAG_CLICKABLE);
    lv_obj_add_event_cb(it, ob_pick, LV_EVENT_CLICKED, (void *)(intptr_t)i);
    char t[72];
    snprintf(t, sizeof t, "%d  %s", i + 1, nm);
    lv_obj_t *l = label(it, t, &kz_13b, C_TINTE);
    lv_obj_set_flex_grow(l, 1);
    lv_label_set_long_mode(l, LV_LABEL_LONG_DOT);
    OB.tag[i] = label(it, "", &kz_12, C_MATT);
    OB.item[i] = it;
  }
  ob_show(&st);
}

// ---------------------------------------------------------------- Pause vor einer bestimmten Schicht (SET_PAUSE_AT_LAYER der U1-Firmware)
static struct {
  lv_obj_t *num, *info, *del;
  int layer;
} PL;
static void pl_show(void) {
  state_lock();
  int cur = g_state.layer, tot = g_state.layer_total, set = g_state.pause_layer;
  state_unlock();
  // frühestens übernächste Schicht: die nächste kann schon im Puffer stehen
  if (PL.layer > tot) PL.layer = tot;
  if (PL.layer < cur + 2) PL.layer = cur + 2;
  char b[120];
  snprintf(b, sizeof b, "%d", PL.layer);
  lv_label_set_text(PL.num, b);
  if (set) snprintf(b, sizeof b, "Gerade läuft Schicht %d von %d. Eingeplant ist eine Pause vor Schicht %d.", cur, tot, set);
  else snprintf(b, sizeof b, "Gerade läuft Schicht %d von %d.", cur, tot);
  lv_label_set_text(PL.info, b);
  enable(PL.del, set != 0);
}
static void pl_step(lv_event_t *e) {
  PL.layer += (int)(intptr_t)lv_event_get_user_data(e);
  pl_show();
}
static void pl_set(lv_event_t *e) {
  (void)e;
  state_lock();
  bool ok = PL.layer > g_state.layer + 1 && PL.layer <= g_state.layer_total;
  state_unlock();
  if (!ok) {
    toast("Der Druck ist schon fast an dieser Schicht");
    pl_show();
    return;
  }
  mr_gcode("SET_PAUSE_AT_LAYER ENABLE=1 LAYER=%d", PL.layer);
  char t[64];
  snprintf(t, sizeof t, "Pause vor Schicht %d eingeplant", PL.layer);
  toast(t);
  ov_close(NULL);
}
static void pl_clear_cb(lv_event_t *e) {
  (void)e;
  mr_gcode("SET_PAUSE_AT_LAYER ENABLE=0 LAYER=0");
  toast("Geplante Pause gelöscht");
  ov_close(NULL);
}
static void pl_open(lv_event_t *e) {
  (void)e;
  lv_obj_t *b = ov_open(11, "Pause einplanen", true);
  state_lock();
  PL.layer = g_state.pause_layer ? g_state.pause_layer : g_state.layer + 10;
  state_unlock();
  lv_obj_t *t = label(b, "Der Druck hält vor dieser Schicht an, zum Beispiel um Magnete oder Muttern einzulegen.", &kz_13, C_MATT);
  lv_obj_set_width(t, lv_pct(100));
  lv_label_set_long_mode(t, LV_LABEL_LONG_WRAP);
  lv_obj_t *r = row(b, 8);
  lv_obj_set_style_pad_ver(r, 14, 0);
  static const struct { const char *t; int d; } st[4] = { { "-10", -10 }, { "-1", -1 }, { "+1", 1 }, { "+10", 10 } };
  for (int i = 0; i < 4; i++) {
    if (i == 2) {
      lv_obj_t *n = card(r);
      lv_obj_set_size(n, 130, 56);
      PL.num = label(n, "", &kz_30b, C_TINTE);
      lv_obj_center(PL.num);
    }
    lv_obj_t *k = button(r, st[i].t, B_NORMAL, pl_step, (void *)(intptr_t)st[i].d);
    lv_obj_set_flex_grow(k, 1);
    lv_obj_set_height(k, 56);
    lv_obj_add_event_cb(k, pl_step, LV_EVENT_LONG_PRESSED_REPEAT, (void *)(intptr_t)st[i].d);
  }
  PL.info = label(b, "", &kz_13, C_TINTE);
  lv_obj_set_width(PL.info, lv_pct(100));
  lv_label_set_long_mode(PL.info, LV_LABEL_LONG_WRAP);
  PL.del = button(OV.foot, "Pause löschen", B_NORMAL, pl_clear_cb, NULL);
  lv_obj_set_flex_grow(PL.del, 1);
  lv_obj_set_flex_grow(button(OV.foot, "Einplanen", B_GO, pl_set, NULL), 1);
  pl_show();
}

static void cal_ask(int k);
static void mesh_open(lv_event_t *e);
// ---------------------------------------------------------------- Schichten ansehen, live und als Vorschau
static uint32_t *canvas_px; // ein Bildspeicher für Schichten und Bettkarte (nie beide zugleich offen)
static lv_obj_t *canvas_new(lv_obj_t *parent) {
  if (!canvas_px) canvas_px = malloc(GV_PX * GV_PX * 4);
  if (!canvas_px) return NULL;
  for (int i = 0; i < GV_PX * GV_PX; i++) canvas_px[i] = 0xFFF5F6F4;
  lv_obj_t *c = lv_canvas_create(parent);
  lv_canvas_set_buffer(c, canvas_px, GV_PX, GV_PX, LV_COLOR_FORMAT_XRGB8888);
  return c;
}
static void prep_pause_done(int layer, float z); // ly_pickmode: Schicht für die Pause beim Vorbereiten aussuchen
static int prep_pause_layer(void);
static struct {
  char path[160];
  lv_obj_t *cv, *dot, *slider, *num, *of, *z, *msg, *live, *pause;
  lv_timer_t *timer;
  uint32_t seq;
  bool init, drag, printing; // printing: das ist die Datei, die gerade läuft
  int sel, n;                // gewählte Schicht (Index)
} LY;
static bool ly_is_printing(void) {
  state_lock();
  bool p = (g_state.job == JOB_PRINTING || g_state.job == JOB_PAUSED) && !strcmp(g_state.filename, LY.path);
  state_unlock();
  return p;
}
static void ly_live_style(bool on) {
  if (on) lv_obj_add_style(LY.live, &st_btn_go, 0);
  else lv_obj_remove_style(LY.live, &st_btn_go, 0);
  btn_text(LY.live, on ? "Live" : "Live zeigen");
}
static void ly_pick(int idx) {
  if (!LY.init) return;
  LY.sel = idx < 0 ? 0 : idx >= LY.n ? LY.n - 1 : idx;
  gv_show(LY.sel);
  lv_slider_set_value(LY.slider, LY.sel, LV_ANIM_OFF);
}
static void ly_slide_cb(lv_event_t *e) {
  lv_event_code_t c = lv_event_get_code(e);
  LY.drag = c == LV_EVENT_VALUE_CHANGED;
  if (c == LV_EVENT_VALUE_CHANGED) ly_pick((int)lv_slider_get_value(LY.slider));
}
static void ly_step_cb(lv_event_t *e) { ly_pick(LY.sel + (int)(intptr_t)lv_event_get_user_data(e)); }
static void ly_live_cb(lv_event_t *e) {
  (void)e;
  gv_live(true);
}
static void ly_zoom_cb(lv_event_t *e) {
  lv_point_t p;
  lv_area_t a;
  lv_indev_get_point(lv_indev_active(), &p);
  lv_obj_get_coords(lv_event_get_target_obj(e), &a);
  if (LY.init) gv_zoom((float)(p.x - a.x1), (float)(p.y - a.y1));
}
static void ly_pause_cb(lv_event_t *e) {
  (void)e;
  int no = gv_number(LY.sel);
  if (ly_pickmode) {
    gv_info_t g;
    gv_info(&g);
    if (LY.init && no >= 2) prep_pause_done(no, g.idx == LY.sel ? g.z : 0);
    return;
  }
  state_lock();
  int cur = g_state.layer, set = g_state.pause_layer;
  state_unlock();
  char t[64];
  if (set && set == no) {
    mr_gcode("SET_PAUSE_AT_LAYER ENABLE=0 LAYER=0");
    toast("Geplante Pause gelöscht");
  } else if (no > cur + 1) {
    mr_gcode("SET_PAUSE_AT_LAYER ENABLE=1 LAYER=%d", no);
    snprintf(t, sizeof t, "Pause vor Schicht %d eingeplant", no);
    toast(t);
  }
}
static void ly_tick_cb(lv_timer_t *tm) {
  if (!OV.root || OV.kind != 12) {
    gv_close();
    lv_timer_delete(tm);
    LY.timer = NULL;
    return;
  }
  gv_info_t g;
  gv_info(&g);
  char b[96];
  if (g.state <= 0) {
    if (g.state < 0) snprintf(b, sizeof b, "%s", g.err);
    else snprintf(b, sizeof b, "Datei wird gelesen … %d %%", g.pct);
    lv_label_set_text(LY.msg, b);
    show(LY.msg, true);
    return;
  }
  LY.printing = ly_is_printing();
  if (!LY.init) {
    LY.init = true;
    LY.n = g.nlayers;
    lv_slider_set_range(LY.slider, 0, LY.n > 1 ? LY.n - 1 : 1);
    enable(LY.slider, LY.n > 1);
    show(LY.msg, false);
    if (LY.printing) gv_live(true);
    else if (ly_pickmode) ly_pick(prep_pause_layer() ? gv_find(prep_pause_layer()) : LY.n / 2);
    else ly_pick(0);
    return;
  }
  if (gv_copy(canvas_px, &LY.seq)) lv_obj_invalidate(LY.cv);
  if (g.live) {
    LY.sel = g.idx;
    if (!LY.drag) lv_slider_set_value(LY.slider, g.idx, LV_ANIM_OFF);
  }
  int no = gv_number(LY.sel);
  snprintf(b, sizeof b, "%d", no);
  lv_label_set_text(LY.num, b);
  snprintf(b, sizeof b, "von %d", gv_number(LY.n - 1));
  lv_label_set_text(LY.of, b);
  if (g.idx == LY.sel) {
    snprintf(b, sizeof b, "Höhe %.2f mm", g.z);
    for (char *c = b; *c; c++) if (*c == '.') *c = ',';
    lv_label_set_text(LY.z, b);
  }
  show(LY.live, LY.printing);
  ly_live_style(g.live);
  bool dot = g.live && g.live_ok && g.dot_x >= 0 && g.dot_y >= 0 && g.dot_x < GV_PX && g.dot_y < GV_PX;
  show(LY.dot, dot);
  if (dot) lv_obj_set_pos(LY.dot, (int)g.dot_x - 5, (int)g.dot_y - 5);
  state_lock();
  int cur = g_state.layer, set = g_state.pause_layer, tot = g_state.layer_total;
  state_unlock();
  if (ly_pickmode) {
    show(LY.pause, true);
    enable(LY.pause, no >= 2); // vor der ersten Schicht braucht es keine Pause
    return;
  }
  show(LY.pause, LY.printing && tot > 0);
  if (LY.printing && tot > 0) {
    bool del = set && set == no;
    enable(LY.pause, del || no > cur + 1);
    btn_text(LY.pause, del ? "Pause löschen" : "Hier pausieren");
  }
}
static void ly_nopause_cb(lv_event_t *e) {
  (void)e;
  prep_pause_done(0, 0);
}
static void layers_open(const char *path) {
  char p[160];
  snprintf(p, sizeof p, "%s", path); // path kann aus dem Fenster stammen, das gleich verschwindet
  lv_obj_t *b = ov_open(12, "Schichten", false);
  if (LY.timer) lv_timer_delete(LY.timer);
  memset(&LY, 0, sizeof LY);
  snprintf(LY.path, sizeof LY.path, "%s", p);
  lv_obj_remove_flag(b, LV_OBJ_FLAG_SCROLLABLE);
  lv_obj_set_flex_flow(b, LV_FLEX_FLOW_ROW);
  lv_obj_set_style_pad_column(b, 20, 0);
  lv_obj_t *m = card(b);
  lv_obj_set_size(m, GV_PX + 2, GV_PX + 2);
  LY.cv = canvas_new(m);
  if (!LY.cv) return;
  lv_obj_add_flag(LY.cv, LV_OBJ_FLAG_CLICKABLE);
  lv_obj_add_event_cb(LY.cv, ly_zoom_cb, LV_EVENT_CLICKED, NULL);
  LY.dot = box(m);
  lv_obj_set_size(LY.dot, 11, 11);
  lv_obj_set_style_radius(LY.dot, LV_RADIUS_CIRCLE, 0);
  lv_obj_set_style_bg_color(LY.dot, C(C_AKZENT), 0);
  lv_obj_set_style_bg_opa(LY.dot, LV_OPA_COVER, 0);
  lv_obj_set_style_border_color(LY.dot, C(0xFFFFFF), 0);
  lv_obj_set_style_border_width(LY.dot, 2, 0);
  show(LY.dot, false);
  LY.msg = label(m, "Datei wird gelesen …", &kz_13, C_MATT);
  lv_obj_set_width(LY.msg, 210);
  lv_label_set_long_mode(LY.msg, LV_LABEL_LONG_WRAP);
  lv_obj_set_style_text_align(LY.msg, LV_TEXT_ALIGN_CENTER, 0);
  lv_obj_center(LY.msg);
  // Schieberegler: oben ist oben im Teil
  LY.slider = lv_slider_create(b);
  lv_obj_set_size(LY.slider, 12, 228);
  lv_obj_set_style_margin_ver(LY.slider, 11, 0);
  lv_obj_set_style_bg_color(LY.slider, C(C_SPUR), 0);
  lv_obj_set_style_bg_opa(LY.slider, LV_OPA_COVER, 0);
  lv_obj_set_style_border_color(LY.slider, C(C_LINIE), 0);
  lv_obj_set_style_border_width(LY.slider, 1, 0);
  lv_obj_set_style_bg_color(LY.slider, C(C_AKZENT), LV_PART_INDICATOR);
  lv_obj_set_style_bg_color(LY.slider, C(C_AKZENT), LV_PART_KNOB);
  lv_obj_set_style_pad_all(LY.slider, 7, LV_PART_KNOB);
  lv_obj_set_ext_click_area(LY.slider, 16);
  lv_obj_add_event_cb(LY.slider, ly_slide_cb, LV_EVENT_VALUE_CHANGED, NULL);
  lv_obj_add_event_cb(LY.slider, ly_slide_cb, LV_EVENT_RELEASED, NULL);
  enable(LY.slider, false);
  lv_obj_t *c = col(b, 6);
  lv_obj_set_flex_grow(c, 1);
  lv_obj_set_height(c, lv_pct(100));
  lv_obj_t *nr = row(c, 6);
  lv_obj_set_flex_align(nr, LV_FLEX_ALIGN_START, LV_FLEX_ALIGN_END, LV_FLEX_ALIGN_END);
  LY.num = label(nr, "–", &kz_30b, C_TINTE);
  LY.of = label(nr, "", &kz_13, C_MATT);
  lv_obj_set_style_pad_bottom(LY.of, 5, 0);
  LY.z = label(c, "", &kz_13, C_MATT);
  lv_obj_t *sr = row(c, 6);
  static const char *const ic[2] = { ICON_MINUS, ICON_PLUS };
  for (int i = 0; i < 2; i++) {
    lv_obj_t *k = button(sr, ic[i], B_NORMAL, ly_step_cb, (void *)(intptr_t)(i ? 1 : -1));
    lv_obj_add_event_cb(k, ly_step_cb, LV_EVENT_LONG_PRESSED_REPEAT, (void *)(intptr_t)(i ? 1 : -1));
    lv_obj_set_style_text_font(lv_obj_get_child(k, 0), &kz_icons_14, 0);
    lv_obj_set_flex_grow(k, 1);
  }
  LY.live = button(c, "Live zeigen", B_NORMAL, ly_live_cb, NULL);
  lv_obj_set_width(LY.live, lv_pct(100));
  show(LY.live, false);
  LY.pause = button(c, "Hier pausieren", B_NORMAL, ly_pause_cb, NULL);
  lv_obj_set_width(LY.pause, lv_pct(100));
  show(LY.pause, false);
  if (ly_pickmode) {
    lv_label_set_text(OV.title, "Vor welcher Schicht anhalten?");
    btn_text(LY.pause, "Hier pausieren");
    lv_obj_add_style(LY.pause, &st_btn_go, 0);
    lv_obj_set_width(button(c, "Ohne Pause", B_NORMAL, ly_nopause_cb, NULL), lv_pct(100));
  }
  lv_obj_t *h = label(c, "Bild antippen: Lupe an und aus", &kz_13, C_MATT);
  lv_obj_set_width(h, lv_pct(100));
  lv_label_set_long_mode(h, LV_LABEL_LONG_WRAP);
  gv_open(LY.path);
  LY.timer = lv_timer_create(ly_tick_cb, 100, NULL);
}
static void layers_print_cb(lv_event_t *e) { // Schichten des laufenden Drucks
  (void)e;
  ly_pickmode = false;
  char p[160];
  state_lock();
  snprintf(p, sizeof p, "%s", g_state.filename);
  state_unlock();
  if (p[0]) layers_open(p);
}

static void tune_open(lv_event_t *e) {
  (void)e;
  lv_obj_t *b = ov_open(1, "Druck anpassen", false);
  memset(&TU, 0, sizeof TU);
  state_lock();
  int cur_l = g_state.layer, tot_l = g_state.layer_total, set_l = g_state.pause_layer;
  int nobj = g_state.nobj, nleft = 0;
  for (int k = 0; k < g_state.nobj; k++) nleft += !g_state.obj[k].excluded;
  state_unlock();
  if (nobj > 1) {
    char t[64];
    snprintf(t, sizeof t, "Teil überspringen  ·  %d von %d Teilen aktiv", nleft, nobj);
    lv_obj_t *ob = button(b, t, B_NORMAL, objects_open, NULL);
    lv_obj_set_size(ob, lv_pct(100), 40);
  }
  if (tot_l > cur_l + 1) {
    char t[64];
    if (set_l) snprintf(t, sizeof t, "Pause vor Schicht %d ändern", set_l);
    else snprintf(t, sizeof t, "Pause einplanen");
    lv_obj_t *rw = row(b, 6);
    lv_obj_set_flex_grow(button(rw, "Schichten ansehen", B_NORMAL, layers_print_cb, NULL), 1);
    lv_obj_set_flex_grow(button(rw, t, B_NORMAL, pl_open, NULL), 1);
  }
  lv_obj_t *lb = button(b, leise_hand() ? "Leise: an" : "Leise: aus", B_NORMAL, leise_hand_cb, NULL);
  lv_obj_set_size(lb, lv_pct(100), 40);
  for (int i = 0; i < TU_N; i++) {
    lv_obj_t *c = card(b);
    lv_obj_set_size(c, lv_pct(100), 44);
    lv_obj_set_style_pad_hor(c, 10, 0);
    lv_obj_set_flex_flow(c, LV_FLEX_FLOW_ROW);
    lv_obj_set_flex_align(c, LV_FLEX_ALIGN_START, LV_FLEX_ALIGN_CENTER, LV_FLEX_ALIGN_CENTER);
    lv_obj_set_style_pad_column(c, 6, 0);
    lv_obj_t *n = label(c, tu_names[i], &kz_13b, C_TINTE);
    lv_obj_set_flex_grow(n, 1);
    TU.val[i] = label(c, "", &kz_18b, C_TINTE);
    lv_obj_set_width(TU.val[i], 96);
    lv_obj_set_style_text_align(TU.val[i], LV_TEXT_ALIGN_RIGHT, 0);
    for (int k = 0; k < 4; k++) {
      if (tu_steps[i][k] == 0) continue;
      char t[16];
      if (i == TU_Z) snprintf(t, sizeof t, "%+.2f", tu_steps[i][k]);
      else snprintf(t, sizeof t, "%s", tu_steps[i][k] < 0 ? ICON_MINUS : ICON_PLUS);
      lv_obj_t *bt = button(c, t, B_NORMAL, tu_cb, (void *)(intptr_t)(i * 10 + k));
      lv_obj_set_size(bt, i == TU_Z ? 44 : 56, 34);
      if (i != TU_Z) lv_obj_set_style_text_font(lv_obj_get_child(bt, 0), &kz_icons_14, 0);
    }
  }
  lv_obj_t *h = label(b, "Änderungen gelten sofort und nur für diesen Druck. Z-Offset in kleinen Schritten, solange die erste Schicht läuft.", &kz_13, C_MATT);
  lv_obj_set_width(h, lv_pct(100));
  lv_label_set_long_mode(h, LV_LABEL_LONG_WRAP);
  state_t st;
  state_lock();
  memcpy(&st, &g_state, sizeof st);
  state_unlock();
  tu_show(&st);
}
static void preheat(int nozzle, int bed) {
  state_lock();
  int t = g_state.active_tool < 0 ? 0 : g_state.active_tool;
  state_unlock();
  static const char *names[PDS_TOOLS] = { "extruder", "extruder1", "extruder2", "extruder3" };
  mr_gcode("SET_HEATER_TEMPERATURE HEATER=%s TARGET=%d\nSET_HEATER_TEMPERATURE HEATER=heater_bed TARGET=%d", names[t], nozzle, bed);
}
static void pla_cb(lv_event_t *e) { (void)e; preheat(g_cfg.preheat_pla[0], g_cfg.preheat_pla[1]); toast("Heizt für PLA …"); }
static void petg_cb(lv_event_t *e) { (void)e; preheat(g_cfg.preheat_petg[0], g_cfg.preheat_petg[1]); toast("Heizt für PETG …"); }
static void cool_cb(lv_event_t *e) { (void)e; mr_gcode("TURN_OFF_HEATERS"); toast("Heizungen aus"); }
static void fw_restart_cb(lv_event_t *e) { (void)e; mr_post("/printer/firmware_restart"); toast("Firmware startet neu …"); }

// Vorheizen: eine Auswahl statt drei Knöpfen auf der Startseite
static void vor_pla(lv_event_t *e) { ov_close(NULL); pla_cb(e); }
static void vor_petg(lv_event_t *e) { ov_close(NULL); petg_cb(e); }
static void vor_aus(lv_event_t *e) { ov_close(NULL); cool_cb(e); }
static void vorheizen_cb(lv_event_t *e) {
  (void)e;
  lv_obj_t *b = ov_open(16, "Vorheizen", false);
  char t[64];
  snprintf(t, sizeof t, "PLA: Düse %d°, Bett %d°", g_cfg.preheat_pla[0], g_cfg.preheat_pla[1]);
  lv_obj_set_size(button(b, t, B_NORMAL, vor_pla, NULL), lv_pct(100), 50);
  snprintf(t, sizeof t, "PETG: Düse %d°, Bett %d°", g_cfg.preheat_petg[0], g_cfg.preheat_petg[1]);
  lv_obj_set_size(button(b, t, B_NORMAL, vor_petg, NULL), lv_pct(100), 50);
  lv_obj_set_size(button(b, "Abkühlen", B_NORMAL, vor_aus, NULL), lv_pct(100), 50);
  state_lock();
  int k = g_state.active_tool < 0 ? 0 : g_state.active_tool;
  state_unlock();
  snprintf(t, sizeof t, "Geheizt wird Kopf %d, er ist gerade aktiv.", k + 1);
  label(b, t, &kz_13, C_MATT);
}
static void start_kopf_cb(lv_event_t *e);
static void start_go_cb(lv_event_t *e);
static void start_danach_cb(lv_event_t *e);
static void start_heute_cb(lv_event_t *e);
static void start_strahl_cb(lv_event_t *e);
static void start_hilfe_cb(lv_event_t *e);
static void start_haupt_cb(lv_event_t *e);
static void start_mitte_cb(lv_event_t *e);
static void start_naechst_cb(lv_event_t *e);
enum { A_DRUCK, A_HEIZT, A_PAUSE, A_STOERUNG, A_FERTIG };

static lv_obj_t *fest_label(lv_obj_t *p, int x, int y, int w, const lv_font_t *f, uint32_t c, lv_text_align_t al) {
  lv_obj_t *l = label(p, "", f, c);
  lv_obj_set_pos(l, x, y);
  lv_obj_set_width(l, w);
  lv_obj_set_height(l, lv_font_get_line_height(f));
  lv_label_set_long_mode(l, LV_LABEL_LONG_DOT);
  lv_obj_set_style_text_align(l, al, 0);
  return l;
}
static lv_obj_t *tippbar(lv_obj_t *o, lv_event_cb_t cb, void *ud) {
  lv_obj_add_flag(o, LV_OBJ_FLAG_CLICKABLE);
  lv_obj_add_event_cb(o, cb, LV_EVENT_CLICKED, ud);
  return o;
}
// Vier Köpfe mit Spule und das Bett. set 0 = im Druck (flach), 1 = bereit (hoch, mit Sorte)
static void koepfe(lv_obj_t *parent, int set, int y, int h) {
  int bw = set ? 36 : 31, bx = 4, tx = set ? 44 : 36;
  for (int i = 0; i < 5; i++) {
    lv_obj_t *c = card(parent);
    lv_obj_set_pos(c, i * 81, y);
    lv_obj_set_size(c, 76, h);
    lv_obj_set_style_pad_all(c, 0, 0);
    lv_obj_add_style(c, &st_btn_pr, LV_STATE_PRESSED);
    tippbar(c, start_kopf_cb, (void *)(intptr_t)i);
    lv_obj_t *o = bild_neu(c, bw, (int)(bw * 1.14f) + 1, &S.t_b[set][i]);
    lv_obj_set_pos(o, bx, set ? 4 : 7);
    S.t_farbe[set][i] = 1;
    S.t_voll[set][i] = -9;
    if (set) {
      S.t_lbl[set][i] = fest_label(c, 7, 48, 67, &kz_12, C_TINTE, LV_TEXT_ALIGN_LEFT);
      S.t_val[set][i] = fest_label(c, tx - 8, 18, 38, &kz_15b, C_TINTE, LV_TEXT_ALIGN_RIGHT);
      S.t_sub[set][i] = fest_label(c, 7, 62, 67, &kz_12, C_MATT, LV_TEXT_ALIGN_LEFT);
      if (i < 4) lv_label_set_text_fmt(fest_label(c, 52, 3, 18, &kz_12, C_MATT, LV_TEXT_ALIGN_RIGHT), "%d", i + 1);
    } else {
      S.t_lbl[set][i] = fest_label(c, tx, 2, 40, &kz_12, C_MATT, LV_TEXT_ALIGN_LEFT);
      S.t_val[set][i] = fest_label(c, tx, 15, 40, &kz_15b, C_TINTE, LV_TEXT_ALIGN_LEFT);
      S.t_sub[set][i] = fest_label(c, tx, 32, 40, &kz_12, C_MATT, LV_TEXT_ALIGN_LEFT);
    }
    S.t_card[set][i] = c;
  }
}

static int spool_rest(const state_t *st, int t);
static lv_obj_t *knopfreihe(lv_obj_t *p) {
  lv_obj_t *r = row(p, 5);
  lv_obj_set_pos(r, 0, 226);
  return r;
}
static void page_start(lv_obj_t *p) {
  // Druck läuft
  S.busy = box(p);
  lv_obj_set_size(S.busy, 400, 272);
  lv_obj_t *sw = card(S.busy); // Bild des Teils, antippen zeigt die Schichten
  lv_obj_set_size(sw, SZ_W, SZ_H);
  lv_obj_set_style_pad_all(sw, 0, 0);
  lv_obj_set_style_clip_corner(sw, true, 0);
  lv_obj_add_style(sw, &st_btn_pr, LV_STATE_PRESSED);
  tippbar(sw, layers_print_cb, NULL);
  S.bild = bild_neu(sw, SZ_W, SZ_H, &S.b);
  S.b_datei[0] = 0;
  S.b_quelle = sw;
  S.raum = false;
  S.sz_seq = 0;
  S.kopf = bild_neu(sw, 30, 46, &S.b_kopf);
  S.kopf_nr = -1;
  show(S.kopf, false);
  S.ring = box(sw); // Störung: wo der Druck stehen geblieben ist
  lv_obj_set_size(S.ring, 26, 26);
  lv_obj_set_style_radius(S.ring, 13, 0);
  lv_obj_set_style_border_width(S.ring, 3, 0);
  lv_obj_set_style_border_color(S.ring, C(C_FEHL), 0);
  lv_obj_set_style_bg_color(S.ring, C(C_FEHL), 0);
  lv_obj_set_style_bg_opa(S.ring, LV_OPA_20, 0);
  show(S.ring, false);
  S.dx = -1;
  S.name = fest_label(S.busy, 210, 0, 190, &kz_15b, C_TINTE, LV_TEXT_ALIGN_LEFT);
  S.sub = fest_label(S.busy, 210, 19, 190, &kz_13, C_MATT, LV_TEXT_ALIGN_LEFT);
  S.pct = label(S.busy, "0 %", &kz_48b, C_TINTE);
  lv_obj_set_pos(S.pct, 208, 41);
  S.grund = fest_label(S.busy, 210, 24, 190, &kz_13, C_TINTE, LV_TEXT_ALIGN_LEFT); // warum der Druck wartet
  lv_obj_set_height(S.grund, 64);
  S.zahl = label(S.busy, "", &kz_30b, C_TINTE); // Temperatur beim Aufheizen, Druckzeit am Ende
  lv_obj_set_pos(S.zahl, 209, 38);
  S.zahl_txt = fest_label(S.busy, 280, 50, 120, &kz_13, C_MATT, LV_TEXT_ALIGN_LEFT);
  S.hbar = bar(S.busy, 8);
  lv_obj_set_style_bg_color(S.hbar, C(C_HEISS), LV_PART_INDICATOR);
  lv_obj_set_pos(S.hbar, 210, 78);
  lv_obj_set_width(S.hbar, 190);
  S.eta = fest_label(S.busy, 210, 96, 190, &kz_15b, C_TINTE, LV_TEXT_ALIGN_LEFT);
  S.fin = fest_label(S.busy, 210, 116, 92, &kz_13, C_MATT, LV_TEXT_ALIGN_LEFT);
  S.gramm = fest_label(S.busy, 296, 116, 104, &kz_13, C_MATT, LV_TEXT_ALIGN_RIGHT);
  S.strahl = bild_neu(S.busy, SZ_STREIFEN, 20, &S.b_strahl); // Zeitstrahl, antippen plant eine Pause
  lv_obj_set_pos(S.strahl, 0, 134);
  S.strahl_neu = 0;
  lv_obj_t *tz = tippbar(box(S.busy), start_strahl_cb, NULL);
  lv_obj_set_pos(tz, 0, 133);
  lv_obj_set_size(tz, 400, 36);
  S.layer = fest_label(S.busy, 0, 154, 130, &kz_12, C_MATT, LV_TEXT_ALIGN_LEFT);
  S.naechst = fest_label(S.busy, 134, 154, 266, &kz_12, C_TINTE, LV_TEXT_ALIGN_RIGHT);
  koepfe(S.busy, 0, 171, 50);
  lv_obj_t *br = knopfreihe(S.busy);
  S.btn_pause = button(br, "Pause", B_GO, start_haupt_cb, NULL);
  S.btn_mitte = button(br, "Anpassen", B_NORMAL, start_mitte_cb, NULL);
  S.btn_hilfe = button(br, "Hilfe", B_NORMAL, start_hilfe_cb, NULL);
  S.btn_naechst = button(br, "Nächsten starten", B_NORMAL, start_naechst_cb, NULL);
  S.light_busy = button(br, "Licht", B_NORMAL, light_cb, NULL);
  S.cam_busy = button(br, "Kamera", B_NORMAL, cam_open, NULL);
  S.btn_stopp = button(br, "Stopp", B_RED, stop_cb, NULL);
  lv_obj_t *kn[7] = { S.btn_pause, S.btn_mitte, S.btn_hilfe, S.btn_naechst, S.light_busy, S.cam_busy, S.btn_stopp };
  for (int i = 0; i < 7; i++) lv_obj_set_flex_grow(kn[i], 1);
  S.ansicht = -1;

  // Bereit
  S.idle = box(p);
  lv_obj_set_size(S.idle, 400, 272);
  lv_obj_t *ic = card(S.idle);
  lv_obj_set_size(ic, 400, 114);
  lv_obj_set_style_pad_all(ic, 0, 0);
  lv_obj_set_style_clip_corner(ic, true, 0);
  S.bett = bild_neu(ic, 150, 114, &S.b_bett);
  S.bett_farbe = 1;
  S.idle_vor = fest_label(ic, 162, 7, 230, &kz_12, C_MATT, LV_TEXT_ALIGN_LEFT);
  S.idle_title = fest_label(ic, 162, 22, 230, &kz_18b, C_TINTE, LV_TEXT_ALIGN_LEFT);
  S.idle_sub = fest_label(ic, 162, 45, 230, &kz_13, C_MATT, LV_TEXT_ALIGN_LEFT);
  lv_label_set_long_mode(S.idle_sub, LV_LABEL_LONG_WRAP);
  S.idle_go = button(ic, "Starten", B_GO, start_go_cb, NULL);
  lv_obj_set_pos(S.idle_go, 162, 64);
  lv_obj_set_size(S.idle_go, 130, 44);
  S.idle_ab = button(ic, "Absagen", B_RED, start_go_cb, NULL);
  lv_obj_set_pos(S.idle_ab, 162, 64);
  lv_obj_set_size(S.idle_ab, 130, 44);
  S.idle_dot = box(ic);
  lv_obj_set_pos(S.idle_dot, 302, 71);
  lv_obj_set_size(S.idle_dot, 12, 12);
  lv_obj_set_style_radius(S.idle_dot, 6, 0);
  lv_obj_set_style_bg_opa(S.idle_dot, LV_OPA_COVER, 0);
  lv_obj_set_style_border_width(S.idle_dot, 1, 0);
  lv_obj_set_style_border_color(S.idle_dot, C(C_LINIE), 0);
  S.idle_mat = fest_label(ic, 320, 69, 74, &kz_13, C_TINTE, LV_TEXT_ALIGN_LEFT);
  lv_obj_set_height(S.idle_mat, 34);
  S.heute = tippbar(fest_label(S.idle, 0, 119, 160, &kz_13, C_MATT, LV_TEXT_ALIGN_LEFT), start_heute_cb, NULL);
  S.danach = tippbar(fest_label(S.idle, 164, 119, 236, &kz_13, C_MATT, LV_TEXT_ALIGN_RIGHT), start_danach_cb, NULL);
  lv_obj_set_ext_click_area(S.heute, 5);
  lv_obj_set_ext_click_area(S.danach, 5);
  koepfe(S.idle, 1, 140, 80);
  br = knopfreihe(S.idle);
  lv_obj_set_flex_grow(button(br, "Vorheizen", B_NORMAL, vorheizen_cb, NULL), 1);
  S.light_idle = button(br, "Licht", B_NORMAL, light_cb, NULL);
  lv_obj_set_flex_grow(S.light_idle, 1);
  S.cam_idle = button(br, "Kamera", B_NORMAL, cam_open, NULL);
  lv_obj_set_flex_grow(S.cam_idle, 1);
  lv_obj_t *sp;

  // Problem (Klipper nicht bereit / keine Verbindung)
  S.problem = col(p, 10);
  lv_obj_set_size(S.problem, lv_pct(100), lv_pct(100));
  lv_obj_t *pc = card(S.problem);
  lv_obj_set_size(pc, lv_pct(100), LV_SIZE_CONTENT);
  lv_obj_set_style_pad_all(pc, 14, 0);
  lv_obj_set_flex_flow(pc, LV_FLEX_FLOW_COLUMN);
  lv_obj_set_style_pad_row(pc, 6, 0);
  S.prob_title = label(pc, "", &kz_18b, C_TINTE);
  S.prob_text = label(pc, "", &kz_13, C_MATT);
  lv_obj_set_width(S.prob_text, lv_pct(100));
  lv_label_set_long_mode(S.prob_text, LV_LABEL_LONG_WRAP);
  sp = box(S.problem);
  lv_obj_set_flex_grow(sp, 1);
  br = row(S.problem, 8);
  lv_obj_set_flex_grow(button(br, "Firmware neu starten", B_GO, fw_restart_cb, NULL), 1);
}

static void fmt_dur(char *out, size_t n, float s) {
  int m = (int)(s / 60.f + 0.5f);
  if (m < 60) snprintf(out, n, "%d min", m);
  else snprintf(out, n, "%d:%02d h", m / 60, m % 60);
}

static void file_title(const char *file, char *out, size_t n) {
  const char *b = strrchr(file, '/');
  b = b ? b + 1 : file;
  snprintf(out, n, "%s", b);
  char *dot = strrchr(out, '.');
  if (dot && (!strcmp(dot, ".gcode") || !strcmp(dot, ".gco") || !strcmp(dot, ".g"))) *dot = 0;
  for (char *p = out; *p; p++) if (*p == '_') *p = ' ';
}

static jobinfo_t *LI; // Bedarf je Filament der laufenden Datei

// Fehlt am Kopf t Filament bis zum Ende? Gramm oder 0
static int fehlt_filament(const state_t *st, const sz_info_t *z, int t) {
  int rest = spool_rest(st, t);
  if (rest < 0 || !LI || !LI->ok || strcmp(LI->path, st->filename) || !z->ok) return 0;
  float brauch = 0;
  int jetzt = z->n > 0 ? (z->idx + 1) * SZ_STREIFEN / z->n : 0;
  for (int f = 0; f < LI->n && f < st->nmap; f++) {
    if (st->map[f] != t || LI->f[f].grams <= 0) continue;
    int alle = 0, offen = 0;
    for (int x = 0; x < SZ_STREIFEN; x++)
      if (z->filament[x] == f) alle++, offen += x >= jetzt;
    brauch += LI->f[f].grams * (alle ? offen / (float)alle : 1 - st->progress);
  }
  return brauch > rest ? (int)ceilf(brauch - rest) : 0;
}

static void koepfe_zeigen(int set, const state_t *st, int knapp, bool stoerung) {
  for (int i = 0; i < 5; i++) {
    const heater_t *h = i < 4 ? &st->ext[i] : &st->bed;
    const slot_t *sl = i < 4 ? &st->slot[i] : NULL;
    show(S.t_card[set][i], h->present || i == 0);
    bool heizt = h->target > 0 && fabsf(h->temp - h->target) > 3, aktiv = !set && i < 4 && i == st->active_tool;
    lv_label_set_text_fmt(S.t_val[set][i], "%.0f°", h->temp);
    lv_obj_set_style_text_color(S.t_val[set][i], C(heizt ? C_WARN : aktiv ? C_AKZENT : C_TINTE), 0);
    int rest = i < 4 && sl->loaded ? spool_rest(st, i) : -1;
    char u[24] = "";
    if (heizt) snprintf(u, sizeof u, set ? "auf %.0f°" : "bis %.0f", h->target);
    else if (i == 4) snprintf(u, sizeof u, "%s", h->target > 0 ? "" : h->temp > 35 ? "warm" : "kalt");
    else if (!sl->loaded) snprintf(u, sizeof u, "leer");
    else if (rest >= 0) snprintf(u, sizeof u, "%d g", rest);
    if (stoerung && aktiv && st->runout[i]) snprintf(u, sizeof u, "fehlt");
    lv_label_set_text(S.t_sub[set][i], u);
    bool rot = knapp >> i & 1 || (stoerung && aktiv);
    lv_obj_set_style_text_color(S.t_sub[set][i], C(rot ? C_FEHL : C_MATT), 0);
    if (i == 4) lv_label_set_text(S.t_lbl[set][i], "Bett");
    else if (set) lv_label_set_text(S.t_lbl[set][i], sl->loaded ? sl->material : "keine Spule");
    else lv_label_set_text_fmt(S.t_lbl[set][i], "Kopf %d", i + 1);
    lv_obj_set_style_outline_width(S.t_card[set][i], rot || aktiv ? 2 : 0, 0); // Umriss statt Rahmen, sonst rückt der Inhalt
    lv_obj_set_style_outline_pad(S.t_card[set][i], -2, 0);
    lv_obj_set_style_outline_color(S.t_card[set][i], C(rot ? C_FEHL : C_AKZENT), 0);
    // Bild nur neu zeichnen, wenn sich etwas ändert
    int w = set ? 36 : 31, voll = i == 4 ? 0 : !sl->loaded ? -1 : rest < 0 ? 70 : rest > 1000 ? 100 : rest / 10;
    uint32_t f = i == 4 ? (h->temp > 35 ? farbe_mix(0x6D716E, 0xD9812E, LV_MIN(100, (int)((h->temp - 35) * 4))) : 0x6D716E) : sl->has_color ? sl->color : C_SPUR;
    if (S.t_farbe[set][i] == f && S.t_voll[set][i] == voll) continue;
    S.t_farbe[set][i] = f;
    S.t_voll[set][i] = voll;
    bild_t *b = S.t_b[set][i];
    bild_leeren(b);
    if (i < 4) bild_spule(b, 0, 0, w, f, voll < 0 ? 0 : voll / 100.f, voll < 0);
    else {
      float k = w * 0.56f;
      bild_quader(b, w / 2.f, w * 0.28f, k, k, w * 0.09f, 0x4A4F4C);
      pkt_t q[4] = { { w / 2.f, w * 0.40f }, { w * 0.78f, w * 0.56f }, { w / 2.f, w * 0.72f }, { w * 0.22f, w * 0.56f } };
      bild_flaeche(b, q, 4, f);
    }
    lv_obj_invalidate(S.t_card[set][i]);
  }
}
// Räumliches Bild; solange es fehlt das Vorschaubild, ohne das die Spule, von der gerade gedruckt wird
static void druck_bild(const state_t *st, const sz_info_t *z, const slot_t *sl, int rest_g) {
  if (z->ok && z->dunkel) return; // gehört der Ruhe-Anzeige, das helle kommt gleich
  if (z->ok) {
    if (!S.raum || S.sz_seq != z->seq) {
      sz_bild(bild_punkte(S.b));
      S.sz_seq = z->seq;
      S.raum = true;
      S.b_quelle = &S;
      lv_obj_invalidate(S.bild);
    }
    return;
  }
  uint32_t farbe = sl->has_color ? sl->color : C_SPUR;
  int voll = rest_g < 0 ? 70 : rest_g > 1000 ? 100 : rest_g / 10;
  if (!S.raum && S.b_quelle == (const void *)SF && S.b_farbe == farbe && S.b_voll == voll && !strcmp(S.b_datei, st->filename)) return;
  S.raum = false;
  S.b_quelle = SF;
  S.b_farbe = farbe;
  S.b_voll = voll;
  snprintf(S.b_datei, sizeof S.b_datei, "%s", st->filename);
  bild_leeren(S.b);
  const thumb_t *t = NULL;
  for (int i = 0; SF && i < SF->n; i++)
    if (SF->items[i].thumb.ok && !strcmp(SF->items[i].path, st->filename)) t = &SF->items[i].thumb;
  if (t) bild_foto(S.b, &t->dsc, (SZ_W - 116) / 2, 8, 116, 116);
  else bild_spule(S.b, 50, 10, 98, farbe, voll / 100.f, false);
  lv_obj_invalidate(S.bild);
}
static void druckkopf(const state_t *st, const sz_info_t *z, const slot_t *sl, int t) {
  bool da = z->ok && S.ansicht != A_FERTIG, druckt = S.ansicht == A_DRUCK;
  bool ring = z->ok && S.ansicht == A_STOERUNG && S.dx >= 0;
  show(S.ring, ring);
  if (ring) lv_obj_set_pos(S.ring, (int)S.dx - 13, (int)S.dy - 13);
  show(S.kopf, da);
  if (!da) return;
  uint32_t farbe = sl->has_color ? sl->color : C_SPUR;
  if (S.kopf_nr != t || S.kopf_farbe != farbe) {
    S.kopf_nr = t;
    S.kopf_farbe = farbe;
    bild_leeren(S.b_kopf);
    bild_flaeche(S.b_kopf, (pkt_t[]){ { 10, 36 }, { 18, 36 }, { 15, 44 }, { 13, 44 } }, 4, 0xB98A3A);
    bild_quader(S.b_kopf, 14, 25, 7, 7, 6, 0x9AA09B);
    bild_quader(S.b_kopf, 14, 0, 14, 14, 21, 0x59605B);
    bild_ellipse(S.b_kopf, 8, 19, 3.5f, 4.5f, farbe);
    lv_obj_invalidate(S.kopf);
  }
  if (z->duese && druckt) {
    S.dx = z->dx, S.dy = z->dy;
    lv_obj_set_pos(S.kopf, (int)(z->dx - 13.5f), (int)(z->dy - 44));
  } else lv_obj_set_pos(S.kopf, SZ_W - 34, 8); // geparkt, Kopfwechsel, Spülen
}
static void zeitstrahl(const state_t *st, const sz_info_t *z, float p) {
  int jetzt = z->ok && z->n > 0 ? (z->idx + 1) * SZ_STREIFEN / z->n : (int)(p * SZ_STREIFEN);
  int pause = st->pause_layer > st->layer && st->layer_total > 0 ? (int)((st->pause_layer - 1) * (float)SZ_STREIFEN / st->layer_total) : 0;
  uint32_t stand = 1 + (uint32_t)jetzt + (uint32_t)pause * 512u + (z->ok ? 1u << 20 : 0) + (z->seq << 21) + (g_akz.akzent << 3);
  if (stand == S.strahl_neu) return;
  S.strahl_neu = stand;
  uint32_t f[SZ_STREIFEN];
  for (int x = 0; x < SZ_STREIFEN; x++) {
    uint32_t c = z->ok ? z->farbe[z->filament[x] & 15] : C_AKZENT;
    if ((c >> 16 & 255) + (c >> 8 & 255) + (c & 255) > 660) c = 0xB9BDB8; // Weiß wäre auf dem hellen Grund unsichtbar
    f[x] = x < jetzt ? c : farbe_mix(c, C_GRUND, z->ok ? 66 : 84);
  }
  bild_leeren(S.b_strahl);
  bild_streifen(S.b_strahl, 4, 12, f, SZ_STREIFEN);
  if (jetzt > 2 && jetzt < SZ_STREIFEN - 2) bild_flaeche(S.b_strahl, (pkt_t[]){ { jetzt - 1, 1 }, { jetzt + 1, 1 }, { jetzt + 1, 19 }, { jetzt - 1, 19 } }, 4, C_TINTE);
  if (pause) {
    float x = LV_CLAMP(7, pause, SZ_STREIFEN - 7);
    bild_flaeche(S.b_strahl, (pkt_t[]){ { x - 7, 2 }, { x - 5, 0 }, { x + 5, 0 }, { x + 7, 2 }, { x + 7, 18 }, { x + 5, 20 }, { x - 5, 20 }, { x - 7, 18 } }, 8, C_WARN);
    bild_linie(S.b_strahl, (pkt_t[]){ { x - 2, 6 }, { x - 2, 14 } }, 2, 2, 0xFFFFFF);
    bild_linie(S.b_strahl, (pkt_t[]){ { x + 2, 6 }, { x + 2, 14 } }, 2, 2, 0xFFFFFF);
  }
  lv_obj_invalidate(S.strahl);
}
static void titel(zustand_t z, const char *txt) {
  if (cur_page != PAGE_START) return;
  zustand_zeigen(title_ic, z);
  lv_label_set_text(title_lbl, txt);
}

static const pd_job_t *fin_next_job(void);
static void pd_start_cb(lv_event_t *e);
static void prep_open(const char *path, const char *name);
static void jobs_zeigen(int tab);
static void start_filament(int kopf);
static char act_id[48];
static void update_start(const state_t *st) {
  bool problem = !st->mr_online || st->klippy != KLIPPY_READY;
  if (st->job != JOB_COMPLETE) S.weg = false;
  bool fertig = st->job == JOB_COMPLETE && st->filename[0] && !S.weg;
  bool busy = !problem && (st->job == JOB_PRINTING || st->job == JOB_PAUSED || fertig);
  show(S.problem, problem);
  show(S.busy, busy);
  show(S.idle, !problem && !busy);
  bool light = light_available(st);
  show(S.light_idle, light);
  show(S.cam_idle, st->camera >= 0);
  btn_text(S.light_busy, st->light == 1 ? "Licht aus" : "Licht an");
  btn_text(S.light_idle, st->light == 1 ? "Licht aus" : "Licht an");

  if (problem) {
    titel(st->mr_online && st->klippy == KLIPPY_STARTUP ? Z_WARTET : Z_STOERUNG, st->mr_online && st->klippy == KLIPPY_STARTUP ? "Startet" : "Störung");
    if (!st->mr_online) {
      lv_label_set_text(S.prob_title, "Keine Verbindung zu Moonraker");
      lv_label_set_text(S.prob_text, "Der Druckerdienst antwortet nicht. Nach dem Einschalten dauert das bis zu einer Minute.");
    } else if (st->klippy == KLIPPY_STARTUP) {
      lv_label_set_text(S.prob_title, "Klipper startet …");
      lv_label_set_text(S.prob_text, st->klippy_msg[0] ? st->klippy_msg : "Einen Moment, der Drucker wird vorbereitet.");
    } else {
      lv_label_set_text(S.prob_title, st->klippy == KLIPPY_SHUTDOWN ? "Drucker angehalten" : "Klipper meldet einen Fehler");
      lv_label_set_text(S.prob_text, st->klippy_msg[0] ? st->klippy_msg : "Details stehen im Protokoll von Klipper.");
    }
    return;
  }

  if (busy) {
    char name[128], buf[120], d[24], uhr[16];
    int t = st->active_tool < 0 ? 0 : st->active_tool;
    const slot_t *sl = &st->slot[t];
    static sz_info_t z;
    sz_info(&z);
    float p = fertig ? 1 : st->progress < 0 ? 0 : st->progress > 1 ? 1 : st->progress;
    file_title(st->filename, name, sizeof name);
    if (!name[0]) snprintf(name, sizeof name, "Druck");
    // Heizt noch? Zuerst das Bett, dann die Düse
    const heater_t *hz = st->bed.target > 0 && st->bed.temp < st->bed.target - 3 ? &st->bed : st->ext[t].target > 0 && st->ext[t].temp < st->ext[t].target - 8 ? &st->ext[t] : NULL;
    static job_t vorher = JOB_IDLE;
    static uint32_t seit; // Beginn der Pause bzw. Druckende
    static bool seit_ok;
    if (vorher != st->job) {
      seit_ok = vorher == JOB_PRINTING || vorher == JOB_PAUSED;
      seit = lv_tick_get();
      vorher = st->job;
    }
    int minuten = (int)(lv_tick_elaps(seit) / 60000);
    int an = fertig ? A_FERTIG : st->job == JOB_PAUSED ? (pause_art == 2 || st->nexc > 0 ? A_STOERUNG : A_PAUSE) : hz && st->layer < 1 ? A_HEIZT : A_DRUCK;
    if (an != S.ansicht) { // Aufteilung der rechten Seite und der Knöpfe
      S.ansicht = an;
      bool wartet = an == A_PAUSE || an == A_STOERUNG;
      show(S.pct, an == A_DRUCK);
      show(S.zahl, an == A_HEIZT || an == A_FERTIG);
      show(S.zahl_txt, an == A_HEIZT);
      show(S.hbar, an == A_HEIZT);
      show(S.grund, wartet);
      show(S.sub, !wartet);
      lv_obj_set_y(S.sub, an == A_FERTIG ? 72 : 19);
      lv_obj_set_y(S.zahl, an == A_FERTIG ? 32 : 38);
      lv_obj_set_style_text_font(S.name, wartet ? &kz_18b : &kz_15b, 0);
      lv_obj_set_height(S.name, lv_font_get_line_height(wartet ? &kz_18b : &kz_15b));
      lv_obj_set_style_text_color(S.name, C(an == A_STOERUNG ? C_FEHL : an == A_PAUSE ? C_WARN : C_TINTE), 0);
      lv_obj_set_style_text_color(S.zahl, C(an == A_HEIZT ? C_HEISS : C_TINTE), 0);
      lv_obj_set_width(S.fin, an == A_DRUCK ? 92 : 190);
      show(S.gramm, an == A_DRUCK);
      btn_text(S.btn_pause, wartet ? "Fortsetzen" : an == A_FERTIG ? "Platte ist frei" : "Pause");
      btn_text(S.btn_mitte, an == A_STOERUNG ? "Filament" : "Anpassen");
      lv_obj_set_flex_grow(S.btn_pause, an == A_PAUSE || an == A_FERTIG ? 2 : 1);
      show(S.btn_hilfe, an == A_STOERUNG);
      lv_obj_set_flex_grow(S.btn_naechst, 2);
      show(S.btn_mitte, an != A_FERTIG);
      show(S.btn_stopp, an != A_FERTIG);
    }
    show(S.light_busy, light && (an == A_DRUCK || an == A_HEIZT));
    show(S.cam_busy, st->camera >= 0);
    show(S.btn_naechst, an == A_FERTIG && fin_next_job() != NULL);
    druck_bild(st, &z, sl, spool_rest(st, t));
    druckkopf(st, &z, sl, t);
    zeitstrahl(st, &z, p);
    float left = -1;
    if (st->total_duration > 0) left = st->total_duration - st->print_duration;
    else if (p > 0.02f) left = st->print_duration / p - st->print_duration;
    if (left < 0 && st->total_duration > 0) left = 0;
    time_t ende = time(NULL) + (time_t)(left > 0 ? left : 0);
    strftime(uhr, sizeof uhr, "%H:%M", localtime(&ende));
    fmt_dur(d, sizeof d, left > 0 ? left : 0);
    const char *now_doing = action_text(st->action_code);
    char gk[340];
    switch (an) {
      case A_HEIZT: {
        titel(Z_LAEUFT, now_doing && strstr(now_doing, "wärm") == NULL ? now_doing : "Heizt auf");
        lv_label_set_text(S.name, name);
        lv_label_set_text(S.sub, st->pref_bed_level ? "Danach vermisst der U1 das Bett" : "Danach geht der Druck los");
        lv_label_set_text_fmt(S.zahl, "%.0f°", hz->temp);
        if (hz == &st->bed) lv_label_set_text_fmt(S.zahl_txt, "Bett, Ziel %.0f°", hz->target);
        else lv_label_set_text_fmt(S.zahl_txt, "Kopf %d, Ziel %.0f°", t + 1, hz->target);
        lv_obj_update_layout(S.zahl);
        lv_obj_set_x(S.zahl_txt, 209 + lv_obj_get_width(S.zahl) + 10);
        lv_obj_set_width(S.zahl_txt, 400 - lv_obj_get_x(S.zahl_txt));
        lv_bar_set_value(S.hbar, (int)(LV_CLAMP(0.f, (hz->temp - 22) / (hz->target - 22), 1.f) * 1000), LV_ANIM_OFF);
        if (left >= 0) {
          lv_label_set_text_fmt(S.eta, "Druck dauert %s", d);
          lv_label_set_text_fmt(S.fin, "fertig gegen %s", uhr);
        } else {
          lv_label_set_text(S.eta, "");
          lv_label_set_text(S.fin, "");
        }
        break;
      }
      case A_PAUSE:
      case A_STOERUNG:
        titel(an == A_PAUSE ? Z_WARTET : Z_STOERUNG, an == A_PAUSE ? "Pausiert" : "Störung");
        lv_label_set_text(S.name, pause_kurz[0] ? pause_kurz : st->nexc > 0 ? "Der U1 meldet etwas" : "Von dir angehalten");
        if (st->nexc > 0 && !pause_reason[0]) snprintf(gk, sizeof gk, "%s", st->exc[0].msg);
        else if (pause_art == 1 && st->hinweis[0]) snprintf(gk, sizeof gk, "Hinweis aus dem Slicer. Danach fortsetzen.");
        else snprintf(gk, sizeof gk, "%s", pause_reason[0] ? pause_reason : "Der Kopf steht in der Parkposition. Zum Weiterdrucken auf Fortsetzen tippen.");
        lv_label_set_text(S.grund, gk);
        if (!seit_ok) lv_label_set_text(S.eta, "Druck wartet");
        else if (minuten < 1) lv_label_set_text(S.eta, "Seit eben");
        else if (minuten == 1) lv_label_set_text(S.eta, "Seit 1 Minute");
        else lv_label_set_text_fmt(S.eta, "Seit %d Minuten", minuten);
        if (st->bed.target > 0) lv_label_set_text_fmt(S.fin, "Danach noch %s, Bett auf %.0f°", d, st->bed.target);
        else lv_label_set_text_fmt(S.fin, "Danach noch %s. Bett ist aus!", d);
        lv_obj_set_style_text_color(S.fin, C(st->bed.target > 0 ? C_MATT : C_FEHL), 0);
        break;
      case A_FERTIG: {
        titel(Z_FREI, "Druck fertig");
        lv_label_set_text(S.name, name);
        fmt_dur(d, sizeof d, st->print_duration);
        lv_label_set_text(S.zahl, d);
        int l = 0;
        gk[0] = 0;
        if (LI && LI->ok && LI->weight > 0 && !strcmp(LI->path, st->filename)) l = snprintf(gk, sizeof gk, "%.0f g%s", LI->weight, seit_ok ? ", " : "");
        if (seit_ok && minuten < 1) snprintf(gk + l, sizeof gk - l, "gerade fertig");
        else if (seit_ok && minuten < 120) snprintf(gk + l, sizeof gk - l, "seit %d min fertig", minuten);
        else if (seit_ok) snprintf(gk + l, sizeof gk - l, "seit %d Stunden fertig", minuten / 60);
        lv_label_set_text(S.sub, gk);
        // Kühlt das Bett ab, löst sich das Teil von selbst
        bool kalt = st->bed.temp <= 35;
        static bool war_warm;
        if (!kalt) war_warm = true;
        else if (war_warm) war_warm = false, toast("Bett ist abgekühlt, das Teil lässt sich abnehmen");
        lv_label_set_text_fmt(S.eta, kalt ? "Teil lässt sich abnehmen" : "Bett noch %.0f°", st->bed.temp);
        lv_label_set_text(S.fin, kalt ? "Das Bett ist abgekühlt." : "Ab 35° geht es leichter ab.");
        break;
      }
      default:
        titel(Z_LAEUFT, now_doing ? now_doing : "Druckt");
        lv_label_set_text(S.name, name);
        if (sl->loaded) snprintf(buf, sizeof buf, "%s, Kopf %d", sl->material, t + 1);
        else snprintf(buf, sizeof buf, "Kopf %d", t + 1);
        lv_label_set_text(S.sub, buf);
        lv_label_set_text_fmt(S.pct, "%d %%", (int)(p * 100 + 0.5f));
        if (left >= 0) {
          lv_label_set_text_fmt(S.eta, "noch %s", d);
          lv_label_set_text_fmt(S.fin, "fertig %s", uhr);
        } else {
          lv_label_set_text(S.eta, "");
          lv_label_set_text(S.fin, "Restzeit folgt");
        }
    }
    if (an != A_PAUSE && an != A_STOERUNG) lv_obj_set_style_text_color(S.fin, C(C_MATT), 0);
    // Verbrauch: Bedarf laut Slicer mal Fortschritt
    static char li_datei[128];
    if (strcmp(li_datei, st->filename) && !(OV.root && OV.kind == 6)) {
      snprintf(li_datei, sizeof li_datei, "%s", st->filename);
      data_want_jobinfo(st->filename);
    }
    if (LI && LI->ok && LI->weight > 0 && !strcmp(LI->path, st->filename)) snprintf(buf, sizeof buf, "%.0f von %.0f g", LI->weight * p, LI->weight);
    else buf[0] = 0;
    lv_label_set_text(S.gramm, buf);
    if (st->layer_total <= 0) buf[0] = 0;
    else if (an == A_FERTIG || an == A_HEIZT) snprintf(buf, sizeof buf, "%d Schichten", st->layer_total);
    else snprintf(buf, sizeof buf, "Schicht %d von %d", st->layer, st->layer_total);
    lv_label_set_text(S.layer, buf);
    // Was als Nächstes kommt; zu wenig Filament geht vor
    int knapp = 0, kopf_knapp = -1;
    for (int i = PDS_TOOLS - 1; i >= 0 && an != A_FERTIG; i--)
      if (fehlt_filament(st, &z, i)) knapp |= 1 << i, kopf_knapp = i;
    char nx[160] = "";
    if (an == A_FERTIG) {
      const pd_job_t *j = fin_next_job();
      if (j) snprintf(nx, sizeof nx, "Danach: %s", j->name);
    } else if (kopf_knapp >= 0) snprintf(nx, sizeof nx, "Spule an Kopf %d reicht nicht, es fehlen etwa %d g", kopf_knapp + 1, fehlt_filament(st, &z, kopf_knapp));
    else { // Farbwechsel und Pause in der Reihenfolge, in der sie kommen, mit der Zeit bis dahin
      bool pause = st->pause_layer > st->layer, wechsel = z.ok && z.wechsel > 0;
      for (int k = 0, l = 0; k < 2; k++) {
        bool ist_pause = (k == 0) == (pause && (!wechsel || st->pause_layer <= z.wechsel));
        if (ist_pause ? !pause : !wechsel) continue;
        int schicht = ist_pause ? st->pause_layer : z.wechsel, min = z.ok ? sz_minuten(schicht) : -1;
        char was[24], wann[32];
        if (ist_pause) snprintf(was, sizeof was, "Pause");
        else if (z.wechsel_filament < st->nmap) snprintf(was, sizeof was, "Kopf %d", st->map[z.wechsel_filament] + 1);
        else snprintf(was, sizeof was, "Farbwechsel");
        if (min >= 60) snprintf(wann, sizeof wann, "in %d:%02d h", min / 60, min % 60);
        else if (min > 0) snprintf(wann, sizeof wann, "in %d min", min);
        else if (min == 0) snprintf(wann, sizeof wann, "gleich");
        else snprintf(wann, sizeof wann, "vor Schicht %d", schicht);
        l += snprintf(nx + l, sizeof nx - l, "%s%s %s", l ? ", " : "", was, wann);
      }
    }
    lv_label_set_text(S.naechst, nx);
    lv_obj_set_style_text_color(S.naechst, C(knapp ? C_FEHL : C_TINTE), 0);
    koepfe_zeigen(0, st, knapp, an == A_STOERUNG);
  } else {
    // Bett in der Farbe seiner Temperatur
    uint32_t bf = st->bed.temp > 35 ? farbe_mix(0x5F6461, 0xC4622D, LV_MIN(100, (int)((st->bed.temp - 35) * 3))) : 0x5F6461;
    if (S.bett_farbe != bf) {
      S.bett_farbe = bf;
      uint32_t *px = bild_punkte(S.b_bett);
      for (int y = 0; y < 114; y++)
        for (int x = 0; x < 150; x++) px[y * 150 + x] = 0xFF000000u | farbe_mix(0xFAFBF9, 0xDDE0DB, y * 100 / 114);
      bild_quader(S.b_bett, 75, 28, 72, 72, 5, bf);
      for (int i = 1; i < 6; i++) {
        float d = i * 12, h = 28;
        bild_linie(S.b_bett, (pkt_t[]){ { 75 + d * .866f, h + d * .5f }, { 75 + (d - 72) * .866f, h + (d + 72) * .5f } }, 2, .7f, farbe_mix(bf, 0xFFFFFF, 34));
        bild_linie(S.b_bett, (pkt_t[]){ { 75 - d * .866f, h + d * .5f }, { 75 + (72 - d) * .866f, h + (d + 72) * .5f } }, 2, .7f, farbe_mix(bf, 0xFFFFFF, 34));
      }
      lv_obj_invalidate(S.bett);
    }
    // Zustand oben, im Kasten immer der nächste mögliche Druck
    const char *vor = NULL;
    char vb[140], buf[160], name[128];
    file_title(st->filename, name, sizeof name);
    if ((st->job == JOB_CANCELLED || st->job == JOB_ERROR) && st->filename[0]) {
      titel(st->job == JOB_ERROR ? Z_STOERUNG : Z_FREI, st->job == JOB_ERROR ? "Druckfehler" : "Druck abgebrochen");
      snprintf(vb, sizeof vb, "%s", st->message[0] ? st->message : "Der letzte Druck wurde nicht fertig.");
      vor = vb;
    } else titel(Z_FREI, "Bereit");
    const pd_job_t *j = fin_next_job();
    const file_t *f = NULL;
    for (int i = 0; !j && SF && i < SF->n; i++)
      if (!f || SF->items[i].modified > f->modified) f = &SF->items[i];
    float est = j ? j->est : f ? f->est_time : 0, g = j ? j->grams : f ? f->weight_g : 0;
    S.go_id[0] = S.go_path[0] = 0;
    if (j) snprintf(S.go_id, sizeof S.go_id, "%s", j->id);
    if (f) snprintf(S.go_path, sizeof S.go_path, "%s", f->path), snprintf(S.go_name, sizeof S.go_name, "%s", f->name);
    lv_label_set_text(S.idle_vor, vor ? vor : j ? "Als Nächstes aus PrintDock" : f ? "Neueste Datei" : "");
    lv_obj_set_style_text_color(S.idle_vor, C(st->job == JOB_ERROR && vor ? C_FEHL : C_MATT), 0);
    lv_label_set_text(S.idle_title, j ? j->name : f ? f->name : "Bereit zum Drucken");
    bool was = j || f;
    if (!was) snprintf(buf, sizeof buf, "Aufträge kommen aus PrintDock oder direkt vom Slicer.");
    else if (est > 0) {
      char d[24], fin[16];
      time_t end = time(NULL) + (time_t)est;
      fmt_dur(d, sizeof d, est);
      strftime(fin, sizeof fin, "%H:%M", localtime(&end));
      snprintf(buf, sizeof buf, "%s, fertig gegen %s", d, fin);
    } else buf[0] = 0;
    lv_label_set_text(S.idle_sub, buf);
    lv_obj_set_height(S.idle_sub, was ? 16 : 34);
    show(S.idle_go, was);
    btn_text(S.idle_go, j ? "Starten" : "Vorbereiten");
    char pn[96], pw[40];
    float pd = 0;
    S.geplant = sp_plan(pn, sizeof pn, pw, sizeof pw, &pd);
    if (S.geplant) { // ein geplanter Druck geht vor
      lv_label_set_text_fmt(S.idle_vor, "Startet %s", pw);
      lv_obj_set_style_text_color(S.idle_vor, C(C_AKZENT), 0);
      lv_label_set_text(S.idle_title, pn);
      char d[24];
      fmt_dur(d, sizeof d, pd);
      lv_label_set_text_fmt(S.idle_sub, "Dauert %s. Platte frei lassen!", d);
      show(S.idle_go, false);
      j = NULL, g = 0;
      f = NULL;
    }
    show(S.idle_ab, S.geplant);
    show(S.idle_dot, j && j->ncolors > 0);
    if (j && j->ncolors > 0) lv_obj_set_style_bg_color(S.idle_dot, C(j->colors[0]), 0);
    lv_obj_set_x(S.idle_mat, j && j->ncolors > 0 ? 320 : 302);
    if (g > 0) snprintf(buf, sizeof buf, "%s\n%.0f g", j ? j->materials : f->materials, g);
    else snprintf(buf, sizeof buf, "%s", j ? j->materials : f ? f->materials : "");
    lv_label_set_text(S.idle_mat, buf);
    // Heute gedruckt
    time_t now = time(NULL);
    struct tm tm = *localtime(&now);
    tm.tm_hour = tm.tm_min = tm.tm_sec = 0;
    tm.tm_isdst = -1;
    time_t tag = mktime(&tm);
    int n = 0;
    float s = 0;
    for (int i = 0; SH && i < SH->n; i++)
      if (SH->items[i].end >= (double)tag) n += !strcmp(SH->items[i].status, "completed"), s += SH->items[i].duration;
    if (n) {
      char d[24];
      fmt_dur(d, sizeof d, s);
      snprintf(buf, sizeof buf, "Heute %d %s, %s", n, n == 1 ? "Druck" : "Drucke", d);
    } else snprintf(buf, sizeof buf, "%s", SH ? "Heute noch kein Druck" : "");
    lv_label_set_text(S.heute, buf);
    // Rechts: fällige Wartung, sonst was noch wartet
    const pd_task_t *w = NULL;
    int warten = 0;
    if (SP && SP->online) {
      for (int i = 0; i < SP->ntasks && !w; i++)
        if (!strcmp(SP->tasks[i].state, "due")) w = &SP->tasks[i];
      for (int i = 0; i < SP->njobs; i++) warten += !strcmp(SP->jobs[i].status, "queued") && &SP->jobs[i] != j;
    }
    S.wartung = w != NULL;
    if (w) snprintf(buf, sizeof buf, "Fällig: %s", w->title);
    else if (warten) snprintf(buf, sizeof buf, "Danach %d weitere%s", warten, warten == 1 ? "r Auftrag" : " Aufträge");
    else buf[0] = 0;
    lv_label_set_text(S.danach, buf);
    lv_obj_set_style_text_font(S.danach, w ? &kz_13b : &kz_13, 0);
    lv_obj_set_style_text_color(S.danach, C(w ? C_WARN : C_MATT), 0);
    koepfe_zeigen(1, st, 0, false);
  }
}

static void start_haupt_cb(lv_event_t *e) {
  if (S.ansicht != A_FERTIG) {
    pause_cb(e);
    return;
  }
  S.weg = true;
  if (SP && SP->paired) data_pd_plate_clear();
  ui_update(true);
}
static void start_mitte_cb(lv_event_t *e) {
  if (S.ansicht != A_STOERUNG) {
    tune_open(e);
    return;
  }
  state_lock();
  int t = g_state.active_tool;
  state_unlock();
  start_filament(t < 0 ? 0 : t);
}
static void start_naechst_cb(lv_event_t *e) {
  const pd_job_t *j = fin_next_job();
  if (!j) return;
  snprintf(act_id, sizeof act_id, "%s", j->id);
  pd_start_cb(e);
}
static void start_go_cb(lv_event_t *e) {
  if (S.geplant) {
    sp_absagen(NULL);
    ui_update(true);
  } else if (S.go_id[0]) {
    snprintf(act_id, sizeof act_id, "%s", S.go_id);
    pd_start_cb(e);
  } else if (S.go_path[0]) prep_open(S.go_path, S.go_name);
}
static void start_danach_cb(lv_event_t *e) {
  (void)e;
  if (S.wartung) ui_show(PAGE_MAINT);
  else jobs_zeigen(2);
}
static void start_heute_cb(lv_event_t *e) {
  (void)e;
  jobs_zeigen(1);
}
static void start_strahl_cb(lv_event_t *e) {
  state_lock();
  bool geht = g_state.layer_total > g_state.layer + 1;
  state_unlock();
  if (geht) pl_open(e);
}

// ---------------------------------------------------------------- Seite: Filament

static struct {
  lv_obj_t *card[PDS_TOOLS], *bild[PDS_TOOLS], *mat[PDS_TOOLS], *ven[PDS_TOOLS], *bar[PDS_TOOLS], *wt[PDS_TOOLS];
  lv_obj_t *pd[PDS_TOOLS];
  bild_t *b[PDS_TOOLS];
  uint32_t b_farbe[PDS_TOOLS];
  int b_voll[PDS_TOOLS]; // -1 leer, -2 noch nichts gezeichnet
  lv_obj_t *btn_wiz, *btn_edit, *btn_more;
  int sel;
} F;

// PrintDock-Spule am Werkzeug (Index in SP->spools oder -1)
static int pd_spool_at(int tool) {
  if (!SP || !SP->online) return -1;
  char key[8];
  snprintf(key, sizeof key, "T%d", tool);
  for (int i = 0; i < SP->nslots; i++) if (!strcmp(SP->slots[i].key, key)) return SP->slots[i].spool;
  return -1;
}

// Zustand des Einzugs als kurzer Text (leer = nichts los)
static const char *feed_text(const feed_t *f, uint32_t *color) {
  const char *s = f->state;
  *color = C_GUT;
  if (!*s) return "";
  if (strstr(s, "fail")) { *color = C_FEHL; return strstr(s, "unload") ? "Entladen fehlgeschlagen" : "Laden fehlgeschlagen"; }
  if (!strcmp(s, "unload_finish") || !strcmp(s, "load_finish") || !strcmp(s, "manual_sta_finish") || !strcmp(s, "wait_insert") || !strcmp(s, "inited") || !strcmp(s, "none")) return "";
  if (!strcmp(s, "preload_finish")) return "eingesteckt";
  if (!strncmp(s, "unload", 6)) return "entlädt …";
  if (!strncmp(s, "preload", 7)) return "zieht ein …";
  if (strstr(s, "heat")) return "heizt …";
  return "lädt …";
}

static int act_slot;
static void do_unload(void) {
  mr_gcode("AUTO_FEEDING EXTRUDER=%d UNLOAD=1", act_slot);
  char b[48];
  snprintf(b, sizeof b, "Kopf %d entlädt …", act_slot + 1);
  toast(b);
}
static bool busy_now(void) {
  state_lock();
  bool busy = g_state.job == JOB_PRINTING || g_state.job == JOB_PAUSED;
  state_unlock();
  if (busy) toast("Während des Drucks nicht möglich");
  return busy;
}
static void load_cb(lv_event_t *e) {
  (void)e;
  if (busy_now()) return;
  state_lock();
  feed_t f = g_state.feed[F.sel];
  bool loaded = g_state.slot[F.sel].loaded;
  state_unlock();
  char t[200];
  if (!f.present) {
    notice("Kein Einzug erkannt", "Für diesen Kopf meldet der U1 kein Einzugsmodul. Filament dann bitte über die Snapmaker-Oberfläche laden.");
  } else if (!f.detected) {
    snprintf(t, sizeof t, "Filament in den Einzug von Kopf %d stecken. Der U1 zieht es dann von selbst ein und heizt dafür die Düse.", F.sel + 1);
    notice("Filament einstecken", t);
  } else {
    mr_gcode("AUTO_FEEDING EXTRUDER=%d LOAD=1", F.sel);
    snprintf(t, sizeof t, loaded ? "Kopf %d: Filament wird nachgeladen …" : "Kopf %d lädt …", F.sel + 1);
    toast(t);
  }
}
static void unload_cb(lv_event_t *e) {
  (void)e;
  if (busy_now()) return;
  act_slot = F.sel;
  char t[200];
  snprintf(t, sizeof t, "Kopf %d heizt auf, das Filament wird zurückgezogen. Danach kann die Spule raus.", F.sel + 1);
  confirm("Filament entladen?", t, "Entladen", B_GO, do_unload);
}

// Spule aus PrintDock zuordnen
static void spool_pick_cb(lv_event_t *e) {
  int i = (int)(intptr_t)lv_event_get_user_data(e);
  char key[8];
  snprintf(key, sizeof key, "T%d", OV.idx);
  data_pd_assign(key, i >= 0 && SP && i < SP->nspools ? SP->spools[i].id : NULL);
  toast("Wird an PrintDock geschickt …");
  ov_close(NULL);
}
static void spool_cb(lv_event_t *e) {
  (void)e;
  if (!SP || !SP->online) {
    toast("PrintDock ist gerade nicht erreichbar");
    return;
  }
  char t[48];
  snprintf(t, sizeof t, "Kopf %d: Spule aus PrintDock", F.sel + 1);
  lv_obj_t *b = ov_open(5, t, false);
  OV.idx = F.sel;
  int cur = pd_spool_at(F.sel);
  list_item(b, NULL, ICON_CLOSE, "Keine Spule", "Spule vom Kopf nehmen (zurück ins Lager)", "", C_MATT, spool_pick_cb, (void *)(intptr_t)-1);
  for (int i = 0; i < SP->nspools; i++) {
    const pd_spool_t *s = &SP->spools[i];
    char title[96], sub[120], meta[48];
    snprintf(title, sizeof title, "%s%s%s", s->material, s->brand[0] ? " · " : "", s->brand);
    snprintf(sub, sizeof sub, "%s%s%d g", s->color_name, s->color_name[0] ? " · " : "", s->remaining);
    snprintf(meta, sizeof meta, "%s%s", s->nr, i == cur ? ", am Kopf" : "");
    lv_obj_t *it = list_item(b, NULL, ICON_SPOOL, title, sub, meta, i == cur ? C_GUT : C_MATT, spool_pick_cb, (void *)(intptr_t)i);
    // Farbe statt Vorschaubild
    lv_obj_t *tb = lv_obj_get_child(it, 0);
    lv_obj_clean(tb);
    lv_obj_set_style_bg_color(tb, C(s->color), 0);
  }
}

static void start_filament(int kopf) {
  F.sel = kopf;
  ui_show(PAGE_FILAMENT);
}
static void start_kopf_cb(lv_event_t *e) { // Kopf oder Bett auf der Startseite angetippt
  int i = (int)(intptr_t)lv_event_get_user_data(e);
  if (i < 4) {
    start_filament(i);
    return;
  }
  state_lock();
  bool druck = g_state.job == JOB_PRINTING || g_state.job == JOB_PAUSED;
  state_unlock();
  if (druck) tune_open(NULL);
  else vorheizen_cb(NULL);
}
static void slot_sel_cb(lv_event_t *e) {
  F.sel = (int)(intptr_t)lv_event_get_user_data(e);
  ui_update(true);
}
static void tool_cb(lv_event_t *e) {
  (void)e;
  mr_gcode("T%d", F.sel);
  char b[48];
  snprintf(b, sizeof b, "Wechsle zu Kopf %d …", F.sel + 1);
  toast(b);
}

static void filament_editor(int slot, const slot_t *sl);
static void edit_cb(lv_event_t *e) {
  (void)e;
  state_lock();
  slot_t sl = g_state.slot[F.sel];
  bool busy = g_state.job == JOB_PRINTING || g_state.job == JOB_PAUSED;
  state_unlock();
  if (busy) {
    toast("Während des Drucks nicht möglich");
    return;
  }
  if (sl.official) {
    toast("Original-Spule: die Daten kommen vom Tag");
    return;
  }
  filament_editor(F.sel, &sl);
}

static void fw_open_cb(lv_event_t *e);
static void more_do_cb(lv_event_t *e) {
  int k = (int)(intptr_t)lv_event_get_user_data(e);
  ov_close(NULL);
  if (k == 0) load_cb(e);
  else if (k == 1) unload_cb(e);
  else if (k == 2) spool_cb(e);
  else tool_cb(e);
}
static void fil_more_cb(lv_event_t *e) {
  (void)e;
  char t[48];
  snprintf(t, sizeof t, "Kopf %d: einzelne Schritte", F.sel + 1);
  lv_obj_t *b = ov_open(15, t, false);
  state_lock();
  bool loaded = g_state.slot[F.sel].loaded, active = g_state.active_tool == F.sel;
  state_unlock();
  list_item(b, NULL, ICON_PLUS, "Nur laden", "eingestecktes Filament bis zur Düse holen", "", C_MATT, more_do_cb, (void *)0);
  if (loaded) list_item(b, NULL, ICON_MINUS, "Nur entladen", "Filament zurückziehen, Spule bleibt eingestellt", "", C_MATT, more_do_cb, (void *)1);
  if (SP && SP->paired) list_item(b, NULL, ICON_SPOOL, "PrintDock-Spule zuordnen", "ohne das Filament zu wechseln", "", C_MATT, more_do_cb, (void *)2);
  if (!active) list_item(b, NULL, ICON_MOVE, "Kopf holen", "macht diesen Kopf zum aktiven", "", C_MATT, more_do_cb, (void *)3);
}

static void page_filament(lv_obj_t *p) {
  lv_obj_t *c = col(p, 8);
  lv_obj_set_size(c, lv_pct(100), lv_pct(100));
  lv_obj_t *r = row(c, 6);
  lv_obj_set_flex_grow(r, 1);
  for (int i = 0; i < PDS_TOOLS; i++) {
    lv_obj_t *k = card(r);
    lv_obj_add_flag(k, LV_OBJ_FLAG_CLICKABLE);
    lv_obj_add_event_cb(k, slot_sel_cb, LV_EVENT_CLICKED, (void *)(intptr_t)i);
    lv_obj_set_flex_grow(k, 1);
    lv_obj_set_width(k, 0);
    lv_obj_set_height(k, lv_pct(100));
    lv_obj_set_style_pad_all(k, 8, 0);
    lv_obj_set_flex_flow(k, LV_FLEX_FLOW_COLUMN);
    lv_obj_set_style_pad_row(k, 2, 0);
    lv_obj_set_style_border_color(k, C(C_AKZENT), 0);
    char t[8];
    snprintf(t, sizeof t, "Kopf %d", i + 1);
    label(k, t, &kz_13, C_MATT);
    F.bild[i] = bild_neu(k, 72, 82, &F.b[i]);
    F.b_voll[i] = -2;
    F.mat[i] = label(k, "", &kz_15b, C_TINTE);
    lv_obj_set_width(F.mat[i], lv_pct(100));
    lv_label_set_long_mode(F.mat[i], LV_LABEL_LONG_DOT);
    F.ven[i] = label(k, "", &kz_13, C_MATT);
    lv_obj_set_width(F.ven[i], lv_pct(100));
    lv_label_set_long_mode(F.ven[i], LV_LABEL_LONG_DOT);
    lv_obj_t *sp = box(k);
    lv_obj_set_flex_grow(sp, 1);
    F.pd[i] = label(k, "", &kz_12, C_MATT);
    lv_obj_set_width(F.pd[i], lv_pct(100));
    lv_label_set_long_mode(F.pd[i], LV_LABEL_LONG_DOT);
    F.bar[i] = bar(k, 8);
    lv_obj_set_width(F.bar[i], lv_pct(100));
    F.wt[i] = label(k, "", &kz_13b, C_TINTE);
    F.card[i] = k;
  }
  lv_obj_t *br = row(c, 6);
  lv_obj_set_flex_align(br, LV_FLEX_ALIGN_START, LV_FLEX_ALIGN_CENTER, LV_FLEX_ALIGN_CENTER);
  F.btn_wiz = button(br, "Spule wechseln", B_GO, fw_open_cb, NULL);
  lv_obj_set_flex_grow(F.btn_wiz, 2);
  F.btn_edit = button(br, "Sorte ändern", B_NORMAL, edit_cb, NULL);
  lv_obj_set_flex_grow(F.btn_edit, 1);
  F.btn_more = button(br, "Mehr", B_NORMAL, fil_more_cb, NULL);
  lv_obj_set_width(F.btn_more, 80);
  F.sel = 0;
}

static void update_filament(const state_t *st) {
  bool printing = st->job == JOB_PRINTING || st->job == JOB_PAUSED;
  for (int i = 0; i < PDS_TOOLS; i++) {
    const slot_t *s = &st->slot[i];
    lv_obj_set_style_border_width(F.card[i], i == F.sel ? 2 : 0, 0);
    lv_obj_set_style_pad_all(F.card[i], i == F.sel ? 6 : 8, 0); // Rahmen zählt mit, der Inhalt bleibt stehen
    int g = s->loaded ? spool_rest(st, i) : -1, voll = !s->loaded ? -1 : g < 0 ? 70 : g > 1000 ? 100 : g / 10;
    uint32_t farbe = s->has_color ? s->color : C_SPUR;
    if (F.b_voll[i] != voll || F.b_farbe[i] != farbe) {
      F.b_voll[i] = voll;
      F.b_farbe[i] = farbe;
      bild_leeren(F.b[i]);
      bild_spule(F.b[i], 0, 0, 72, farbe, voll / 100.f, voll < 0);
      lv_obj_invalidate(F.bild[i]);
    }
    lv_label_set_text(F.mat[i], s->loaded ? s->material : "Leer");
    uint32_t fc;
    const char *ft = feed_text(&st->feed[i], &fc); // was der Einzug gerade tut, geht dem Hersteller vor
    lv_label_set_text(F.ven[i], ft[0] ? ft : s->loaded ? (s->vendor[0] ? s->vendor : "ohne Angabe") : "keine Spule");
    lv_obj_set_style_text_color(F.ven[i], C(ft[0] ? fc : C_MATT), 0);
    show(F.bar[i], g >= 0);
    bool knapp = g >= 0 && g < 100;
    lv_bar_set_value(F.bar[i], g > 1000 ? 1000 : g < 0 ? 0 : g, LV_ANIM_OFF);
    lv_obj_set_style_bg_color(F.bar[i], C(knapp ? C_WARN : C_AKZENT), LV_PART_INDICATOR);
    if (g >= 0) lv_label_set_text_fmt(F.wt[i], knapp ? "nur %d g" : "%d g", g);
    else lv_label_set_text(F.wt[i], "");
    lv_obj_set_style_text_color(F.wt[i], C(knapp ? C_WARN : C_TINTE), 0);
    int ps = pd_spool_at(i);
    lv_label_set_text(F.pd[i], ps >= 0 ? SP->spools[ps].nr : "");
    show(F.pd[i], ps >= 0);
  }
  bool ready = !printing && st->klippy == KLIPPY_READY;
  enable(F.btn_wiz, ready);
  enable(F.btn_edit, ready);
  enable(F.btn_more, ready);
}

// ---------------------------------------------------------------- Seiten, die PrintDock brauchen

static void page_placeholder(lv_obj_t *p, const char *icon, const char *ov, const char *title, const char *text) {
  lv_obj_t *c = card(p);
  lv_obj_set_size(c, lv_pct(100), lv_pct(100));
  lv_obj_set_flex_flow(c, LV_FLEX_FLOW_COLUMN);
  lv_obj_set_flex_align(c, LV_FLEX_ALIGN_CENTER, LV_FLEX_ALIGN_CENTER, LV_FLEX_ALIGN_CENTER);
  lv_obj_set_style_pad_all(c, 24, 0);
  lv_obj_set_style_pad_row(c, 6, 0);
  label(c, icon, &kz_icons_22, C_AKZENT);
  overline(c, ov);
  label(c, title, &kz_18b, C_TINTE);
  lv_obj_t *t = label(c, text, &kz_13, C_MATT);
  lv_obj_set_width(t, lv_pct(100));
  lv_label_set_long_mode(t, LV_LABEL_LONG_WRAP);
  lv_obj_set_style_text_align(t, LV_TEXT_ALIGN_CENTER, 0);
}

// ---------------------------------------------------------------- Seite: Aufträge (Dateien, Verlauf, PrintDock)

static struct {
  lv_obj_t *tab[3], *list, *refresh;
  int tab_sel;
  bool loading[3];
} J;
static const char *job_tabs[3] = { "Dateien", "Verlauf", "PrintDock" };
static char act_path[200], act_id[48];

static void fmt_date(char *out, size_t n, double t) {
  if (t <= 0) {
    snprintf(out, n, "–");
    return;
  }
  time_t tt = (time_t)t, now = time(NULL);
  struct tm a, b;
  localtime_r(&tt, &a);
  localtime_r(&now, &b);
  if (a.tm_year == b.tm_year && a.tm_yday == b.tm_yday) strftime(out, n, "heute %H:%M", &a);
  else if (a.tm_year == b.tm_year && a.tm_yday == b.tm_yday - 1) strftime(out, n, "gestern %H:%M", &a);
  else strftime(out, n, "%d.%m.%Y %H:%M", &a);
}

static void jobs_empty(const char *icon, const char *title, const char *text) {
  lv_obj_t *c = card(J.list);
  lv_obj_set_size(c, lv_pct(100), LV_SIZE_CONTENT);
  lv_obj_set_style_pad_all(c, 18, 0);
  lv_obj_set_flex_flow(c, LV_FLEX_FLOW_COLUMN);
  lv_obj_set_flex_align(c, LV_FLEX_ALIGN_CENTER, LV_FLEX_ALIGN_CENTER, LV_FLEX_ALIGN_CENTER);
  lv_obj_set_style_pad_row(c, 6, 0);
  label(c, icon, &kz_icons_22, C_AKZENT);
  label(c, title, &kz_18b, C_TINTE);
  lv_obj_t *t = label(c, text, &kz_13, C_MATT);
  lv_obj_set_width(t, lv_pct(100));
  lv_label_set_long_mode(t, LV_LABEL_LONG_WRAP);
  lv_obj_set_style_text_align(t, LV_TEXT_ALIGN_CENTER, 0);
}

static bool printer_ready(void) {
  state_lock();
  bool ok = g_state.klippy == KLIPPY_READY && g_state.job != JOB_PRINTING && g_state.job != JOB_PAUSED;
  state_unlock();
  return ok;
}

// geladene Materialien als Text, z. B. „T0 PLA · T1 PETG“
static void loaded_text(char *out, size_t n) {
  out[0] = 0;
  state_lock();
  for (int i = 0; i < PDS_TOOLS; i++) {
    if (!g_state.slot[i].loaded) continue;
    size_t l = strlen(out);
    snprintf(out + l, n - l, "%sT%d %s", l ? " · " : "", i, g_state.slot[i].material);
  }
  state_unlock();
  if (!out[0]) snprintf(out, n, "nichts geladen");
}

// ---------------------------------------------------------------- Druck vorbereiten (Filament zuordnen, Optionen) wie im Original

enum { TAG_PRINT = 301 };
static struct {
  char path[200], name[96];
  jobinfo_t *ji;
  int map[JI_MAX];        // Filament → Werkzeug
  bool opt[3];            // Bett vermessen, Fluss kalibrieren, Zeitraffer
  int pause;              // Pause vor dieser Schicht, 0 = keine
  float pause_z;
  bool keep_map;          // Zuordnung von Hand nicht neu vorschlagen
  lv_obj_t *tgt[JI_MAX], *tgt_sw[JI_MAX], *warn[JI_MAX], *start;
  // Prüfung der Datei
  lv_obj_t *bild, *masse, *pruef;
  bild_t *b;
  uint32_t seq;
  bool schwer;              // vor dem Start noch einmal nachfragen
  char schwer_text[300], pruef_alt[700];
} PR;

// Farbabstand nach CIEDE2000 (wie das Auge Farben unterscheidet): unter 2 kaum sichtbar, über 15 deutlich anders
static void rgb_to_lab(uint32_t c, float *L, float *A, float *B) {
  float v[3] = { ((c >> 16) & 255) / 255.f, ((c >> 8) & 255) / 255.f, (c & 255) / 255.f };
  for (int i = 0; i < 3; i++) v[i] = v[i] > 0.04045f ? powf((v[i] + 0.055f) / 1.055f, 2.4f) : v[i] / 12.92f;
  float x = (v[0] * 0.4124f + v[1] * 0.3576f + v[2] * 0.1805f) / 0.95047f;
  float y = v[0] * 0.2126f + v[1] * 0.7152f + v[2] * 0.0722f;
  float z = (v[0] * 0.0193f + v[1] * 0.1192f + v[2] * 0.9505f) / 1.08883f;
  float f[3] = { x, y, z };
  for (int i = 0; i < 3; i++) f[i] = f[i] > 0.008856f ? cbrtf(f[i]) : 7.787f * f[i] + 16.f / 116.f;
  *L = 116 * f[1] - 16;
  *A = 500 * (f[0] - f[1]);
  *B = 200 * (f[1] - f[2]);
}
static float color_delta(uint32_t c1, uint32_t c2) {
  float L1, a1, b1, L2, a2, b2;
  rgb_to_lab(c1, &L1, &a1, &b1);
  rgb_to_lab(c2, &L2, &a2, &b2);
  const float PI = 3.14159265f, deg = PI / 180.f;
  float C1 = hypotf(a1, b1), C2 = hypotf(a2, b2), Cm = (C1 + C2) / 2;
  float G = 0.5f * (1 - sqrtf(powf(Cm, 7) / (powf(Cm, 7) + powf(25, 7))));
  float a1p = (1 + G) * a1, a2p = (1 + G) * a2;
  float C1p = hypotf(a1p, b1), C2p = hypotf(a2p, b2);
  float h1p = atan2f(b1, a1p), h2p = atan2f(b2, a2p);
  if (h1p < 0) h1p += 2 * PI;
  if (h2p < 0) h2p += 2 * PI;
  float dLp = L2 - L1, dCp = C2p - C1p, dhp = h2p - h1p;
  if (C1p * C2p == 0) dhp = 0;
  else if (dhp > PI) dhp -= 2 * PI;
  else if (dhp < -PI) dhp += 2 * PI;
  float dHp = 2 * sqrtf(C1p * C2p) * sinf(dhp / 2);
  float Lm = (L1 + L2) / 2, Cmp = (C1p + C2p) / 2, hmp = h1p + h2p;
  if (C1p * C2p != 0) {
    if (fabsf(h1p - h2p) > PI) hmp += hmp < 2 * PI ? 2 * PI : -2 * PI;
    hmp /= 2;
  }
  float T = 1 - 0.17f * cosf(hmp - 30 * deg) + 0.24f * cosf(2 * hmp) + 0.32f * cosf(3 * hmp + 6 * deg) - 0.20f * cosf(4 * hmp - 63 * deg);
  float Sl = 1 + 0.015f * (Lm - 50) * (Lm - 50) / sqrtf(20 + (Lm - 50) * (Lm - 50));
  float Sc = 1 + 0.045f * Cmp, Sh = 1 + 0.015f * Cmp * T;
  float dth = 30 * deg * expf(-powf((hmp / deg - 275) / 25, 2));
  float Rc = 2 * sqrtf(powf(Cmp, 7) / (powf(Cmp, 7) + powf(25, 7))), Rt = -sinf(2 * dth) * Rc;
  float tl = dLp / Sl, tc = dCp / Sc, th = dHp / Sh;
  return sqrtf(tl * tl + tc * tc + th * th + Rt * tc * th);
}
static bool type_match(const char *file_type, const slot_t *s) {
  if (!file_type[0] || !s->loaded) return false;
  const char *t = s->type_raw[0] ? s->type_raw : s->material;
  size_t l = strlen(file_type);
  return !strncasecmp(file_type, t, l) && (t[l] == 0 || t[l] == ' ');
}

// Vorschlag: gleiches Material, ähnlichste Farbe, möglichst jedes Werkzeug nur einmal
static void prep_automap(const state_t *st) {
  bool taken[PDS_TOOLS] = { 0 };
  for (int i = 0; i < PR.ji->n; i++) {
    PR.map[i] = i % PDS_TOOLS;
    if (!PR.ji->f[i].used) continue;
    int best = -1;
    uint32_t bs = 0xFFFFFFFF;
    for (int t = 0; t < PDS_TOOLS; t++) {
      const slot_t *s = &st->slot[t];
      if (!s->loaded) continue;
      uint32_t sc = (type_match(PR.ji->f[i].type, s) ? 0 : 1000) + (taken[t] ? 400 : 0) + (PR.ji->f[i].has_color ? (uint32_t)(color_delta(PR.ji->f[i].color, s->color) * 4) : 0);
      if (sc < bs) bs = sc, best = t;
    }
    if (best >= 0) {
      PR.map[i] = best;
      taken[best] = true;
    }
  }
}

// Welcher Kopf springt ein, wenn t leer wird? Gleiche Regeln wie die Firmware (INNER_AUTO_REPLENISH_FILAMENT).
// Rückgabe: Kopf oder -1, dann steht in why der Grund.
static int reserve_for(const state_t *st, int t, char *why, size_t n) {
  if (!st->pref_replenish) {
    snprintf(why, n, "automatisches Nachladen ist aus");
    return -1;
  }
  const slot_t *a = &st->slot[t];
  int best = -1, rank = 0;
  uint32_t bd = 0xFFFFFFFF;
  snprintf(why, n, "kein zweiter Kopf mit gleichem Filament");
  for (int i = 0; i < PDS_TOOLS; i++) {
    const slot_t *b = &st->slot[i];
    if (i == t || !b->loaded) continue;
    char w[80] = "";
    int rk = 0;
    if (strcmp(a->type_raw, b->type_raw)) continue;
    if (!b->vendor_raw[0]) rk = 1, snprintf(w, sizeof w, "bei Kopf %d fehlt der Hersteller", i + 1);
    else if (strcmp(a->vendor_raw, b->vendor_raw)) rk = 1, snprintf(w, sizeof w, "Kopf %d hat einen anderen Hersteller", i + 1);
    else if (strcmp(a->sub_raw, b->sub_raw)) rk = 2, snprintf(w, sizeof w, "Kopf %d hat eine andere Variante", i + 1);
    else if (st->nozzle[i] != st->nozzle[t]) rk = 3, snprintf(w, sizeof w, "Kopf %d hat eine andere Düse", i + 1);
    else if (a->color != b->color && !st->pref_replenish_any_color) rk = 4, snprintf(w, sizeof w, "Kopf %d hat eine andere Farbe", i + 1);
    else if (strcmp(st->feed[i].state, "load_finish") && (!st->feed[i].present || st->feed[i].auto_off || !st->feed[i].detected))
      rk = 5, snprintf(w, sizeof w, "bei Kopf %d ist nichts eingesteckt", i + 1);
    else {
      uint32_t d = a->color == b->color ? 0 : (uint32_t)(color_delta(a->color, b->color) * 10) + 1;
      if (d < bd) bd = d, best = i;
      continue;
    }
    if (rk > rank) rank = rk, snprintf(why, n, "%s", w);
  }
  return best;
}
// Rest auf der Spule in g: PrintDock, sonst Tag, sonst -1
static int spool_rest(const state_t *st, int t) {
  int p = pd_spool_at(t);
  if (p >= 0) return SP->spools[p].remaining;
  return st->slot[t].weight_g > 0 ? st->slot[t].weight_g : -1;
}

static void prep_show_row(int i, const state_t *st) {
  int t = PR.map[i];
  const slot_t *s = &st->slot[t];
  char b[64];
  snprintf(b, sizeof b, "Kopf %d: %s", t + 1, s->loaded ? s->material : "leer");
  lv_label_set_text(PR.tgt[i], b);
  lv_obj_set_style_bg_color(PR.tgt_sw[i], C(s->loaded ? s->color : C_GRUND), 0);
  const ji_fil_t *f = &PR.ji->f[i];
  char w[320] = "";
  uint32_t wc = C_WARN;
  if (!s->loaded) snprintf(w, sizeof w, "Kopf %d ist leer. Filament laden oder anderen Kopf wählen", t + 1), wc = C_FEHL;
  else if (f->type[0] && !type_match(f->type, s)) snprintf(w, sizeof w, "Material passt nicht: Datei %s, Kopf %d %s", f->type, t + 1, s->material);
  else if (f->has_color && color_delta(f->color, s->color) > 15) snprintf(w, sizeof w, "andere Farbe als im Slicer"), wc = C_MATT;
  if (s->loaded && wc != C_FEHL) { // reicht die Spule?
    float need = 0;
    for (int k = 0; k < PR.ji->n; k++) if (PR.ji->f[k].used && PR.map[k] == t && PR.ji->f[k].grams > 0) need += PR.ji->f[k].grams;
    int rest = spool_rest(st, t);
    char q[180] = "", why[80];
    if (need > 0 && rest >= 0 && need * 1.03f + 3 > rest) {
      int rv = reserve_for(st, t, why, sizeof why);
      if (rv >= 0) snprintf(q, sizeof q, "Spule wird leer (braucht %.0f g, noch %d g da). Danach druckt Kopf %d weiter.", need, rest, rv + 1);
      else snprintf(q, sizeof q, "Spule reicht nicht: braucht %.0f g, noch %d g da. Kein Ersatz, %s.", need, rest, why);
      wc = rv >= 0 ? C_MATT : C_FEHL;
    } else if (need > 0 && rest >= 0 && !w[0]) snprintf(q, sizeof q, "Spule reicht, danach sind noch etwa %.0f g übrig", rest - need), wc = C_GUT;
    if (q[0]) {
      size_t l = strlen(w);
      snprintf(w + l, sizeof w - l, "%s%s", l ? "\n" : "", q);
    }
  }
  lv_label_set_text(PR.warn[i], w);
  lv_obj_set_style_text_color(PR.warn[i], C(wc), 0);
  show(PR.warn[i], w[0] != 0);
}

static void prep_pruefen(const state_t *st);
static void prep_refresh(void) {
  if (OV.kind != 6 || !PR.ji) return;
  state_t st;
  state_lock();
  memcpy(&st, &g_state, sizeof st);
  state_unlock();
  bool ok = st.klippy == KLIPPY_READY && st.job != JOB_PRINTING && st.job != JOB_PAUSED;
  for (int i = 0; i < PR.ji->n; i++) {
    if (!PR.tgt[i]) continue;
    prep_show_row(i, &st);
    if (PR.ji->f[i].used && !st.slot[PR.map[i]].loaded) ok = false;
  }
  prep_pruefen(&st);
  if (PR.start) enable(PR.start, ok && PR.ji->ok);
}

static void prep_tgt_cb(lv_event_t *e) {
  int i = (int)(intptr_t)lv_event_get_user_data(e);
  PR.map[i] = (PR.map[i] + 1) % PDS_TOOLS;
  prep_refresh();
}
static void prep_opt_cb(lv_event_t *e) {
  int k = (int)(intptr_t)lv_event_get_user_data(e);
  PR.opt[k] = lv_obj_has_state(lv_event_get_target(e), LV_STATE_CHECKED);
}

static void prep_start_do(void);
static bool el_prep, el_prep_kommt; // Datei wird für Endless Print vorbereitet
static void el_uebernehmen(void);
static void prep_start_frei(void) { platte_frei(prep_start_do, prep_back); }
static void prep_start_cb(lv_event_t *e) {
  (void)e;
  if (!PR.ji || !printer_ready()) {
    toast("Der Drucker ist gerade nicht bereit");
    return;
  }
  if (el_prep) {
    el_uebernehmen();
    return;
  }
  if (PR.schwer) confirm_ex("Trotzdem drucken?", PR.schwer_text, "Trotzdem drucken", B_RED, prep_start_frei, "Zurück", NULL);
  else prep_start_frei();
}
static int druck_starts; // für den Test
static void prep_start_do(void) {
  if (!PR.ji || !printer_ready()) {
    toast("Der Drucker ist gerade nicht bereit");
    return;
  }
  if (strchr(PR.path, '"')) {
    toast("Dateiname mit Anführungszeichen geht nicht");
    return;
  }
  // wie die Snapmaker-Oberfläche: Zuordnung und Optionen gehen mit dem Startbefehl an den U1
  char g[2600];
  int l = snprintf(g, sizeof g, "SDCARD_PRINT_FILE_WITH_PARAMETERS FILENAME=\"%s\"", PR.path);
  const jobinfo_t *j = PR.ji;
  if (j->n > 0) {
    l += snprintf(g + l, sizeof g - l, " MAP_TABLE=[");
    for (int i = 0; i < j->n; i++) l += snprintf(g + l, sizeof g - l, "%s[%d,%d]", i ? "," : "", i, PR.map[i]);
    l += snprintf(g + l, sizeof g - l, "]");
    bool types = true, temps = true, flows = true;
    for (int i = 0; i < j->n; i++) {
      if (!j->f[i].type[0] || strchr(j->f[i].type, '\'') || strchr(j->f[i].type, '"')) types = false;
      if (j->f[i].temp <= 0) temps = false;
      if (j->f[i].flow <= 0.001f) flows = false;
    }
    if (types) {
      l += snprintf(g + l, sizeof g - l, " FILAMENT_TYPE=\"[");
      for (int i = 0; i < j->n; i++) l += snprintf(g + l, sizeof g - l, "%s'%s'", i ? "," : "", j->f[i].type);
      l += snprintf(g + l, sizeof g - l, "]\"");
    }
    if (temps) {
      l += snprintf(g + l, sizeof g - l, " NOZZLE_TEMP=[");
      for (int i = 0; i < j->n; i++) l += snprintf(g + l, sizeof g - l, "%s%d", i ? "," : "", j->f[i].temp);
      l += snprintf(g + l, sizeof g - l, "]");
    }
    if (flows) {
      l += snprintf(g + l, sizeof g - l, " FILAMENT_FLOW_RATIO=[");
      for (int i = 0; i < j->n; i++) l += snprintf(g + l, sizeof g - l, "%s%.3f", i ? "," : "", j->f[i].flow);
      l += snprintf(g + l, sizeof g - l, "]");
    }
  }
  l += snprintf(g + l, sizeof g - l, " BED_LEVEL=%d FLOW_CALIBRATE=%d TIME_LAPSE_CAMERA=%d", PR.opt[0], PR.opt[1], PR.opt[2]);
  if (PR.opt[1] && j->n > 0) {
    bool used_t[PDS_TOOLS] = { 0 };
    for (int i = 0; i < j->n; i++) if (j->f[i].used) used_t[PR.map[i]] = true;
    l += snprintf(g + l, sizeof g - l, " FLOW_CALIBRATE_EXTRUDERS=[");
    bool first = true;
    for (int t = 0; t < PDS_TOOLS; t++) if (used_t[t]) l += snprintf(g + l, sizeof g - l, "%s%d", first ? "" : ",", t), first = false;
    l += snprintf(g + l, sizeof g - l, "]");
  }
  // vorher setzen: die Pause gilt auch für die ersten Schichten; „keine“ räumt einen alten Rest weg
  mr_gcode("SET_PAUSE_AT_LAYER ENABLE=%d LAYER=%d", PR.pause > 0, PR.pause);
  pds_log("start: %s (Pause %d)", g, PR.pause);
  druck_starts++;
  mr_gcode_tag(TAG_PRINT, "%s", g);
  ov_close(NULL);
  toast("Druck startet …");
  ui_show(PAGE_START);
}

static void prep_pause_cb(lv_event_t *e) {
  (void)e;
  ly_pickmode = true;
  layers_open(PR.path);
}
static int prep_pause_layer(void) { return PR.pause; }

static void prep_kopfteil(lv_obj_t *b, const jobinfo_t *j);
static void prep_pruefen(const state_t *st);
static void prep_build(void) {
  lv_obj_t *b = OV.body;
  lv_obj_clean(b);
  memset(PR.tgt, 0, sizeof PR.tgt);
  const jobinfo_t *j = PR.ji;
  state_t st;
  state_lock();
  memcpy(&st, &g_state, sizeof st);
  state_unlock();
  char t[160];
  if (!j->ok) {
    label(b, PR.name, &kz_15b, C_TINTE);
    lv_obj_t *x = label(b, j->err[0] ? j->err : "Datei nicht lesbar", &kz_13, C_FEHL);
    lv_obj_set_width(x, lv_pct(100));
    enable(PR.start, false);
    return;
  }
  prep_kopfteil(b, j);
  overline(b, "Filament zuordnen");
  int nused = 0;
  for (int i = 0; i < j->n; i++) if (j->f[i].used) nused++;
  if (!nused) {
    lv_obj_t *x = label(b, "Die Datei nennt keine Filamente – gedruckt wird mit der Zuordnung, die der U1 gerade hat.", &kz_13, C_MATT);
    lv_obj_set_width(x, lv_pct(100));
    lv_label_set_long_mode(x, LV_LABEL_LONG_WRAP);
  }
  if (!PR.keep_map) prep_automap(&st);
  PR.keep_map = true;
  for (int i = 0; i < j->n; i++) {
    const ji_fil_t *f = &j->f[i];
    if (!f->used) continue;
    lv_obj_t *c = card(b);
    lv_obj_set_size(c, lv_pct(100), LV_SIZE_CONTENT);
    lv_obj_set_style_pad_all(c, 6, 0);
    lv_obj_set_style_pad_left(c, 10, 0);
    lv_obj_set_flex_flow(c, LV_FLEX_FLOW_COLUMN);
    lv_obj_set_style_pad_row(c, 2, 0);
    lv_obj_t *r = row(c, 8);
    lv_obj_set_flex_align(r, LV_FLEX_ALIGN_START, LV_FLEX_ALIGN_CENTER, LV_FLEX_ALIGN_CENTER);
    lv_obj_t *dot = box(r);
    lv_obj_set_size(dot, 18, 18);
    lv_obj_set_style_radius(dot, LV_RADIUS_CIRCLE, 0);
    lv_obj_set_style_bg_color(dot, C(f->has_color ? f->color : C_GRUND), 0);
    lv_obj_set_style_bg_opa(dot, LV_OPA_COVER, 0);
    lv_obj_set_style_border_color(dot, C(C_LINIE), 0);
    lv_obj_set_style_border_width(dot, 1, 0);
    if (f->grams > 0) snprintf(t, sizeof t, "F%d · %s · %.0f g", i + 1, f->type[0] ? f->type : "?", f->grams);
    else snprintf(t, sizeof t, "F%d · %s", i + 1, f->type[0] ? f->type : "?");
    lv_obj_t *fl = label(r, t, &kz_13b, C_TINTE);
    lv_obj_set_flex_grow(fl, 1);
    label(r, ICON_NEXT, &kz_icons_14, C_LINIE);
    lv_obj_t *bt = button(r, "", B_NORMAL, prep_tgt_cb, (void *)(intptr_t)i);
    lv_obj_set_size(bt, 168, 34);
    lv_obj_t *bl = lv_obj_get_child(bt, 0);
    lv_obj_set_flex_flow(bt, LV_FLEX_FLOW_ROW);
    lv_obj_set_flex_align(bt, LV_FLEX_ALIGN_START, LV_FLEX_ALIGN_CENTER, LV_FLEX_ALIGN_CENTER);
    lv_obj_set_style_pad_hor(bt, 8, 0);
    lv_obj_set_style_pad_column(bt, 6, 0);
    PR.tgt_sw[i] = box(bt);
    lv_obj_set_size(PR.tgt_sw[i], 16, 16);
    lv_obj_set_style_radius(PR.tgt_sw[i], 4, 0);
    lv_obj_set_style_bg_opa(PR.tgt_sw[i], LV_OPA_COVER, 0);
    lv_obj_set_style_border_color(PR.tgt_sw[i], C(C_LINIE), 0);
    lv_obj_set_style_border_width(PR.tgt_sw[i], 1, 0);
    lv_obj_move_to_index(PR.tgt_sw[i], 0);
    PR.tgt[i] = bl;
    lv_obj_set_style_text_font(bl, &kz_13b, 0);
    lv_obj_set_flex_grow(bl, 1);
    lv_label_set_long_mode(bl, LV_LABEL_LONG_DOT);
    PR.warn[i] = label(c, "", &kz_13, C_WARN);
    lv_obj_set_width(PR.warn[i], lv_pct(100));
    lv_label_set_long_mode(PR.warn[i], LV_LABEL_LONG_WRAP);
  }
  if (nused) {
    lv_obj_t *h = label(b, "Kopf antippen, um ihn zu wechseln.", &kz_13, C_MATT);
    lv_obj_set_width(h, lv_pct(100));
  }
  overline(b, "Vor dem Druck");
  static const char *opts[3] = { "Bett vermessen", "Fluss kalibrieren (Pressure Advance)", "Zeitraffer aufnehmen" };
  for (int k = 0; k < 3; k++) {
    lv_obj_t *c = card(b);
    lv_obj_set_size(c, lv_pct(100), 40);
    lv_obj_set_style_pad_hor(c, 10, 0);
    lv_obj_set_flex_flow(c, LV_FLEX_FLOW_ROW);
    lv_obj_set_flex_align(c, LV_FLEX_ALIGN_SPACE_BETWEEN, LV_FLEX_ALIGN_CENTER, LV_FLEX_ALIGN_CENTER);
    label(c, opts[k], &kz_13, C_TINTE);
    lv_obj_t *sw = lv_switch_create(c);
    lv_obj_set_size(sw, 46, 24);
    lv_obj_set_style_bg_color(sw, C(C_LINIE), 0);
    lv_obj_set_style_bg_color(sw, C(C_AKZENT), LV_PART_INDICATOR | LV_STATE_CHECKED);
    if (PR.opt[k]) lv_obj_add_state(sw, LV_STATE_CHECKED);
    lv_obj_add_event_cb(sw, prep_opt_cb, LV_EVENT_VALUE_CHANGED, (void *)(intptr_t)k);
  }
  lv_obj_t *pc = card(b);
  lv_obj_set_size(pc, lv_pct(100), 44);
  lv_obj_set_style_pad_hor(pc, 10, 0);
  lv_obj_set_flex_flow(pc, LV_FLEX_FLOW_ROW);
  lv_obj_set_flex_align(pc, LV_FLEX_ALIGN_SPACE_BETWEEN, LV_FLEX_ALIGN_CENTER, LV_FLEX_ALIGN_CENTER);
  label(pc, "Pause einlegen", &kz_13, C_TINTE);
  if (PR.pause && PR.pause_z > 0) {
    char z[16];
    snprintf(z, sizeof z, "%.1f", PR.pause_z);
    for (char *c = z; *c; c++) if (*c == '.') *c = ',';
    snprintf(t, sizeof t, "vor Schicht %d  ·  %s mm", PR.pause, z);
  } else if (PR.pause) snprintf(t, sizeof t, "vor Schicht %d", PR.pause);
  else snprintf(t, sizeof t, "keine");
  lv_obj_t *pb = button(pc, t, PR.pause ? B_GO : B_NORMAL, prep_pause_cb, NULL);
  lv_obj_set_size(pb, 220, 34);
  prep_refresh();
}

#include "ui_start.inc"

static void prep_frame(void) {
  PR.pruef = PR.bild = NULL;
  lv_obj_t *b = ov_open(6, "Druck vorbereiten", true);
  label(b, "Datei wird gelesen …", &kz_13, C_MATT);
  PR.start = button(OV.foot, el_prep ? "Übernehmen" : "Drucken", B_GO, prep_start_cb, NULL);
  lv_obj_set_flex_grow(PR.start, 2);
  enable(PR.start, false);
  if (el_prep) return;
  lv_obj_t *sp = button(OV.foot, "Später …", B_NORMAL, sp_open_cb, NULL);
  lv_obj_set_flex_grow(sp, 1);
  lv_obj_move_to_index(sp, 0);
}
static void prep_open(const char *path, const char *name) {
  if (!printer_ready()) {
    toast("Der Drucker ist gerade nicht bereit");
    return;
  }
  el_prep = el_prep_kommt;
  snprintf(PR.path, sizeof PR.path, "%s", path);
  snprintf(PR.name, sizeof PR.name, "%s", name);
  free(PR.ji);
  PR.ji = NULL;
  state_lock();
  PR.opt[0] = g_state.pref_bed_level;
  PR.opt[1] = g_state.pref_flow_calib;
  PR.opt[2] = g_state.pref_timelapse;
  state_unlock();
  PR.pause = 0;
  PR.pause_z = 0;
  PR.keep_map = false;
  prep_frame();
  data_want_jobinfo(path);
}
static void prep_back(void) {
  ly_pickmode = false;
  prep_frame();
  if (PR.ji) prep_build();
}
static void prep_pause_done(int layer, float z) {
  PR.pause = layer;
  PR.pause_z = z;
  prep_back();
  if (OV.body) lv_obj_scroll_to_y(OV.body, LV_COORD_MAX, LV_ANIM_OFF);
}

static void print_cb(lv_event_t *e) {
  (void)e;
  char name[96];
  snprintf(name, sizeof name, "%s", OV.title ? lv_label_get_text(OV.title) : act_path);
  prep_open(act_path, name);
}
static void refresh_files_later(lv_timer_t *t) {
  (void)t;
  data_want_files();
  data_want_history();
}
static void do_delete(void) {
  char enc[600], url[700];
  url_encode_path(act_path, enc, sizeof enc);
  snprintf(url, sizeof url, "/server/files/gcodes/%s", enc);
  mr_delete(url);
  ov_close(NULL);
  toast("Datei wird gelöscht …");
  lv_timer_t *t = lv_timer_create(refresh_files_later, 1500, NULL);
  lv_timer_set_repeat_count(t, 1);
}
static void delete_cb(lv_event_t *e) {
  (void)e;
  confirm("Datei löschen?", "Die Datei wird vom Drucker gelöscht. Das lässt sich nicht rückgängig machen.", "Löschen", B_RED, do_delete);
}

static void detail_head(lv_obj_t *b, const thumb_t *t, const char *icon, const char *l1, const char *l2, uint32_t c2) {
  lv_obj_t *r = row(b, 12);
  lv_obj_set_flex_align(r, LV_FLEX_ALIGN_START, LV_FLEX_ALIGN_CENTER, LV_FLEX_ALIGN_CENTER);
  thumb_box(r, t, 96, icon);
  lv_obj_t *c = col(r, 4);
  lv_obj_set_flex_grow(c, 1);
  lv_obj_set_height(c, LV_SIZE_CONTENT);
  lv_obj_t *a = label(c, l1, &kz_13, C_MATT);
  lv_obj_set_width(a, lv_pct(100));
  lv_label_set_long_mode(a, LV_LABEL_LONG_WRAP);
  if (l2 && *l2) {
    lv_obj_t *x = label(c, l2, &kz_15b, c2);
    lv_obj_set_width(x, lv_pct(100));
    lv_label_set_long_mode(x, LV_LABEL_LONG_WRAP);
  }
}

static void layers_file_cb(lv_event_t *e) {
  (void)e;
  ly_pickmode = false;
  layers_open(act_path);
}
static void file_detail_open(int i) {
  if (!SF || i >= SF->n) return;
  const file_t *f = &SF->items[i];
  snprintf(act_path, sizeof act_path, "%s", f->path);
  lv_obj_t *b = ov_open(2, f->name, true);
  OV.idx = i;
  char d[48], w[32], mod[32], lt[160];
  fmt_date(mod, sizeof mod, f->modified);
  detail_head(b, &f->thumb, ICON_FILE, f->path, f->materials[0] ? f->materials : "", C_TINTE);
  if (f->est_time > 0) fmt_dur(d, sizeof d, f->est_time);
  else snprintf(d, sizeof d, "unbekannt");
  kv(b, "Druckzeit (Slicer)", d);
  if (f->weight_g > 0) snprintf(w, sizeof w, "%.0f g", f->weight_g);
  else snprintf(w, sizeof w, "–");
  kv(b, "Filament", w);
  if (f->layer_h > 0) {
    snprintf(w, sizeof w, "%.2f mm", f->layer_h);
    kv(b, "Schichthöhe", w);
  }
  kv(b, "Hochgeladen", mod);
  loaded_text(lt, sizeof lt);
  kv(b, "Im Drucker", lt);
  lv_obj_t *x = button(OV.foot, ICON_TRASH, B_NORMAL, delete_cb, NULL);
  lv_obj_set_width(x, 56);
  lv_obj_set_style_text_font(lv_obj_get_child(x, 0), &kz_icons_14, 0);
  lv_obj_set_width(button(OV.foot, "Schichten", B_NORMAL, layers_file_cb, NULL), 110);
  lv_obj_t *p = button(OV.foot, "Drucken", B_GO, print_cb, NULL);
  lv_obj_set_flex_grow(p, 1);
  enable(p, printer_ready());
}
static void file_detail_cb(lv_event_t *e) { file_detail_open((int)(intptr_t)lv_event_get_user_data(e)); }

static const char *hist_status(const char *s, uint32_t *color) {
  *color = C_MATT;
  if (!strcmp(s, "completed")) { *color = C_GUT; return "fertig"; }
  if (!strcmp(s, "cancelled")) { *color = C_WARN; return "abgebrochen"; }
  if (!strcmp(s, "in_progress")) { *color = C_GUT; return "läuft"; }
  if (!strcmp(s, "klippy_shutdown") || !strcmp(s, "klippy_disconnect") || !strcmp(s, "server_exit") || !strcmp(s, "error")) { *color = C_FEHL; return "fehler"; }
  return s;
}

static void hist_detail_cb(lv_event_t *e) {
  int i = (int)(intptr_t)lv_event_get_user_data(e);
  if (!SH || i >= SH->n) return;
  const hist_job_t *h = &SH->items[i];
  snprintf(act_path, sizeof act_path, "%s", h->path);
  lv_obj_t *b = ov_open(3, h->name, h->exists);
  OV.idx = i;
  uint32_t sc;
  const char *st = hist_status(h->status, &sc);
  detail_head(b, &h->thumb, ICON_HISTORY, h->path, st, sc);
  char t[48];
  fmt_date(t, sizeof t, h->start);
  kv(b, "Gestartet", t);
  fmt_date(t, sizeof t, h->end);
  kv(b, "Beendet", t);
  fmt_dur(t, sizeof t, h->duration);
  kv(b, "Druckzeit", t);
  snprintf(t, sizeof t, "%.1f m", h->filament_mm / 1000.f);
  kv(b, "Filament", t);
  if (!h->exists) {
    lv_obj_t *n = label(b, "Die Datei liegt nicht mehr auf dem Drucker.", &kz_13, C_MATT);
    lv_obj_set_width(n, lv_pct(100));
    lv_label_set_long_mode(n, LV_LABEL_LONG_WRAP);
  } else {
    lv_obj_t *p = button(OV.foot, "Nochmal drucken", B_GO, print_cb, NULL);
    lv_obj_set_flex_grow(p, 1);
    enable(p, printer_ready());
  }
}

static void do_pd_start(void) {
  data_pd_start(act_id, true);
  ov_close(NULL);
  toast("Wird an PrintDock geschickt …");
}
static void pd_start_cb(lv_event_t *e) {
  (void)e;
  if (!printer_ready()) {
    toast("Der Drucker ist gerade nicht bereit");
    return;
  }
  platte_frei(do_pd_start, NULL);
}
static const char *pd_status_text(const pd_job_t *j, uint32_t *color) {
  *color = C_MATT;
  if (!strcmp(j->status, "printing")) { *color = C_GUT; return "druckt"; }
  if (!strcmp(j->status, "sending")) { *color = C_GUT; return "wird gesendet"; }
  if (j->wait[0]) { *color = C_WARN; return j->wait; }
  return j->mine ? "wartet, für diesen Drucker" : "wartet, passt auf diesen Drucker";
}
static void pd_detail_cb(lv_event_t *e) {
  int i = (int)(intptr_t)lv_event_get_user_data(e);
  if (!SP || i >= SP->njobs) return;
  const pd_job_t *j = &SP->jobs[i];
  snprintf(act_id, sizeof act_id, "%s", j->id);
  bool queued = !strcmp(j->status, "queued");
  lv_obj_t *b = ov_open(4, j->name, queued);
  OV.idx = i;
  uint32_t sc;
  const char *st = pd_status_text(j, &sc);
  detail_head(b, NULL, ICON_LIST, j->order[0] ? j->order : "Auftrag aus PrintDock", st, sc);
  char t[48], lt[160];
  if (j->est > 0) fmt_dur(t, sizeof t, j->est);
  else snprintf(t, sizeof t, "unbekannt");
  kv(b, "Druckzeit", t);
  kv(b, "Material", j->materials[0] ? j->materials : "–");
  loaded_text(lt, sizeof lt);
  kv(b, "Im Drucker", lt);
  if (queued) {
    lv_obj_t *p = button(OV.foot, "Starten", B_GO, pd_start_cb, NULL);
    lv_obj_set_flex_grow(p, 1);
    enable(p, printer_ready());
  }
}

static void jobs_rebuild(void) {
  if (!J.list) return;
  lv_obj_clean(J.list);
  for (int i = 0; i < 3; i++) {
    lv_obj_remove_style(J.tab[i], &st_btn_go, 0);
    if (i == J.tab_sel) lv_obj_add_style(J.tab[i], &st_btn_go, 0);
  }
  char sub[128], meta[96], d[32];
  if (J.tab_sel == 0) {
    if (!SF) {
      jobs_empty(ICON_FILE, J.loading[0] ? "Dateien werden geladen …" : "Noch keine Dateien", "Die G-Codes auf dem Drucker erscheinen hier – vom Slicer, aus Fluidd oder aus PrintDock.");
      return;
    }
    if (SF->error) {
      jobs_empty(ICON_WARN, "Dateiliste nicht abrufbar", "Moonraker antwortet nicht. Später mit dem Pfeil oben rechts neu laden.");
      return;
    }
    if (!SF->n) {
      jobs_empty(ICON_FILE, "Keine Dateien", "Auf dem Drucker liegen keine G-Codes.");
      return;
    }
    for (int i = 0; i < SF->n; i++) {
      const file_t *f = &SF->items[i];
      if (f->est_time > 0) fmt_dur(d, sizeof d, f->est_time);
      else snprintf(d, sizeof d, "– min");
      if (f->weight_g > 0) snprintf(sub, sizeof sub, "%s · %.0f g%s%s", d, f->weight_g, f->materials[0] ? " · " : "", f->materials);
      else snprintf(sub, sizeof sub, "%s%s%s", d, f->materials[0] ? " · " : "", f->materials);
      fmt_date(meta, sizeof meta, f->modified);
      list_item(J.list, &f->thumb, ICON_FILE, f->name, sub, meta, C_MATT, file_detail_cb, (void *)(intptr_t)i);
    }
  } else if (J.tab_sel == 1) {
    if (!SH) {
      jobs_empty(ICON_HISTORY, J.loading[1] ? "Verlauf wird geladen …" : "Noch kein Verlauf", "Die letzten Drucke mit Ergebnis, Dauer und Filament.");
      return;
    }
    if (SH->error || !SH->n) {
      jobs_empty(ICON_HISTORY, SH->error ? "Verlauf nicht abrufbar" : "Noch keine Drucke", SH->error ? "Moonraker hat keinen Verlauf geliefert (Komponente „history“)." : "Sobald gedruckt wurde, steht es hier.");
      return;
    }
    for (int i = 0; i < SH->n; i++) {
      const hist_job_t *h = &SH->items[i];
      uint32_t c;
      const char *st = hist_status(h->status, &c);
      fmt_dur(d, sizeof d, h->duration);
      snprintf(sub, sizeof sub, "%s · %.1f m Filament", d, h->filament_mm / 1000.f);
      char dt[32];
      fmt_date(dt, sizeof dt, h->start);
      snprintf(meta, sizeof meta, "%s · %s", st, dt);
      list_item(J.list, &h->thumb, ICON_HISTORY, h->name, sub, meta, c, hist_detail_cb, (void *)(intptr_t)i);
    }
  } else {
    if (!SP || !SP->paired) {
      jobs_empty(ICON_LIST, "Nicht mit PrintDock gekoppelt",
                 "In PrintDock den Drucker bearbeiten und „PrintDock Screen koppeln“ drücken. Danach erscheinen hier die nächsten Aufträge.");
      return;
    }
    if (!SP->online) {
      jobs_empty(ICON_WARN, "PrintDock nicht erreichbar", SP->err[0] ? SP->err : "Läuft PrintDock? Die Verbindung wird regelmäßig neu versucht.");
      return;
    }
    if (!SP->njobs) {
      jobs_empty(ICON_OK, "Keine offenen Aufträge", "In der Warteschlange von PrintDock wartet nichts für diesen Drucker.");
      return;
    }
    for (int i = 0; i < SP->njobs; i++) {
      const pd_job_t *j = &SP->jobs[i];
      uint32_t c;
      const char *st = pd_status_text(j, &c);
      if (j->est > 0) fmt_dur(d, sizeof d, j->est);
      else snprintf(d, sizeof d, "– min");
      snprintf(sub, sizeof sub, "%s%s%s%s%s", d, j->materials[0] ? " · " : "", j->materials, j->order[0] ? " · " : "", j->order);
      lv_obj_t *it = list_item(J.list, NULL, ICON_LIST, j->name, sub, st, c, pd_detail_cb, (void *)(intptr_t)i);
      // Farben der Materialien als Punkte im Bildfeld
      if (j->ncolors) {
        lv_obj_t *tb = lv_obj_get_child(it, 0);
        lv_obj_clean(tb);
        for (int k = 0; k < j->ncolors; k++) {
          lv_obj_t *dot = box(tb);
          lv_obj_set_size(dot, 20, 20);
          lv_obj_set_style_radius(dot, LV_RADIUS_CIRCLE, 0);
          lv_obj_set_style_bg_color(dot, C(j->colors[k]), 0);
          lv_obj_set_style_bg_opa(dot, LV_OPA_COVER, 0);
          lv_obj_set_style_border_color(dot, C(C_LINIE), 0);
          lv_obj_set_style_border_width(dot, 1, 0);
          lv_obj_set_pos(dot, 5 + (k % 2) * 22, 5 + (k / 2) * 22);
        }
      }
    }
  }
}

static void jobs_load(int tab) {
  if (tab == 0) data_want_files();
  else if (tab == 1) data_want_history();
  else data_want_pd();
  J.loading[tab] = true;
}
static void jobs_tab_cb(lv_event_t *e) {
  J.tab_sel = (int)(intptr_t)lv_event_get_user_data(e);
  if ((J.tab_sel == 0 && !SF) || (J.tab_sel == 1 && !SH)) jobs_load(J.tab_sel);
  jobs_rebuild();
  lv_obj_scroll_to_y(J.list, 0, LV_ANIM_OFF);
}
static void jobs_refresh_cb(lv_event_t *e) {
  (void)e;
  jobs_load(J.tab_sel);
  toast("Wird neu geladen …");
}

static void jobs_zeigen(int tab) { // von der Startseite aus
  J.tab_sel = tab;
  jobs_rebuild();
  ui_show(PAGE_JOBS);
}
static void el_open(lv_event_t *e);
static void page_jobs(lv_obj_t *p) {
  lv_obj_t *c = col(p, 8);
  lv_obj_set_size(c, lv_pct(100), lv_pct(100));
  lv_obj_t *tr = row(c, 6);
  for (int i = 0; i < 3; i++) {
    J.tab[i] = button(tr, job_tabs[i], B_NORMAL, jobs_tab_cb, (void *)(intptr_t)i);
    lv_obj_set_height(J.tab[i], 42);
    lv_obj_set_flex_grow(J.tab[i], 1);
  }
  lv_obj_t *en = button(tr, "Endless", B_NORMAL, el_open, NULL);
  lv_obj_set_size(en, 72, 42);
  J.refresh = button(tr, ICON_REFRESH, B_NORMAL, jobs_refresh_cb, NULL);
  lv_obj_set_size(J.refresh, 44, 42);
  lv_obj_set_style_text_font(lv_obj_get_child(J.refresh, 0), &kz_icons_14, 0);
  J.list = scroll_col(c, 6);
  lv_obj_set_flex_grow(J.list, 1);
  J.tab_sel = 0;
  jobs_rebuild();
}

// ---------------------------------------------------------------- Seite: Wartung (Kalibrieren und Wartung aus PrintDock)

enum { TAG_MESH = 201, TAG_MESH_PLATE = 202, TAG_SHAPER = 203, TAG_PA = 205, TAG_XY1 = 211, TAG_XY2 = 212, TAG_XY_PLATE = 213, TAG_SC1 = 221, TAG_SC2 = 222, TAG_SC3 = 223, TAG_VIB = 206, TAG_KOPF = 231, TAG_EL = 400 /* bis 449 */ };
static void el_antwort(const state_t *st);
static void kopf_fertig(const state_t *st); // Seite Steuern: Kopf geholt oder abgelegt
static struct {
  lv_obj_t *state_lbl, *quit_btn, *cal_btn[6], *cal_karte[6], *vib_btn, *pd_box, *alles_btn;
  int running; // laufender Ablauf (TAG_…), 0 = keiner
  const char *wait; // worauf der Ablauf beim Menschen wartet (Druckplatte), NULL = nichts
  uint32_t seen_seq;
} M;

enum { E_AUS, E_START, E_SCHRAUBEN, E_REINIGEN, E_AB, E_VERSATZ, E_AUF, E_BETT, E_RES, E_ERG_VERSATZ, E_ERG_RES, E_FEHLER, E_FERTIG };
static struct { // Einmessen (ui_einmessen.inc)
  lv_obj_t *root, *bild, *step, *gross, *klein, *bar, *kopfzeile, *stufe[4];
  bild_t *b;
  int bild_was, phase, k, kopf, pruef, dauer;
  uint32_t seit, pruef_seit, mesh_seit;
  bool kette, abbruch, noch, aus_uebersicht, wahl[4], geladen[PDS_TOOLS];
  int stand[4];
  char erg[4][48], f_titel[64], f_text[240];
  float res_x, res_y;
} EM = { .dauer = -1 };
static void em_tick(const state_t *st);
static void em_antwort(const state_t *st);
static void em_versatz_start(void);
static void em_res_start(void);
static void em_oeffnen(bool nur_versatz_bett);
static void em_zeigen(int phase);
static void em_abschluss(void);
static void em_schrauben_ende(bool gerade);
static void em_bett_ende(bool ok);
static void em_debug(int w);
static void em_ende(void);

static const char *machine_text(const char *ms, const char *ac) {
  if (M.wait) return M.wait;
  if (!strcmp(ac, "DETECT_PLATE")) return "Druckplatte wird geprüft …";
  if (!ms[0] || !strcmp(ms, "IDLE")) return "bereit";
  if (!strcmp(ms, "PRINTING")) return "druckt";
  if (!strcmp(ms, "BED_LEVELING")) return "Bett wird vermessen …";
  if (!strcmp(ms, "XYZ_OFFSET_CALIBRATE")) return strstr(ac, "CLEAN") ? "Düsen werden gereinigt …" : strstr(ac, "COOL") ? "Düse kühlt ab …" : "Düsenversatz wird kalibriert …";
  if (!strcmp(ms, "SCREWS_TILT_ADJUST")) return "Bettschrauben werden eingestellt …";
  if (!strcmp(ms, "SHAPER_CALIBRATE")) return "Resonanz wird gemessen …";
  if (!strcmp(ms, "FLOW_CALIBRATION")) return "Fluss wird kalibriert …";
  if (!strcmp(ms, "AUTO_LOAD") || !strcmp(ms, "MANUAL_LOAD")) return "Filament wird geladen …";
  if (!strcmp(ms, "AUTO_UNLOAD")) return "Filament wird entladen …";
  return ms;
}

static void do_mesh(void) {
  // erst prüfen, ob die Druckplatte liegt; das Vermessen folgt in cal_check
  M.wait = NULL;
  mr_gcode_tag(TAG_MESH_PLATE, "G28\nDETECT_BED_PLATE PRESENCE=1");
  M.running = TAG_MESH;
  toast("Druckplatte wird geprüft …");
}
static void mesh_abort(void) {
  M.wait = NULL;
  M.running = 0;
  toast("Bettvermessung abgebrochen");
  em_bett_ende(false);
}
static void mesh_run(void) {
  mr_gcode_tag(TAG_MESH, "AUTO_BED_MESH_CALIBRATE");
  toast("Bettvermessung läuft – das Bett heizt zuerst auf");
}
static void do_shaper(void) {
  mr_gcode_tag(TAG_SHAPER, "G28\nSHAPER_CALIBRATE");
  M.running = TAG_SHAPER;
  toast("Resonanzmessung läuft – das wird laut");
}
static void do_vib(void) {
  mr_gcode_tag(TAG_VIB, "STEPPER_RESONANCE_FACTORY_CALIBRATE");
  M.running = TAG_VIB;
  toast("Motorvibration wird gemessen …");
}
static void vib_cb(lv_event_t *e) {
  (void)e;
  state_lock();
  int v = g_state.vib;
  state_unlock();
  if (!printer_ready() || M.running) {
    toast("Der Drucker ist gerade nicht bereit");
    return;
  }
  mr_gcode("PHASE_STEPPING_AUTO_ENABLE ENABLE=%d", v != 2);
  toast(v == 2 ? "Vibrationsausgleich aus" : "Vibrationsausgleich an");
}
static int pa_tools; // wie viele Düsen gemessen werden
static void do_pa(void) {
  // je geladener Düse: Werkzeug wählen (ohne Bewegung), dann die eingebaute Fluss-/PA-Messung des U1
  char g[600] = "";
  pa_tools = 0;
  state_lock();
  for (int i = 0; i < PDS_TOOLS; i++) {
    const slot_t *sl = &g_state.slot[i];
    if (!sl->loaded || !sl->material[0]) continue;
    size_t l = strlen(g);
    snprintf(g + l, sizeof g - l, "T%d A0\nFLOW_CALIBRATE FORCE=1\n", i);
    pa_tools++;
  }
  state_unlock();
  if (!pa_tools) {
    notice("Pressure Advance", "Keine Düse hat Filament mit eingetragenem Material. Erst Filament laden und das Material am Slot setzen.");
    return;
  }
  size_t l = strlen(g);
  snprintf(g + l, sizeof g - l, "TURN_OFF_HEATERS");
  mr_gcode_tag(TAG_PA, "%s", g);
  M.running = TAG_PA;
  toast("Pressure Advance wird gemessen …");
}
static void xy_abort(void) {
  mr_gcode("EXTRUDER_OFFSET_ACTION_EXIT");
  M.wait = NULL;
  M.running = 0;
  toast("Kalibrierung abgebrochen");
}
#define SC_ABORT "/printer/auto_screws_tilt_adjust/abort_screws_adjust"
static void quit_do(void) {
  state_lock();
  bool sc = !strcmp(g_state.main_state, "SCREWS_TILT_ADJUST");
  state_unlock();
  if (!sc) {
    xy_abort();
    return;
  }
  mr_post_now(SC_ABORT);
  mr_gcode("AUTO_SCREWS_TILT_ADJUST_EXIT");
  toast("Kalibrierung wird beendet …");
}
// Kalibrierung hängt noch im U1, ohne dass wir sie führen (z. B. nach einem Neustart der Oberfläche)
static void quit_cb(lv_event_t *e) {
  (void)e;
  confirm("Kalibrierung beenden?", "Der U1 steckt noch in einer Kalibrierung. Beenden gibt den Drucker wieder frei, die alten Werte bleiben.", "Beenden", B_RED, quit_do);
}

// ---------------------------------------------------------------- Bettschrauben einstellen (geführt)
#define SC_NEXT "/printer/auto_screws_tilt_adjust/next_point_adjust"
static const char *sc_names[4] = { "vorne links", "vorne rechts", "hinten rechts", "hinten links" };
static struct {
  lv_obj_t *corner[4], *val[4], *head, *big, *dir, *hint, *next;
  int pending;           // fertiger Schritt (TAG_SC…), Ergebnis kommt mit der nächsten Abfrage
  uint32_t since, next_tick, fail_seen;
  bool abort;
} SC;
static bool sc_running(void) { return M.running >= TAG_SC1 && M.running <= TAG_SC3; }
static void sc_num(float v, char *out, int n) { // deutsches Komma
  snprintf(out, n, "%.2f", v);
  char *p = strchr(out, '.');
  if (p) *p = ',';
}
static void sc_end(void) { // Ablauf im U1 beenden
  mr_gcode("AUTO_SCREWS_TILT_ADJUST_EXIT");
  M.running = 0;
  M.wait = NULL;
  SC.pending = 0;
  if (OV.root && OV.kind == 10) ov_close(NULL);
}
static void sc_abort_do(void) {
  if (!sc_running()) return;
  SC.abort = true;
  if (M.wait) { // steht zwischen zwei Schritten
    sc_end();
    toast("Einstellen abgebrochen");
    em_schrauben_ende(false);
    return;
  }
  mr_post_now(SC_ABORT);
  toast("Wird abgebrochen …");
}
static void sc_abort_cb(lv_event_t *e) {
  (void)e;
  confirm("Einstellen abbrechen?", "Der U1 hört nach der laufenden Messung auf. Was du schon gedreht hast, bleibt so.", "Abbrechen", B_RED, sc_abort_do);
}
static void sc_next_cb(lv_event_t *e) {
  (void)e;
  SC.next_tick = lv_tick_get();
  enable(SC.next, false);
  mr_post_now(SC_NEXT);
}
static void sc_show(const state_t *st) {
  if (!(OV.root && OV.kind == 10)) return;
  const char *p = st->screws.step;
  bool wait = !strcmp(p, "adjust_wait_manual") && st->screws.has_need && M.running == TAG_SC3;
  int cur = st->screws.point - 1;
  bool have = M.running == TAG_SC3 && st->screws.has_target; // vorher stünden hier Werte vom letzten Mal
  char b[160], v[16];
  for (int i = 0; i < 4; i++) {
    float d = st->screws.base[i] - st->screws.target;
    bool ok = have && st->screws.has_base[i] && fabsf(d) <= st->screws.tol;
    if (have && st->screws.has_base[i]) {
      sc_num(d, v, sizeof v);
      snprintf(b, sizeof b, "%s%s", d > 0 ? "+" : "", v);
    } else snprintf(b, sizeof b, "–");
    lv_label_set_text(SC.val[i], b);
    lv_obj_set_style_text_color(SC.val[i], C(ok ? C_GUT : C_TINTE), 0);
    bool act = cur == i && (wait || !strcmp(p, "adjust_probe_refpoint"));
    lv_obj_set_style_border_color(SC.corner[i], C(act ? C_AKZENT : C_LINIE), 0);
    lv_obj_set_style_border_width(SC.corner[i], act ? 3 : 0, 0);
  }
  if (wait && cur >= 0 && cur < 4) {
    float n = st->screws.need;
    bool ok = fabsf(n) <= st->screws.tol;
    snprintf(b, sizeof b, "Schraube %s", sc_names[cur]);
    lv_label_set_text(SC.head, b);
    if (ok) {
      lv_label_set_text(SC.big, "passt");
      lv_label_set_text(SC.dir, "Weiter zur nächsten Schraube");
    } else {
      sc_num(fabsf(n), v, sizeof v);
      snprintf(b, sizeof b, "%s mm", v);
      lv_label_set_text(SC.big, b);
      lv_label_set_text(SC.dir, n > 0 ? "Ecke zu tief: im Uhrzeigersinn drehen" : "Ecke zu hoch: gegen den Uhrzeigersinn drehen");
    }
    lv_obj_set_style_text_color(SC.big, C(ok ? C_GUT : C_FEHL), 0);
    lv_label_set_text(SC.hint, "Langsam drehen, der U1 misst laufend nach. Wird die Zahl größer, andersherum drehen.");
  } else {
    const char *h = "Bett wird gemessen …", *t = "Alle vier Ecken werden angetastet.";
    if (M.wait) h = "Druckplatte fehlt", t = "Platte auflegen, dann geht es weiter.";
    else if (M.running == TAG_SC1) h = "Referenzfahrt …", t = "Der U1 fährt die Achsen an.";
    else if (!strcmp(p, "adjust_plate_detecting")) h = "Druckplatte wird geprüft …", t = "";
    else if (!strcmp(p, "adjust_verify")) h = "Wird nachgemessen …", t = "Passt eine Ecke noch nicht, kommt eine weitere Runde.";
    lv_label_set_text(SC.head, h);
    lv_label_set_text(SC.big, "");
    lv_label_set_text(SC.dir, t);
    lv_label_set_text(SC.hint, "Nicht drehen und nicht ins Bett fassen, solange gemessen wird.");
  }
  btn_text(SC.next, cur == 0 && wait ? "Fertig, nachmessen" : "Nächste Schraube"); // vorne links ist die letzte
  enable(SC.next, wait && !SC.abort && (!SC.next_tick || lv_tick_elaps(SC.next_tick) > 2500));
}
static void screws_open(void) {
  lv_obj_t *b = ov_open(10, "Bettschrauben einstellen", true);
  memset(SC.corner, 0, sizeof SC.corner);
  lv_obj_set_flex_flow(b, LV_FLEX_FLOW_ROW);
  lv_obj_remove_flag(b, LV_OBJ_FLAG_SCROLLABLE);
  lv_obj_set_style_pad_column(b, 14, 0);
  lv_obj_t *map = box(b); // Draufsicht: unten ist vorne
  lv_obj_set_size(map, 176, 176);
  static const lv_align_t al[4] = { LV_ALIGN_BOTTOM_LEFT, LV_ALIGN_BOTTOM_RIGHT, LV_ALIGN_TOP_RIGHT, LV_ALIGN_TOP_LEFT };
  for (int i = 0; i < 4; i++) {
    lv_obj_t *c = card(map);
    lv_obj_set_size(c, 84, 78);
    lv_obj_align(c, al[i], 0, 0);
    lv_obj_set_style_pad_all(c, 2, 0);
    lv_obj_set_flex_flow(c, LV_FLEX_FLOW_COLUMN);
    lv_obj_set_flex_align(c, LV_FLEX_ALIGN_CENTER, LV_FLEX_ALIGN_CENTER, LV_FLEX_ALIGN_CENTER);
    lv_obj_set_style_pad_row(c, 4, 0);
    label(c, sc_names[i], &kz_12, C_MATT);
    SC.val[i] = label(c, "–", &kz_15b, C_TINTE);
    SC.corner[i] = c;
  }
  lv_obj_t *t = col(b, 6);
  lv_obj_set_flex_grow(t, 1);
  lv_obj_set_height(t, LV_SIZE_CONTENT);
  SC.head = label(t, "", &kz_18b, C_TINTE);
  SC.big = label(t, "", &kz_30b, C_FEHL);
  SC.dir = label(t, "", &kz_13b, C_TINTE);
  SC.hint = label(t, "", &kz_13, C_MATT);
  lv_obj_t *w[4] = { SC.head, SC.big, SC.dir, SC.hint };
  for (int i = 0; i < 4; i++) {
    lv_obj_set_width(w[i], lv_pct(100));
    lv_label_set_long_mode(w[i], LV_LABEL_LONG_WRAP);
  }
  lv_obj_set_flex_grow(button(OV.foot, "Abbrechen", B_NORMAL, sc_abort_cb, NULL), 1);
  SC.next = button(OV.foot, "Nächste Schraube", B_GO, sc_next_cb, NULL);
  lv_obj_set_flex_grow(SC.next, 1);
  state_t st;
  state_lock();
  memcpy(&st, &g_state, sizeof st);
  state_unlock();
  sc_show(&st);
}
static void sc_measure(void) {
  M.wait = NULL;
  M.running = TAG_SC2;
  mr_gcode_tag(TAG_SC2, "AUTO_SCREWS_TILT_ADJUST_DETECT_PLATE\nAUTO_SCREWS_TILT_ADJUST_PROBE_REFERENCE_POINTS");
}
static void do_screws(void) {
  memset(&SC, 0, sizeof SC);
  state_lock();
  SC.fail_seen = g_state.now_fail;
  state_unlock();
  M.running = TAG_SC1;
  mr_gcode_tag(TAG_SC1, "AUTO_SCREWS_TILT_ADJUST_ENTRY\nAUTO_SCREWS_TILT_ADJUST_HOMING");
  screws_open();
}
// Ein Schritt ist fertig. Abgebrochen/passt schon steht nur im Status, deshalb kurz auf die nächste Abfrage warten
static void sc_done(const state_t *st) {
  if (st->done_ok) {
    SC.pending = st->done_tag;
    SC.since = lv_tick_get();
    return;
  }
  if (st->done_tag == TAG_SC2 && !SC.abort && strstr(st->done_msg, "plate")) {
    M.wait = "wartet: Druckplatte auflegen";
    confirm_ex("Druckplatte auflegen", "Zum Einstellen muss die Druckplatte drauf sein, der U1 erkennt aber keine. Platte sauber und leer auflegen, dann „Weiter“.", "Weiter", B_GO, sc_measure, "Abbrechen", sc_abort_do);
    return;
  }
  char t[240];
  snprintf(t, sizeof t, "Fehlgeschlagen: %s", st->done_msg[0] ? st->done_msg : "unbekannter Fehler");
  sc_end();
  notice("Bettschrauben", t);
  em_schrauben_ende(false);
}
static void sc_tick(const state_t *st) {
  if (!sc_running()) return;
  if (st->now_fail != SC.fail_seen) {
    SC.fail_seen = st->now_fail;
    SC.abort = false;
    toast("Der U1 hat das nicht angenommen, bitte nochmal tippen");
  }
  if (SC.pending && lv_tick_elaps(SC.since) > 2500) {
    int tag = SC.pending;
    SC.pending = 0;
    if (SC.abort || !strcmp(st->screws.step, "adjust_aborted")) {
      sc_end();
      toast("Einstellen abgebrochen");
      em_schrauben_ende(false);
    } else if (tag == TAG_SC1) sc_measure();
    else if (!strcmp(st->screws.step, "adjust_complete")) {
      sc_end();
      if (EM.kette) em_schrauben_ende(true);
      else confirm_ex("Bett ist gerade", tag == TAG_SC2 ? "Alle vier Ecken passen schon, du musst nichts drehen. Bett gleich vermessen?" : "Alle vier Ecken passen. Jetzt am besten das Bett neu vermessen, die alte Höhenkarte stimmt nicht mehr.", "Bett vermessen", B_GO, do_mesh,
                 "Fertig", NULL);
    } else if (tag == TAG_SC2) {
      M.running = TAG_SC3;
      mr_gcode_tag(TAG_SC3, "AUTO_SCREWS_TILT_ADJUST_MANUAL_TUNING");
    } else {
      sc_end();
      notice("Bettschrauben", "Der U1 hat das Einstellen beendet, ohne ein Ergebnis zu melden. Bitte nochmal starten.");
      em_schrauben_ende(false);
    }
  }
  sc_show(st);
}

static void em_alles_cb(lv_event_t *e);
static void cal_cb(lv_event_t *e) { cal_ask((int)(intptr_t)lv_event_get_user_data(e)); }
static void cal_ask(int k) {
  if (!printer_ready()) {
    toast("Der Drucker ist gerade nicht bereit");
    return;
  }
  if (k == 4 && sc_running()) {
    screws_open();
    return;
  }
  if (M.running || EM.kette) {
    if (EM.phase != E_AUS && EM.phase != E_SCHRAUBEN && EM.phase != E_BETT) em_zeigen(EM.phase); // ausgeblendet: wieder zeigen
    else toast("Es läuft schon eine Kalibrierung");
    return;
  }
  if (k == 4)
    confirm("Bettschrauben einstellen?", "Druckplatte auflegen, sie muss sauber und leer sein, die Düse ohne Filamentreste. Der U1 misst die vier Ecken und führt dich dann von Schraube zu Schraube. Der Kopf bewegt sich dabei.", "Starten", B_GO, do_screws);
  else if (k == 5)
    confirm("Motorvibration messen?", "Der U1 misst, wie die Motoren schwingen, und gleicht es danach beim Drucken aus. Das macht glattere Wände. Die Platte muss leer sein, der Kopf bewegt sich viel. Danach ist der Ausgleich eingeschaltet.", "Starten", B_GO, do_vib);
  else if (k == 0)
    confirm("Bett vermessen?", "Druckplatte auflegen, sie muss sauber und leer sein. Das Bett heizt auf 55 °C, wartet zwei Minuten und wird dann abgetastet. Dauer etwa 10 Minuten.", "Starten", B_GO, do_mesh);
  else if (k == 1)
    confirm("Düsenversatz kalibrieren?", "Zuerst werden alle geladenen Düsen geheizt und gereinigt (Druckplatte bleibt drauf). Danach bittet der Drucker, die Platte abzunehmen, und vermisst die vier Düsen. Dauer etwa 15–20 Minuten.", "Starten", B_GO, em_versatz_start);
  else if (k == 3)
    confirm("Pressure Advance messen?", "Für jede Düse mit geladenem Filament misst der U1 den Druckausgleich (Pressure Advance) und speichert ihn zum Material. Die Düsen heizen dafür auf. Etwa 3–5 Minuten pro Düse.", "Starten", B_GO, do_pa);
  else
    confirm("Resonanz messen?", "Der Druckkopf schwingt in X und Y, das ist laut. Die Werte werden danach gespeichert. Dauer etwa 5 Minuten.", "Starten", B_GO, em_res_start);
}

// Ergebnis eines markierten Befehls auswerten (läuft in ui_update)
static void cal_check(const state_t *st) {
  if (st->done_seq == M.seen_seq) return;
  M.seen_seq = st->done_seq;
  if (st->done_tag == 301 /* TAG_PRINT */ && !st->done_ok) mr_gcode("SET_PAUSE_AT_LAYER ENABLE=0 LAYER=0");
  if (st->done_tag >= TAG_EL && st->done_tag < TAG_EL + 50) {
    el_antwort(st);
    return;
  }
  char t[240];
  switch (st->done_tag) {
    case TAG_KOPF: kopf_fertig(st); return;
    case TAG_XY1:
    case TAG_XY2:
    case TAG_XY_PLATE:
    case TAG_SHAPER: em_antwort(st); return;
    case TAG_SC1:
    case TAG_SC2:
    case TAG_SC3: sc_done(st); return;
    case TAG_MESH_PLATE:
      if (st->done_ok) mesh_run();
      else if (strstr(st->done_msg, "plate")) {
        M.wait = "wartet: Druckplatte auflegen";
        confirm_ex("Druckplatte auflegen", "Zum Bettvermessen muss die Druckplatte drauf sein, der U1 erkennt aber keine. Platte sauber und leer auflegen, dann „Weiter“.", "Weiter", B_GO, do_mesh, "Abbrechen", mesh_abort);
      } else {
        M.running = 0;
        snprintf(t, sizeof t, "Fehlgeschlagen: %s", st->done_msg[0] ? st->done_msg : "unbekannter Fehler");
        notice("Bett vermessen", t);
        em_bett_ende(false);
      }
      return;
    case 301: // Druckstart (Druck vorbereiten)
      if (!st->done_ok) {
        snprintf(t, sizeof t, "Der U1 hat den Druck nicht gestartet: %s", st->done_msg[0] ? st->done_msg : "unbekannter Fehler");
        notice("Druck nicht gestartet", t);
      }
      return;
    case TAG_PA:
      M.running = 0;
      if (st->done_ok) {
        snprintf(t, sizeof t, "Fertig – %d %s gemessen, die Werte sind gespeichert.", pa_tools, pa_tools == 1 ? "Düse" : "Düsen");
        notice("Pressure Advance", t);
      } else {
        snprintf(t, sizeof t, "Fehlgeschlagen: %s", st->done_msg[0] ? st->done_msg : "unbekannter Fehler");
        notice("Pressure Advance", t);
      }
      return;
    case TAG_VIB:
    case TAG_MESH:
      M.running = 0;
      if (st->done_tag == TAG_MESH && EM.phase == E_BETT) {
        if (st->done_ok) em_bett_ende(true);
        else {
          snprintf(t, sizeof t, "Fehlgeschlagen: %s", st->done_msg[0] ? st->done_msg : "unbekannter Fehler");
          notice("Bett vermessen", t);
          em_bett_ende(false);
        }
        return;
      }
      if (st->done_ok && st->done_tag == TAG_MESH && !dlg) {
        toast("Bett vermessen, die Werte sind gespeichert");
        mesh_open(NULL);
      } else if (st->done_ok) notice(st->done_tag == TAG_MESH ? "Bett vermessen" : "Motorvibration", "Fertig, die Werte sind gespeichert.");
      else {
        snprintf(t, sizeof t, "Fehlgeschlagen: %s", st->done_msg[0] ? st->done_msg : "unbekannter Fehler");
        notice(st->done_tag == TAG_MESH ? "Bett vermessen" : "Motorvibration", t);
      }
      return;
    default: return;
  }
}

static char act_task[48];
static void do_task_done(void) {
  data_pd_maint_done(act_task);
  toast("Wird an PrintDock geschickt …");
}
static void task_cb(lv_event_t *e) {
  int i = (int)(intptr_t)lv_event_get_user_data(e);
  if (!SP || i >= SP->ntasks) return;
  snprintf(act_task, sizeof act_task, "%s", SP->tasks[i].id);
  char t[200];
  snprintf(t, sizeof t, "„%s“ als erledigt abhaken? PrintDock setzt den Zähler zurück.", SP->tasks[i].title);
  confirm("Wartung erledigt?", t, "Erledigt", B_GO, do_task_done);
}

static void maint_pd_rebuild(void) {
  if (!M.pd_box) return;
  lv_obj_clean(M.pd_box);
  if (!SP || !SP->paired) {
    lv_obj_t *t = label(M.pd_box, "Wartungspläne kommen aus PrintDock – dafür den Drucker in PrintDock koppeln („PrintDock Screen koppeln“).", &kz_13, C_MATT);
    lv_obj_set_width(t, lv_pct(100));
    lv_label_set_long_mode(t, LV_LABEL_LONG_WRAP);
    return;
  }
  if (!SP->online) {
    label(M.pd_box, "PrintDock gerade nicht erreichbar.", &kz_13, C_MATT);
    return;
  }
  if (!SP->ntasks) {
    label(M.pd_box, "Für diesen Drucker ist in PrintDock keine Wartung angelegt.", &kz_13, C_MATT);
    return;
  }
  for (int i = 0; i < SP->ntasks; i++) {
    const pd_task_t *t = &SP->tasks[i];
    lv_obj_t *c = card(M.pd_box);
    lv_obj_set_size(c, lv_pct(100), 50);
    lv_obj_set_style_pad_hor(c, 10, 0);
    lv_obj_set_flex_flow(c, LV_FLEX_FLOW_ROW);
    lv_obj_set_flex_align(c, LV_FLEX_ALIGN_START, LV_FLEX_ALIGN_CENTER, LV_FLEX_ALIGN_CENTER);
    lv_obj_set_style_pad_column(c, 8, 0);
    uint32_t col_ = !strcmp(t->state, "due") ? C_FEHL : !strcmp(t->state, "soon") ? C_WARN : C_GUT;
    lv_obj_t *dot = box(c);
    lv_obj_set_size(dot, 10, 10);
    lv_obj_set_style_radius(dot, LV_RADIUS_CIRCLE, 0);
    lv_obj_set_style_bg_color(dot, C(col_), 0);
    lv_obj_set_style_bg_opa(dot, LV_OPA_COVER, 0);
    lv_obj_t *tc = col(c, 0);
    lv_obj_set_flex_grow(tc, 1);
    lv_obj_set_height(tc, LV_SIZE_CONTENT);
    lv_obj_t *n = label(tc, t->title, &kz_13b, C_TINTE);
    lv_obj_set_width(n, lv_pct(100));
    lv_label_set_long_mode(n, LV_LABEL_LONG_DOT);
    char s[64];
    if (!strcmp(t->state, "due")) snprintf(s, sizeof s, "fällig (%d %%)", t->ratio);
    else snprintf(s, sizeof s, "noch %.0f %s", t->remaining, t->unit);
    label(tc, s, &kz_12, col_);
    lv_obj_t *b = button(c, "Erledigt", !strcmp(t->state, "ok") ? B_NORMAL : B_GO, task_cb, (void *)(intptr_t)i);
    lv_obj_set_size(b, 84, 34);
  }
}

// ---------------------------------------------------------------- Höhenkarte des Betts
static struct {
  lv_obj_t *map, *cv, *msg, *side;
  bool busy;
} BM;
static void bm_start_cb(lv_event_t *e) {
  int k = (int)(intptr_t)lv_event_get_user_data(e);
  ov_close(NULL);
  cal_ask(k);
}
static void bm_fill(const mesh_t *m) {
  if (!m->ok) {
    lv_label_set_text(BM.msg, m->err);
    return;
  }
  show(BM.msg, false);
  mesh_draw(m, canvas_px, GV_PX);
  lv_obj_invalidate(BM.cv);
  bool nums = m->nx <= 7 && m->ny <= 7;
  char b[160];
  for (int y = 0; y < m->ny; y++)
    for (int x = 0; x < m->nx; x++) {
      float fx = (float)x / (m->nx - 1), fy = 1 - (float)y / (m->ny - 1), z = m->z[y][x];
      if (!nums) continue;
      uint32_t c = mesh_color(m, z);
      bool dark = ((c >> 16 & 255) * 54 + (c >> 8 & 255) * 183 + (c & 255) * 19) >> 8 < 140;
      snprintf(b, sizeof b, "%+.2f", z);
      if (b[2] == '.') b[2] = ',';
      lv_obj_t *l = label(BM.map, b, &kz_12, dark ? 0xFFFFFF : C_TINTE);
      lv_obj_set_width(l, 34);
      lv_obj_set_style_text_align(l, LV_TEXT_ALIGN_CENTER, 0);
      lv_obj_set_pos(l, 2 + (int)(fx * (GV_PX - 38)), 4 + (int)(fy * (GV_PX - 21)));
    }
  float d = m->hi - m->lo;
  lv_obj_t *r = row(BM.side, 6);
  lv_obj_set_flex_align(r, LV_FLEX_ALIGN_START, LV_FLEX_ALIGN_END, LV_FLEX_ALIGN_END);
  snprintf(b, sizeof b, "%.2f", d);
  if (b[1] == '.') b[1] = ',';
  label(r, b, &kz_30b, C_TINTE);
  lv_obj_set_style_pad_bottom(label(r, "mm Unterschied", &kz_13, C_MATT), 5, 0);
  const struct { const char *t; float v; } kvs[2] = { { "Höchster Punkt", m->hi }, { "Tiefster Punkt", m->lo } };
  for (int i = 0; i < 2; i++) {
    lv_obj_t *k = row(BM.side, 6);
    lv_obj_set_flex_align(k, LV_FLEX_ALIGN_START, LV_FLEX_ALIGN_CENTER, LV_FLEX_ALIGN_CENTER);
    lv_obj_t *sq = box(k);
    lv_obj_set_size(sq, 14, 14);
    lv_obj_set_style_radius(sq, 4, 0);
    lv_obj_set_style_bg_opa(sq, LV_OPA_COVER, 0);
    lv_obj_set_style_bg_color(sq, C(mesh_color(m, kvs[i].v)), 0);
    lv_obj_set_flex_grow(label(k, kvs[i].t, &kz_13, C_MATT), 1);
    snprintf(b, sizeof b, "%+.2f", kvs[i].v);
    if (b[2] == '.') b[2] = ',';
    label(k, b, &kz_13b, C_TINTE);
  }
  // Schräglage (Ecken) von Wölbung unterscheiden: nur gegen Schräglage helfen die Schrauben
  float c[4] = { m->z[0][0], m->z[0][m->nx - 1], m->z[m->ny - 1][m->nx - 1], m->z[m->ny - 1][0] }, lo = c[0], hi = c[0];
  for (int i = 1; i < 4; i++) lo = c[i] < lo ? c[i] : lo, hi = c[i] > hi ? c[i] : hi;
  lv_obj_t *t = label(BM.side, d <= 0.25f ? "Das Bett ist schön eben." : hi - lo > 0.25f ? "Die Ecken sind ungleich hoch. Bettschrauben einstellen lohnt sich."
                                                                      : "Die Ecken passen, das Bett ist etwas gewölbt. Das gleicht der U1 beim Drucken aus.", &kz_13, C_TINTE);
  lv_obj_set_width(t, lv_pct(100));
  lv_label_set_long_mode(t, LV_LABEL_LONG_WRAP);
  lv_obj_set_style_pad_ver(t, 4, 0);
}
static void bm_tick(lv_timer_t *tm) {
  static mesh_t m;
  bool open = OV.root && OV.kind == 13;
  if (mesh_take(&m) && open) bm_fill(&m);
  else if (open) return;
  BM.busy = false;
  lv_timer_delete(tm);
}
static void mesh_open(lv_event_t *e) {
  (void)e;
  lv_obj_t *b = ov_open(13, "Bettkarte", false);
  lv_obj_remove_flag(b, LV_OBJ_FLAG_SCROLLABLE);
  lv_obj_set_flex_flow(b, LV_FLEX_FLOW_ROW);
  lv_obj_set_style_pad_column(b, 14, 0);
  BM.map = card(b);
  lv_obj_set_size(BM.map, GV_PX + 2, GV_PX + 2);
  BM.cv = canvas_new(BM.map);
  BM.msg = label(BM.map, "Wird geladen …", &kz_13, C_MATT);
  lv_obj_set_width(BM.msg, 210);
  lv_label_set_long_mode(BM.msg, LV_LABEL_LONG_WRAP);
  lv_obj_set_style_text_align(BM.msg, LV_TEXT_ALIGN_CENTER, 0);
  lv_obj_center(BM.msg);
  lv_obj_t *c = col(b, 6);
  lv_obj_set_flex_grow(c, 1);
  lv_obj_set_height(c, GV_PX + 2);
  BM.side = col(c, 6);
  lv_obj_set_size(BM.side, lv_pct(100), LV_SIZE_CONTENT);
  lv_obj_set_flex_grow(box(c), 1);
  state_lock();
  bool ok = g_state.klippy == KLIPPY_READY && g_state.job != JOB_PRINTING && g_state.job != JOB_PAUSED && !M.running;
  state_unlock();
  static const char *const bt[2] = { "Schrauben einstellen", "Neu vermessen" };
  static const int kk[2] = { 4, 0 };
  for (int i = 0; i < 2; i++) {
    lv_obj_t *k = button(c, bt[i], B_NORMAL, bm_start_cb, (void *)(intptr_t)kk[i]);
    lv_obj_set_size(k, lv_pct(100), 36);
    enable(k, ok);
  }
  if (!BM.cv) return;
  mesh_want();
  if (!BM.busy) lv_timer_create(bm_tick, 100, NULL);
  BM.busy = true;
}

#include "ui_wartung.inc"
#include "ui_einmessen.inc"

static void em_alles_cb(lv_event_t *e) {
  (void)e;
  em_oeffnen(false);
}

static void page_maint(lv_obj_t *p) {
  lv_obj_t *c = scroll_col(p, 6);
  lv_obj_set_height(c, lv_pct(100));
  lv_obj_t *sc = card(c);
  lv_obj_set_size(sc, lv_pct(100), 36);
  lv_obj_set_style_pad_hor(sc, 10, 0);
  lv_obj_set_flex_flow(sc, LV_FLEX_FLOW_ROW);
  lv_obj_set_flex_align(sc, LV_FLEX_ALIGN_SPACE_BETWEEN, LV_FLEX_ALIGN_CENTER, LV_FLEX_ALIGN_CENTER);
  label(sc, "Drucker", &kz_13, C_TINTE);
  M.state_lbl = label(sc, "", &kz_12, C_AKZENT);
  M.quit_btn = button(sc, "Beenden", B_RED, quit_cb, NULL);
  lv_obj_set_size(M.quit_btn, 84, 28);
  show(M.quit_btn, false);
  lv_obj_t *wr = row(c, 6);
  lv_obj_set_flex_grow(button(wr, "Köpfe", B_NORMAL, koepfe_open, NULL), 1);
  lv_obj_set_flex_grow(button(wr, "Anleitungen", B_NORMAL, anleitungen_open, NULL), 1);
  lv_obj_set_flex_grow(button(wr, "Was ist los?", B_NORMAL, hilfe_liste, NULL), 1);
  overline(c, "Kalibrieren");
  M.alles_btn = button(c, "Alles einmessen", B_GO, em_alles_cb, NULL);
  lv_obj_set_width(M.alles_btn, lv_pct(100));
  static const char *titles[6] = { "Bett vermessen", "Düsenversatz (XY)", "Resonanz (Input Shaping)", "Pressure Advance (Fluss)", "Bettschrauben einstellen", "Motorvibration ausgleichen" };
  static const char *texts[6] = { "Höhenkarte der Druckplatte · ca. 10 min", "Vier Düsen zueinander ausrichten · ca. 20 min", "Schwingungen messen und ausgleichen · ca. 5 min",
                                  "Druckausgleich je geladener Düse · ca. 4 min/Düse", "Geführt, Ecke für Ecke · vor dem Vermessen", "Glattere Wände, ab Firmware 2.2.0" };
  static const int order[6] = { 4, 0, 1, 2, 5, 3 }; // erst Schrauben, dann vermessen
  for (int n = 0; n < 6; n++) {
    int i = order[n];
    lv_obj_t *k = card(c);
    M.cal_karte[i] = k;
    lv_obj_set_size(k, lv_pct(100), 58);
    lv_obj_set_style_pad_left(k, 10, 0);
    lv_obj_set_style_pad_right(k, 7, 0);
    lv_obj_set_flex_flow(k, LV_FLEX_FLOW_ROW);
    lv_obj_set_flex_align(k, LV_FLEX_ALIGN_START, LV_FLEX_ALIGN_CENTER, LV_FLEX_ALIGN_CENTER);
    lv_obj_t *tc = col(k, 0);
    lv_obj_set_flex_grow(tc, 1);
    lv_obj_set_height(tc, LV_SIZE_CONTENT);
    label(tc, titles[i], &kz_13b, C_TINTE);
    label(tc, texts[i], &kz_13, C_MATT);
    if (i == 0) {
      lv_obj_t *mb = button(k, "Karte", B_NORMAL, mesh_open, NULL);
      lv_obj_set_size(mb, 62, 44);
      lv_obj_set_style_margin_right(mb, 6, 0);
    }
    if (i == 5) {
      M.vib_btn = button(k, "Aus", B_NORMAL, vib_cb, NULL);
      lv_obj_set_size(M.vib_btn, 62, 44);
      lv_obj_set_style_margin_right(M.vib_btn, 6, 0);
    }
    M.cal_btn[i] = button(k, "Starten", B_NORMAL, cal_cb, (void *)(intptr_t)i);
    lv_obj_set_size(M.cal_btn[i], 84, 44);
  }
  overline(c, "Wartung aus PrintDock");
  M.pd_box = col(c, 6);
  lv_obj_set_size(M.pd_box, lv_pct(100), LV_SIZE_CONTENT);
  maint_pd_rebuild();
}

static void update_maint(const state_t *st) {
  lv_label_set_text(M.state_lbl, machine_text(st->main_state, st->action_code));
  bool ok = st->klippy == KLIPPY_READY && st->job != JOB_PRINTING && st->job != JOB_PAUSED && !M.running;
  show(M.cal_karte[5], st->vib >= 0);
  show(M.vib_btn, st->vib >= 1);
  btn_text(M.vib_btn, st->vib == 2 ? "Ist an" : "Ist aus");
  for (int i = 0; i < 6; i++) enable(M.cal_btn[i], ok || (i == 4 && sc_running()) || ((i == 1 || i == 2) && (EM.phase == E_REINIGEN || EM.phase == E_VERSATZ || EM.phase == E_RES)));
  btn_text(M.cal_btn[1], EM.phase == E_REINIGEN || EM.phase == E_VERSATZ ? "Ansehen" : "Starten");
  btn_text(M.cal_btn[2], EM.phase == E_RES ? "Ansehen" : "Starten");
  enable(M.alles_btn, ok || EM.kette);
  btn_text(M.cal_btn[4], sc_running() ? "Ansehen" : "Starten");
  show(M.quit_btn, !M.running && (!strcmp(st->main_state, "XYZ_OFFSET_CALIBRATE") || !strcmp(st->main_state, "SCREWS_TILT_ADJUST")));
}

// ---------------------------------------------------------------- Seite: Steuerung

#include "ui_steuern.inc"

// ---------------------------------------------------------------- Seite: Einstellungen

static struct {
  lv_obj_t *mr_val, *slider, *sleep_btn, *mode_btn, *night_btn, *leise_btn, *pd_val, *info_val[4], *sys_btn[2], *upd_row, *upd_val;
  lv_obj_t *pref_sw[5], *sen_btn;
  lv_obj_t *fix_val;
  lv_obj_t *ai_box, *ai_sw[4], *ai_sen[3]; // Schalter 0 = gesamt, 1–3 wie state.ai
  uint32_t pref_touched, ai_touched;
} E;

// KI-Überwachung per Kamera (DEFECT_DETECTION_CONFIG)
static const char *ai_names[4] = { "Kamera überwacht den Druck", "Spaghetti", "Platte nicht leer", "Kopf verklebt" };
static const char *ai_keys[3] = { "NOODLE", "CLEAN_BED", "WRAPHEAD" };
static const char *ai_sen_text(const char *s) { return !strcmp(s, "high") ? "empfindlich" : !strcmp(s, "medium") ? "mittel" : "vorsichtig"; }
static void ai_cb(lv_event_t *e) {
  int k = (int)(intptr_t)lv_event_get_user_data(e);
  int v = lv_obj_has_state(lv_event_get_target(e), LV_STATE_CHECKED) ? 1 : 0;
  E.ai_touched = lv_tick_get();
  if (k == 0) mr_gcode("DEFECT_DETECTION_CONFIG MAIN_ENABLE=%d", v);
  else mr_gcode("DEFECT_DETECTION_CONFIG %s_ENABLE=%d", ai_keys[k - 1], v);
}
static void ai_sen_cb(lv_event_t *e) {
  int k = (int)(intptr_t)lv_event_get_user_data(e);
  state_lock();
  // Spaghetti und Platte kennen im U1 nur zwei Stufen
  const char *c = g_state.ai.sen[k], *next = !strcmp(c, "high") ? "low" : k == 2 && !strcmp(c, "low") ? "medium" : "high";
  snprintf(g_state.ai.sen[k], sizeof g_state.ai.sen[k], "%s", next);
  state_unlock();
  mr_gcode("DEFECT_DETECTION_CONFIG %s_SENSITIVITY=%s", ai_keys[k], next);
  btn_text(E.ai_sen[k], ai_sen_text(next));
  E.ai_touched = lv_tick_get();
}

// Druck-Einstellungen des U1 (SET_PRINT_PREFERENCES), wie in der Snapmaker-Oberfläche
enum { PF_REPLENISH, PF_ANYCOLOR, PF_ENTANGLE, PF_LEDOFF, PF_UNLOAD, PF_N };
static const char *pref_names[PF_N] = { "Filament automatisch nachladen", "… auch mit anderer Farbe", "Verheddern erkennen", "Licht aus nach Druckende",
                                        "Filament nach Druckende entladen" };
static void pref_cb(lv_event_t *e) {
  int k = (int)(intptr_t)lv_event_get_user_data(e);
  int v = lv_obj_has_state(lv_event_get_target(e), LV_STATE_CHECKED) ? 1 : 0;
  E.pref_touched = lv_tick_get();
  switch (k) {
    case PF_REPLENISH: mr_gcode("SET_PRINT_PREFERENCES AUTO_REPLENISH_FILAMENT=%d", v); break;
    case PF_ANYCOLOR: mr_gcode("SET_PRINT_PREFERENCES REPLENISH_IGNORE_COLOR=%d", v); break;
    case PF_ENTANGLE: mr_gcode("SET_PRINT_PREFERENCES FILAMENT_ENTANGLE_DETECT=%d", v); break;
    case PF_LEDOFF: mr_gcode("SET_PRINT_PREFERENCES END_LED_TURN_OFF=%d", v); break;
    default: mr_gcode("SET_PRINT_PREFERENCES END_UNLOAD_FILAMENT=[%d,%d,%d,%d]", v, v, v, v); break;
  }
}
static const char *sen_text(const char *s) { return !strcmp(s, "low") ? "Empfindlichkeit: niedrig" : !strcmp(s, "high") ? "Empfindlichkeit: hoch" : "Empfindlichkeit: mittel"; }
static void sen_cb(lv_event_t *e) {
  (void)e;
  state_lock();
  char cur[8];
  snprintf(cur, sizeof cur, "%s", g_state.pref_entangle_sen);
  state_unlock();
  const char *next = !strcmp(cur, "low") ? "medium" : !strcmp(cur, "medium") ? "high" : "low";
  mr_gcode("SET_PRINT_PREFERENCES FILAMENT_ENTANGLE_SEN=%s", next);
  btn_text(E.sen_btn, sen_text(next));
  E.pref_touched = lv_tick_get();
}
static const int sleep_steps[] = { 0, 2, 5, 10, 30 };

static lv_obj_t *set_row(lv_obj_t *parent, const char *name) {
  lv_obj_t *c = card(parent);
  lv_obj_set_size(c, lv_pct(100), 44);
  lv_obj_set_style_pad_hor(c, 12, 0);
  lv_obj_set_flex_flow(c, LV_FLEX_FLOW_ROW);
  lv_obj_set_flex_align(c, LV_FLEX_ALIGN_SPACE_BETWEEN, LV_FLEX_ALIGN_CENTER, LV_FLEX_ALIGN_CENTER);
  label(c, name, &kz_13, C_TINTE);
  return c;
}
static void alarm_sw_cb(lv_event_t *e) {
  g_cfg.alarm = lv_obj_has_state(lv_event_get_target_obj(e), LV_STATE_CHECKED);
  config_save();
}
static void schicht_sw_cb(lv_event_t *e) {
  g_cfg.first_layer = lv_obj_has_state(lv_event_get_target_obj(e), LV_STATE_CHECKED);
  config_save();
}
static void bright_cb(lv_event_t *e) {
  lv_obj_t *s = lv_event_get_target_obj(e);
  g_cfg.brightness = lv_slider_get_value(s);
  backlight_set(g_cfg.backlight, g_cfg.brightness);
  if (lv_event_get_code(e) == LV_EVENT_RELEASED) config_save();
}
static void sleep_text(void) {
  char b[16];
  if (g_cfg.sleep_min <= 0) snprintf(b, sizeof b, "nie");
  else snprintf(b, sizeof b, "%d min", g_cfg.sleep_min);
  lv_label_set_text(E.sleep_btn, b);
}
static const char *mode_names[3] = { "dunkler", "Fortschritt groß", "aus" };
static const int night_steps[][2] = { { -1, -1 }, { 22, 6 }, { 23, 7 }, { 0, 6 }, { 21, 6 } };
static void mode_text(void) {
  lv_label_set_text(E.mode_btn, mode_names[g_cfg.sleep_mode]);
  char b[24];
  if (g_cfg.night_from < 0) snprintf(b, sizeof b, "nie");
  else snprintf(b, sizeof b, "%d – %d Uhr", g_cfg.night_from, g_cfg.night_to);
  lv_label_set_text(E.night_btn, b);
}
static void mode_cb(lv_event_t *e) {
  (void)e;
  g_cfg.sleep_mode = (g_cfg.sleep_mode + 1) % 3;
  mode_text();
  config_save();
}
static void night_cb(lv_event_t *e) {
  (void)e;
  int n = sizeof night_steps / sizeof *night_steps, i = 0;
  while (i < n && night_steps[i][0] != g_cfg.night_from) i++;
  i = (i + 1) % n;
  g_cfg.night_from = night_steps[i][0];
  g_cfg.night_to = night_steps[i][1];
  mode_text();
  config_save();
}
static void sleep_cb(lv_event_t *e) {
  (void)e;
  int n = sizeof sleep_steps / sizeof *sleep_steps, i = 0;
  while (i < n && sleep_steps[i] != g_cfg.sleep_min) i++;
  g_cfg.sleep_min = sleep_steps[(i + 1) % n];
  sleep_text();
  config_save();
}
static lv_obj_t *stock_btn;
static void do_stock(void) { exit_code = 10; }
static void do_restart(void) { exit_code = 11; }
static void stock_cb(lv_event_t *e) {
  (void)e;
  confirm("Snapmaker-Oberfläche?", "Der Drucker startet neu und zeigt einmal die Original-Oberfläche, z. B. zum Kalibrieren, für WLAN oder Firmware-Updates. Beim nächsten Neustart ist PrintDock Screen wieder da.", "Neu starten", B_GO, do_stock);
}
static void restart_cb(lv_event_t *e) {
  (void)e;
  confirm("Neu starten?", "PrintDock Screen startet neu. Der Drucker läuft dabei normal weiter.", "Neu starten", B_GO, do_restart);
}
static void do_reboot(void) { mr_post("/machine/reboot"); toast("Der Drucker startet neu …"); }
static void do_shutdown(void) { mr_post("/machine/shutdown"); toast("Der Drucker fährt herunter …"); }
static void reboot_cb(lv_event_t *e) {
  (void)e;
  confirm("Drucker neu starten?", "Der ganze U1 startet neu (wie Aus und An). Dauert etwa eine Minute.", "Neu starten", B_GO, do_reboot);
}
static void shutdown_cb(lv_event_t *e) {
  (void)e;
  confirm("Herunterfahren?", "Der U1 fährt herunter. Danach kann er am Schalter ausgeschaltet werden.", "Herunterfahren", B_RED, do_shutdown);
}

// ---------------------------------------------------------------- Update über PrintDock
static void do_update(void) {
  data_pd_update();
  toast("Neue Version wird geladen …");
}
static void upd_cb(lv_event_t *e) {
  (void)e;
  if (!SP || !SP->update_ver[0]) return;
  char t[260];
  state_lock();
  bool busy = g_state.job == JOB_PRINTING || g_state.job == JOB_PAUSED;
  state_unlock();
  snprintf(t, sizeof t, "PrintDock hält PrintDock Screen %s bereit (installiert: %s). Laden, einspielen und die Oberfläche neu starten?%s", SP->update_ver, PDS_VERSION,
           busy ? " Der laufende Druck geht dabei normal weiter." : "");
  confirm("Update installieren?", t, "Installieren", B_GO, do_update);
}
static void update_tick(void) {
  static int prev;
  static char announced[24];
  char m[160];
  int stt = data_update_state(m, sizeof m);
  if (stt != prev) {
    prev = stt;
    if (stt == 2) {
      toast(m);
      exit_code = 11; // lmd startet die neue Version
    } else if (stt == -1)
      notice("Update fehlgeschlagen", m);
  }
  bool have = SP && SP->update_ver[0];
  if (E.upd_row) {
    show(E.upd_row, have);
    if (have) {
      char b[48];
      snprintf(b, sizeof b, stt == 1 ? "läuft …" : "%s installieren", SP->update_ver);
      lv_label_set_text(E.upd_val, b);
    }
  }
  if (have && strcmp(announced, SP->update_ver)) {
    snprintf(announced, sizeof announced, "%s", SP->update_ver);
    snprintf(m, sizeof m, "PrintDock Screen %s ist bereit – Einstellungen", SP->update_ver);
    toast(m);
  }
}

// Akzentfarbe wählen: gilt sofort, dafür wird die Oberfläche neu aufgebaut
static void akzent_neu(void *u) {
  (void)u;
  ui_create();
  ui_show(PAGE_SETTINGS);
  toast("Akzentfarbe geändert");
}
static void akzent_pick(lv_event_t *e) {
  g_cfg.accent = (int)(intptr_t)lv_event_get_user_data(e);
  akzent_setzen((uint32_t)g_cfg.accent);
  config_save();
  ov_close(NULL);
  lv_async_call(akzent_neu, NULL);
}
static void akzent_open(lv_event_t *e) {
  (void)e;
  lv_obj_t *b = ov_open(16, "Akzentfarbe", false);
  lv_obj_t *g = row(b, 8);
  lv_obj_set_flex_flow(g, LV_FLEX_FLOW_ROW_WRAP);
  lv_obj_set_style_pad_row(g, 8, 0);
  for (int i = 0; i < F_AKZENTE; i++) {
    bool on = (uint32_t)g_cfg.accent == akzent_liste[i].farbe;
    lv_obj_t *k = card(g);
    lv_obj_set_size(k, 108, 88);
    lv_obj_add_flag(k, LV_OBJ_FLAG_CLICKABLE);
    lv_obj_add_style(k, &st_btn_pr, LV_STATE_PRESSED);
    lv_obj_add_event_cb(k, akzent_pick, LV_EVENT_CLICKED, (void *)(intptr_t)akzent_liste[i].farbe);
    if (on) {
      lv_obj_set_style_border_width(k, 3, 0);
      lv_obj_set_style_border_color(k, C(C_AKZENT), 0);
    }
    lv_obj_t *f = box(k);
    lv_obj_set_size(f, 84, 40);
    lv_obj_set_style_radius(f, 6, 0);
    lv_obj_set_style_bg_color(f, C(akzent_liste[i].farbe), 0);
    lv_obj_set_style_bg_opa(f, LV_OPA_COVER, 0);
    lv_obj_align(f, LV_ALIGN_TOP_MID, 0, on ? 7 : 10);
    lv_obj_align(label(k, akzent_liste[i].name, &kz_13b, C_TINTE), LV_ALIGN_BOTTOM_MID, 0, on ? -5 : -8);
  }
  lv_obj_t *t = label(b, "Färbt Leiste, Knöpfe und Balken. Grün, Gelb und Rot für den Zustand bleiben, wie sie sind.", &kz_13, C_MATT);
  lv_obj_set_width(t, lv_pct(100));
  lv_label_set_long_mode(t, LV_LABEL_LONG_WRAP);
}
static void pl_restore(void);
static void pl_clear(void);
#include "ui_komfort.inc"

static void page_settings(lv_obj_t *p) {
  lv_obj_t *c = scroll_col(p, 6);
  lv_obj_set_height(c, lv_pct(100));
  lv_obj_t *r = set_row(c, "PrintDock");
  E.pd_val = label(r, "", &kz_12, C_MATT);
  E.upd_row = set_row(c, "Neue Version");
  lv_obj_add_flag(E.upd_row, LV_OBJ_FLAG_CLICKABLE | LV_OBJ_FLAG_HIDDEN);
  lv_obj_add_event_cb(E.upd_row, upd_cb, LV_EVENT_CLICKED, NULL);
  E.upd_val = label(E.upd_row, "", &kz_12, C_FLAECHE);
  lv_obj_add_style(E.upd_val, &st_chip, 0);
  lv_obj_set_style_bg_color(E.upd_val, C(C_AKZENT), 0);
  lv_obj_set_style_text_color(E.upd_val, C(C_FLAECHE), 0);
  r = set_row(c, "Moonraker");
  E.mr_val = label(r, "", &kz_12, C_MATT);
  r = set_row(c, "Helligkeit");
  E.slider = lv_slider_create(r);
  lv_obj_remove_style_all(E.slider);
  lv_obj_set_size(E.slider, 170, 8);
  lv_obj_set_style_bg_color(E.slider, C(C_SPUR), LV_PART_MAIN);
  lv_obj_set_style_bg_opa(E.slider, LV_OPA_COVER, LV_PART_MAIN);
  lv_obj_set_style_radius(E.slider, 4, LV_PART_MAIN);
  lv_obj_set_style_border_color(E.slider, C(C_LINIE), LV_PART_MAIN);
  lv_obj_set_style_border_width(E.slider, 1, LV_PART_MAIN);
  lv_obj_set_style_bg_color(E.slider, C(C_AKZENT), LV_PART_INDICATOR);
  lv_obj_set_style_bg_opa(E.slider, LV_OPA_COVER, LV_PART_INDICATOR);
  lv_obj_set_style_radius(E.slider, 4, LV_PART_INDICATOR);
  lv_obj_set_style_bg_color(E.slider, C(C_FLAECHE), LV_PART_KNOB);
  lv_obj_set_style_bg_opa(E.slider, LV_OPA_COVER, LV_PART_KNOB);
  lv_obj_set_style_border_color(E.slider, C(C_AKZENT), LV_PART_KNOB);
  lv_obj_set_style_border_width(E.slider, 2, LV_PART_KNOB);
  lv_obj_set_style_radius(E.slider, LV_RADIUS_CIRCLE, LV_PART_KNOB);
  lv_obj_set_style_pad_all(E.slider, 7, LV_PART_KNOB);
  lv_obj_set_ext_click_area(E.slider, 14);
  lv_slider_set_range(E.slider, 10, 255);
  lv_slider_set_value(E.slider, g_cfg.brightness, LV_ANIM_OFF);
  lv_obj_add_event_cb(E.slider, bright_cb, LV_EVENT_VALUE_CHANGED, NULL);
  lv_obj_add_event_cb(E.slider, bright_cb, LV_EVENT_RELEASED, NULL);
  r = set_row(c, "Akzentfarbe");
  lv_obj_add_flag(r, LV_OBJ_FLAG_CLICKABLE);
  lv_obj_add_event_cb(r, akzent_open, LV_EVENT_CLICKED, NULL);
  const char *an = "eigene";
  for (int i = 0; i < F_AKZENTE; i++)
    if (akzent_liste[i].farbe == (uint32_t)g_cfg.accent) an = akzent_liste[i].name;
  lv_obj_add_style(label(r, an, &kz_12, C_MATT), &st_chip, 0);
  r = set_row(c, "Ruhe nach");
  lv_obj_add_flag(r, LV_OBJ_FLAG_CLICKABLE);
  lv_obj_add_event_cb(r, sleep_cb, LV_EVENT_CLICKED, NULL);
  E.sleep_btn = label(r, "", &kz_12, C_MATT);
  lv_obj_add_style(E.sleep_btn, &st_chip, 0);
  sleep_text();
  r = set_row(c, "In Ruhe ist das Display");
  lv_obj_add_flag(r, LV_OBJ_FLAG_CLICKABLE);
  lv_obj_add_event_cb(r, mode_cb, LV_EVENT_CLICKED, NULL);
  E.mode_btn = label(r, "", &kz_12, C_MATT);
  lv_obj_add_style(E.mode_btn, &st_chip, 0);
  r = set_row(c, "Großer Alarm bei Störung und Pause");
  lv_obj_t *asw = lv_switch_create(r);
  lv_obj_set_size(asw, 46, 24);
  lv_obj_set_style_bg_color(asw, C(C_LINIE), 0);
  lv_obj_set_style_bg_color(asw, C(C_AKZENT), LV_PART_INDICATOR | LV_STATE_CHECKED);
  if (g_cfg.alarm) lv_obj_add_state(asw, LV_STATE_CHECKED);
  lv_obj_add_event_cb(asw, alarm_sw_cb, LV_EVENT_VALUE_CHANGED, NULL);
  r = set_row(c, "Leise drucken (halbes Tempo)");
  lv_obj_add_flag(r, LV_OBJ_FLAG_CLICKABLE);
  lv_obj_add_event_cb(r, leise_zeit_cb, LV_EVENT_CLICKED, NULL);
  E.leise_btn = label(r, "", &kz_12, C_MATT);
  lv_obj_add_style(E.leise_btn, &st_chip, 0);
  leise_text();
  r = set_row(c, "Nach Stromausfall von selbst weiter");
  lv_obj_t *psw = lv_switch_create(r);
  lv_obj_set_size(psw, 46, 24);
  lv_obj_set_style_bg_color(psw, C(C_LINIE), 0);
  lv_obj_set_style_bg_color(psw, C(C_AKZENT), LV_PART_INDICATOR | LV_STATE_CHECKED);
  if (g_cfg.power_resume) lv_obj_add_state(psw, LV_STATE_CHECKED);
  lv_obj_add_event_cb(psw, pl_sw_cb, LV_EVENT_VALUE_CHANGED, NULL);
  lv_obj_t *ph = label(c, "Nur solange das Bett noch warm ist, nach zwei Minuten Wartezeit.", &kz_12, C_MATT);
  lv_obj_set_width(ph, lv_pct(100));
  r = set_row(c, "Nach der ersten Schicht nachfragen");
  lv_obj_t *esw = lv_switch_create(r);
  lv_obj_set_size(esw, 46, 24);
  lv_obj_set_style_bg_color(esw, C(C_LINIE), 0);
  lv_obj_set_style_bg_color(esw, C(C_AKZENT), LV_PART_INDICATOR | LV_STATE_CHECKED);
  if (g_cfg.first_layer) lv_obj_add_state(esw, LV_STATE_CHECKED);
  lv_obj_add_event_cb(esw, schicht_sw_cb, LV_EVENT_VALUE_CHANGED, NULL);
  r = set_row(c, "Nachts aus");
  lv_obj_add_flag(r, LV_OBJ_FLAG_CLICKABLE);
  lv_obj_add_event_cb(r, night_cb, LV_EVENT_CLICKED, NULL);
  E.night_btn = label(r, "", &kz_12, C_MATT);
  lv_obj_add_style(E.night_btn, &st_chip, 0);
  mode_text();
  static const char *info_names[4] = { "Name im Netz", "Klipper", "Moonraker-Version", "Speicher frei" };
  for (int i = 0; i < 4; i++) {
    r = set_row(c, info_names[i]);
    E.info_val[i] = label(r, "…", &kz_12, C_MATT);
  }
  r = set_row(c, "Korrektur „Teil überspringen“");
  E.fix_val = label(r, "", &kz_12, C_MATT);
  int fx = skip_fix();
  lv_label_set_text(E.fix_val, fx == 1 ? "aktiv" : fx == 0 ? "nach Drucker-Neustart" : "nicht aktiv");
  lv_obj_set_style_text_color(E.fix_val, C(fx == 1 ? C_GUT : C_MATT), 0);
  overline(c, "Druck-einstellungen");
  for (int i = 0; i < PF_N; i++) {
    r = set_row(c, pref_names[i]);
    E.pref_sw[i] = lv_switch_create(r);
    lv_obj_set_size(E.pref_sw[i], 46, 24);
    lv_obj_set_style_bg_color(E.pref_sw[i], C(C_LINIE), 0);
    lv_obj_set_style_bg_color(E.pref_sw[i], C(C_AKZENT), LV_PART_INDICATOR | LV_STATE_CHECKED);
    lv_obj_add_event_cb(E.pref_sw[i], pref_cb, LV_EVENT_VALUE_CHANGED, (void *)(intptr_t)i);
    if (i == PF_ENTANGLE) {
      lv_obj_t *r2 = row(c, 8);
      E.sen_btn = button(r2, "Empfindlichkeit: mittel", B_NORMAL, sen_cb, NULL);
      lv_obj_set_flex_grow(E.sen_btn, 1);
      lv_obj_set_height(E.sen_btn, 34);
    }
  }
  E.ai_box = col(c, 6);
  lv_obj_set_size(E.ai_box, lv_pct(100), LV_SIZE_CONTENT);
  overline(E.ai_box, "KI-Überwachung");
  for (int i = 0; i < 4; i++) {
    r = set_row(E.ai_box, ai_names[i]);
    lv_obj_set_height(r, 40);
    lv_obj_set_flex_grow(lv_obj_get_child(r, 0), 1);
    lv_obj_set_style_pad_column(r, 10, 0);
    if (i) {
      E.ai_sen[i - 1] = button(r, "", B_NORMAL, ai_sen_cb, (void *)(intptr_t)(i - 1));
      lv_obj_set_size(E.ai_sen[i - 1], 96, 28);
    }
    E.ai_sw[i] = lv_switch_create(r);
    lv_obj_set_size(E.ai_sw[i], 46, 24);
    lv_obj_set_style_bg_color(E.ai_sw[i], C(C_LINIE), 0);
    lv_obj_set_style_bg_color(E.ai_sw[i], C(C_AKZENT), LV_PART_INDICATOR | LV_STATE_CHECKED);
    lv_obj_add_event_cb(E.ai_sw[i], ai_cb, LV_EVENT_VALUE_CHANGED, (void *)(intptr_t)i);
  }
  overline(c, "Oberfläche");
  lv_obj_t *br = row(c, 8);
  stock_btn = button(br, "Snapmaker-Oberfläche", B_NORMAL, stock_cb, NULL);
  lv_obj_set_flex_grow(stock_btn, 1);
  lv_obj_set_flex_grow(button(br, "Screen neu starten", B_NORMAL, restart_cb, NULL), 1);
  overline(c, "Drucker");
  br = row(c, 8);
  E.sys_btn[0] = button(br, "Drucker neu starten", B_NORMAL, reboot_cb, NULL);
  E.sys_btn[1] = button(br, "Herunterfahren", B_NORMAL, shutdown_cb, NULL);
  lv_obj_set_flex_grow(E.sys_btn[0], 1);
  lv_obj_set_flex_grow(E.sys_btn[1], 1);
  lv_obj_t *foot = label(c, "PrintDock Screen " PDS_VERSION, &kz_12, C_MATT);
  lv_obj_set_width(foot, lv_pct(100));
  lv_obj_set_style_text_align(foot, LV_TEXT_ALIGN_CENTER, 0);
}

static void pd_text(char *b, size_t n, uint32_t *color) {
  *color = C_MATT;
  if (!SP || !SP->paired) snprintf(b, n, "nicht gekoppelt");
  else if (!SP->online) snprintf(b, n, "nicht erreichbar"), *color = C_FEHL;
  else snprintf(b, n, "verbunden · %s", SP->name[0] ? SP->name : SP->url), *color = C_GUT;
}

static void update_settings(const state_t *st) {
  const char *k = !st->mr_online ? "keine Verbindung" : st->klippy == KLIPPY_READY ? "verbunden, Klipper bereit" : st->klippy == KLIPPY_STARTUP ? "verbunden, Klipper startet" : "verbunden, Klipper gestoppt";
  lv_label_set_text(E.mr_val, k);
  bool printing = st->job == JOB_PRINTING || st->job == JOB_PAUSED;
  enable(stock_btn, !printing);
  enable(E.sys_btn[0], !printing);
  enable(E.sys_btn[1], !printing);
  char b[96];
  uint32_t pc;
  pd_text(b, sizeof b, &pc);
  lv_label_set_text(E.pd_val, b);
  lv_obj_set_style_text_color(E.pd_val, C(pc), 0);
  if (lv_tick_get() - E.pref_touched > 3000) {
    bool v[PF_N] = { st->pref_replenish, st->pref_replenish_any_color, st->pref_entangle, st->pref_end_led_off,
                     st->pref_end_unload[0] || st->pref_end_unload[1] || st->pref_end_unload[2] || st->pref_end_unload[3] };
    for (int i = 0; i < PF_N; i++) {
      if (v[i]) lv_obj_add_state(E.pref_sw[i], LV_STATE_CHECKED);
      else lv_obj_remove_state(E.pref_sw[i], LV_STATE_CHECKED);
    }
    btn_text(E.sen_btn, sen_text(st->pref_entangle_sen));
  }
  for (int i = 0; i < PF_N; i++) {
    if (printing) lv_obj_add_state(E.pref_sw[i], LV_STATE_DISABLED);
    else lv_obj_remove_state(E.pref_sw[i], LV_STATE_DISABLED);
  }
  if (st->pref_replenish) lv_obj_remove_state(E.pref_sw[PF_ANYCOLOR], LV_STATE_DISABLED);
  enable(E.sen_btn, st->pref_entangle);
  show(E.ai_box, st->ai.present);
  bool fresh = lv_tick_elaps(E.ai_touched) > 3000 || !E.ai_touched;
  for (int i = 0; i < 4 && fresh; i++) {
    if (i ? st->ai.on[i - 1] : st->ai.main) lv_obj_add_state(E.ai_sw[i], LV_STATE_CHECKED);
    else lv_obj_remove_state(E.ai_sw[i], LV_STATE_CHECKED);
    if (i) btn_text(E.ai_sen[i - 1], ai_sen_text(st->ai.sen[i - 1]));
  }
  bool ai_main = lv_obj_has_state(E.ai_sw[0], LV_STATE_CHECKED);
  for (int i = 0; i < 3; i++) {
    enable(E.ai_sw[i + 1], ai_main);
    enable(E.ai_sen[i], ai_main && lv_obj_has_state(E.ai_sw[i + 1], LV_STATE_CHECKED));
  }
  if (SI) {
    lv_label_set_text(E.info_val[0], SI->host[0] ? SI->host : "–");
    char v[48];
    snprintf(v, sizeof v, "%.30s", SI->klipper[0] ? SI->klipper : "–");
    lv_label_set_text(E.info_val[1], v);
    snprintf(v, sizeof v, "%.30s", SI->moonraker[0] ? SI->moonraker : "–");
    lv_label_set_text(E.info_val[2], v);
    if (SI->disk_total > 0) snprintf(v, sizeof v, "%.1f von %.1f GB", SI->disk_free / 1e9, SI->disk_total / 1e9);
    else snprintf(v, sizeof v, "–");
    lv_label_set_text(E.info_val[3], v);
  }
  lv_obj_set_style_text_color(E.mr_val, C(st->mr_online && st->klippy == KLIPPY_READY ? C_GUT : C_MATT), 0);
}


// ---------------------------------------------------------------- Statusleiste und Übersicht

static lv_obj_t *status_box, *sb_val[5];

static void update_status_icons(const state_t *st) {
  show(ic_cam, st->camera >= 0);
  lv_obj_set_style_text_color(ic_cam, C(st->camera == 1 ? C_GUT : C_MATT), 0);
  show(ic_wifi, st->wifi.present);
  uint32_t wc = !st->wifi.up ? C_FEHL : st->wifi.quality >= 45 ? C_GUT : C_WARN;
  lv_obj_set_style_text_color(ic_wifi, C(wc), 0);
  lv_obj_set_style_text_color(ic_prn, C(st->mr_online && st->klippy == KLIPPY_READY ? C_GUT : st->mr_online ? C_WARN : C_FEHL), 0);
}

static void status_close(lv_event_t *e) {
  (void)e;
  if (status_box) lv_obj_delete_async(status_box);
  status_box = NULL;
}

static void update_status_box(const state_t *st) {
  char b[96];
  if (!st->wifi.present) snprintf(b, sizeof b, "keine WLAN-Schnittstelle");
  else if (!st->wifi.up) snprintf(b, sizeof b, "nicht verbunden");
  else snprintf(b, sizeof b, "%s · %d dBm (%d %%)", st->wifi.ssid, st->wifi.dbm, st->wifi.quality);
  lv_label_set_text(sb_val[0], b);
  lv_label_set_text(sb_val[1], st->wifi.ip[0] ? st->wifi.ip : "–");
  lv_label_set_text(sb_val[2], st->camera < 0 ? "keine eingerichtet" : st->camera ? "läuft" : "antwortet nicht");
  lv_label_set_text(sb_val[3], !st->mr_online ? "Moonraker nicht erreichbar" : st->klippy == KLIPPY_READY ? "bereit" : st->klippy == KLIPPY_STARTUP ? "startet" : "angehalten");
  char pb[96];
  uint32_t pc;
  pd_text(pb, sizeof pb, &pc);
  lv_label_set_text(sb_val[4], pb);
}

static void status_cb(lv_event_t *e) {
  (void)e;
  if (status_box) return;
  status_box = box(lv_layer_top());
  lv_obj_add_flag(status_box, LV_OBJ_FLAG_CLICKABLE);
  lv_obj_add_event_cb(status_box, status_close, LV_EVENT_CLICKED, NULL);
  lv_obj_set_size(status_box, lv_pct(100), lv_pct(100));
  lv_obj_set_style_bg_color(status_box, C(C_TINTE), 0);
  lv_obj_set_style_bg_opa(status_box, LV_OPA_40, 0);
  lv_obj_t *c = card(status_box);
  lv_obj_add_flag(c, LV_OBJ_FLAG_CLICKABLE); // Klick auf die Karte schließt nicht
  lv_obj_set_size(c, 360, LV_SIZE_CONTENT);
  lv_obj_center(c);
  lv_obj_set_style_pad_all(c, 14, 0);
  lv_obj_set_flex_flow(c, LV_FLEX_FLOW_COLUMN);
  lv_obj_set_style_pad_row(c, 6, 0);
  lv_obj_t *h = row(c, 8);
  lv_obj_set_flex_align(h, LV_FLEX_ALIGN_SPACE_BETWEEN, LV_FLEX_ALIGN_CENTER, LV_FLEX_ALIGN_CENTER);
  label(h, "Verbindungen", &kz_18b, C_TINTE);
  lv_obj_t *x = button(h, ICON_CLOSE, B_NORMAL, status_close, NULL);
  lv_obj_set_size(x, 36, 32);
  lv_obj_set_style_text_font(lv_obj_get_child(x, 0), &kz_icons_14, 0);
  static const char *names[5] = { "WLAN", "IP-Adresse", "Kamera", "Drucker", "PrintDock" };
  for (int i = 0; i < 5; i++) {
    lv_obj_t *r = row(c, 8);
    lv_obj_set_flex_align(r, LV_FLEX_ALIGN_SPACE_BETWEEN, LV_FLEX_ALIGN_CENTER, LV_FLEX_ALIGN_CENTER);
    lv_obj_set_style_border_color(r, C(C_LINIE), 0);
    lv_obj_set_style_border_width(r, 1, 0);
    lv_obj_set_style_border_side(r, LV_BORDER_SIDE_TOP, 0);
    lv_obj_set_style_pad_top(r, 5, 0);
    label(r, names[i], &kz_13, C_TINTE);
    sb_val[i] = label(r, "", &kz_12, C_MATT);
  }
  state_t st;
  state_lock();
  memcpy(&st, &g_state, sizeof st);
  state_unlock();
  update_status_box(&st);
}

// ---------------------------------------------------------------- Filament am Drucker einstellen

static const char *fe_types[] = { "PLA", "PETG", "ABS", "ASA", "TPU", "PA", "PC", "PVA", "PLA-CF", "PETG-CF", "PA-CF", "PEBA", NULL };
static const char *fe_vendors[] = { "Generic", "Snapmaker", "Polymaker", NULL };
static const uint32_t fe_colors[16] = { 0xFFFFFF, 0x1B1B1B, 0x8A8D91, 0xC9CCD1, 0xE53935, 0xFF7A1A, 0xFDD835, 0x7CB342,
                                        0x2E7D32, 0x26C6DA, 0x1E88E5, 0x283593, 0x8E24AA, 0xEC407A, 0x6D4C41, 0xE8D8B8 };

// Varianten wie in den Filament-Parametern des U1 (nur ohne Leerzeichen, die versteht der G-Code nicht)
static int fe_subtypes(const char *vendor, const char *type, const char **out) {
  int n = 0;
  out[n++] = ""; // Standard
  if (!strcmp(vendor, "Snapmaker") && !strcmp(type, "PLA")) {
    static const char *l[] = { "Basic", "SnapSpeed", "Matte", "Silk", "Wood", "Translucent", "Rainbow", "Marble", "Glow", "Starlight", "Aero", "Support", NULL };
    n = 0;
    for (int i = 0; l[i]; i++) out[n++] = l[i];
  } else if (!strcmp(vendor, "Polymaker") && !strcmp(type, "PLA")) {
    out[n++] = "PolyLite"; out[n++] = "PolySonic"; out[n++] = "PolyTerra";
  } else if (!strcmp(vendor, "Polymaker") && (!strcmp(type, "PETG") || !strcmp(type, "ABS"))) {
    out[n++] = "PolyLite";
  } else if (!strcmp(type, "PETG")) {
    out[n++] = "HF";
    if (!strcmp(vendor, "Snapmaker")) out[n++] = "Translucent";
  } else if (!strcmp(type, "TPU") || (!strcmp(type, "PEBA") && !strcmp(vendor, "Snapmaker"))) {
    out[n++] = "90A";
  }
  out[n] = NULL;
  return n;
}

static struct {
  lv_obj_t *root, *body, *types, *vendors, *subs, *colors, *title;
  int slot;
  char type[16], vendor[32], sub[24];
  uint32_t color;
} FE;

static void chip_group(lv_obj_t *cont, const char *const *items, const char *sel, lv_event_cb_t cb, const char *empty_label);
static void fe_rebuild(void);

static void fe_type_cb(lv_event_t *e) { snprintf(FE.type, sizeof FE.type, "%s", (const char *)lv_event_get_user_data(e)); FE.sub[0] = 0; fe_rebuild(); }
static void fe_vendor_cb(lv_event_t *e) { snprintf(FE.vendor, sizeof FE.vendor, "%s", (const char *)lv_event_get_user_data(e)); FE.sub[0] = 0; fe_rebuild(); }
static void fe_sub_cb(lv_event_t *e) { snprintf(FE.sub, sizeof FE.sub, "%s", (const char *)lv_event_get_user_data(e)); fe_rebuild(); }
static void fe_color_cb(lv_event_t *e) { FE.color = (uint32_t)(uintptr_t)lv_event_get_user_data(e); fe_rebuild(); }

static void fe_close(lv_event_t *e) {
  (void)e;
  if (FE.root) lv_obj_delete_async(FE.root);
  FE.root = NULL;
}
static void fe_save(lv_event_t *e) {
  mr_gcode("SET_PRINT_FILAMENT_CONFIG CONFIG_EXTRUDER=%d VENDOR=%s FILAMENT_TYPE=%s FILAMENT_SUBTYPE=%s FILAMENT_COLOR_RGBA=%06lXFF",
           FE.slot, FE.vendor, FE.type, FE.sub, (unsigned long)(FE.color & 0xFFFFFF));
  char b[80];
  snprintf(b, sizeof b, "Kopf %d: %s%s%s gespeichert", FE.slot + 1, FE.type, FE.sub[0] ? " " : "", FE.sub);
  toast(b);
  fe_close(e);
}

static void chip_group(lv_obj_t *cont, const char *const *items, const char *sel, lv_event_cb_t cb, const char *empty_label) {
  lv_obj_clean(cont);
  for (int i = 0; items[i]; i++) {
    lv_obj_t *b = button(cont, items[i][0] ? items[i] : empty_label, !strcmp(items[i], sel) ? B_GO : B_NORMAL, cb, (void *)items[i]);
    lv_obj_set_size(b, LV_SIZE_CONTENT, 36);
    lv_obj_set_style_pad_hor(b, 12, 0);
    lv_obj_set_flex_flow(b, LV_FLEX_FLOW_ROW);
    lv_obj_set_flex_align(b, LV_FLEX_ALIGN_CENTER, LV_FLEX_ALIGN_CENTER, LV_FLEX_ALIGN_CENTER);
    lv_obj_set_style_text_font(b, &kz_13b, 0);
  }
}

static void fe_rebuild(void) {
  chip_group(FE.types, fe_types, FE.type, fe_type_cb, "");
  chip_group(FE.vendors, fe_vendors, FE.vendor, fe_vendor_cb, "");
  static const char *subs[16];
  fe_subtypes(FE.vendor, FE.type, subs);
  bool found = false;
  for (int i = 0; subs[i]; i++) if (!strcmp(subs[i], FE.sub)) found = true;
  if (!found) snprintf(FE.sub, sizeof FE.sub, "%s", subs[0]);
  chip_group(FE.subs, subs, FE.sub, fe_sub_cb, "Standard");
  lv_obj_clean(FE.colors);
  for (int i = 0; i < 16; i++) {
    lv_obj_t *sw = lv_obj_create(FE.colors);
    lv_obj_remove_style_all(sw);
    lv_obj_remove_flag(sw, LV_OBJ_FLAG_SCROLLABLE);
    lv_obj_set_size(sw, 52, 36);
    lv_obj_set_style_radius(sw, 8, 0);
    lv_obj_set_style_bg_color(sw, C(fe_colors[i]), 0);
    lv_obj_set_style_bg_opa(sw, LV_OPA_COVER, 0);
    bool on = (FE.color & 0xFFFFFF) == fe_colors[i];
    lv_obj_set_style_border_color(sw, C(on ? C_AKZENT : C_LINIE), 0);
    lv_obj_set_style_border_width(sw, on ? 3 : 1, 0);
    lv_obj_add_event_cb(sw, fe_color_cb, LV_EVENT_CLICKED, (void *)(uintptr_t)fe_colors[i]);
  }
}

static lv_obj_t *fe_section(const char *ov) {
  overline(FE.body, ov);
  lv_obj_t *w = box(FE.body);
  lv_obj_set_size(w, lv_pct(100), LV_SIZE_CONTENT);
  lv_obj_set_flex_flow(w, LV_FLEX_FLOW_ROW_WRAP);
  lv_obj_set_style_pad_column(w, 5, 0);
  lv_obj_set_style_pad_row(w, 5, 0);
  return w;
}

static void filament_editor(int slot, const slot_t *sl) {
  if (FE.root) return;
  FE.slot = slot;
  snprintf(FE.type, sizeof FE.type, "%s", sl->type_raw[0] ? sl->type_raw : "PLA");
  snprintf(FE.vendor, sizeof FE.vendor, "%s", sl->vendor_raw[0] ? sl->vendor_raw : "Generic");
  snprintf(FE.sub, sizeof FE.sub, "%s", sl->sub_raw);
  FE.color = sl->has_color ? sl->color : 0xFFFFFF;
  bool known = false;
  for (int i = 0; fe_vendors[i]; i++) if (!strcmp(fe_vendors[i], FE.vendor)) known = true;
  if (!known) snprintf(FE.vendor, sizeof FE.vendor, "Generic");

  FE.root = box(lv_layer_top());
  lv_obj_add_flag(FE.root, LV_OBJ_FLAG_CLICKABLE);
  lv_obj_set_size(FE.root, lv_pct(100), lv_pct(100));
  lv_obj_set_style_bg_color(FE.root, C(C_GRUND), 0);
  lv_obj_set_style_bg_opa(FE.root, LV_OPA_COVER, 0);
  char t[48];
  snprintf(t, sizeof t, "Kopf %d: Filament einstellen", slot + 1);
  FE.title = kopf(FE.root, t, NULL);

  FE.body = col(FE.root, 4);
  lv_obj_set_pos(FE.body, 0, 44);
  lv_obj_set_size(FE.body, lv_pct(100), 320 - 44 - 58);
  lv_obj_set_style_pad_hor(FE.body, 10, 0);
  lv_obj_set_style_pad_ver(FE.body, 6, 0);
  lv_obj_add_flag(FE.body, LV_OBJ_FLAG_SCROLLABLE | LV_OBJ_FLAG_CLICKABLE);
  lv_obj_set_scroll_dir(FE.body, LV_DIR_VER);
  FE.types = fe_section("Material");
  FE.vendors = fe_section("Hersteller");
  FE.subs = fe_section("Variante");
  FE.colors = fe_section("Farbe");

  lv_obj_t *foot = row(FE.root, 8);
  lv_obj_set_pos(foot, 0, 320 - 54);
  lv_obj_set_style_pad_hor(foot, 10, 0);
  lv_obj_set_flex_grow(button(foot, "Abbrechen", B_NORMAL, fe_close, NULL), 1);
  lv_obj_set_flex_grow(button(foot, "Speichern", B_GO, fe_save, NULL), 1);
  fe_rebuild();
}

// ---------------------------------------------------------------- Aufbau

void ui_splash(void) {
  lv_obj_t *s = lv_screen_active();
  lv_obj_set_style_bg_color(s, C(C_GRUND), 0);
  lv_obj_set_style_bg_opa(s, LV_OPA_COVER, 0);
  lv_obj_remove_flag(s, LV_OBJ_FLAG_SCROLLABLE);
  lv_obj_align(label(s, "PrintDock Screen", &kz_30b, C_TINTE), LV_ALIGN_CENTER, 0, -30);
  lv_obj_t *strich = lv_obj_create(s);
  lv_obj_remove_style_all(strich);
  lv_obj_set_size(strich, 56, 4);
  lv_obj_set_style_radius(strich, 2, 0);
  lv_obj_set_style_bg_color(strich, C(C_DUNKEL), 0);
  lv_obj_set_style_bg_opa(strich, LV_OPA_COVER, 0);
  lv_obj_align(strich, LV_ALIGN_CENTER, 0, 2);
  lv_obj_align(label(s, "startet, Version " PDS_VERSION, &kz_13, C_MATT), LV_ALIGN_CENTER, 0, 30);
}

void ui_create(void) {
  styles_init();
  lv_obj_t *old = lv_screen_active();
  scr = lv_obj_create(NULL);
  lv_obj_remove_style_all(scr);
  lv_obj_set_style_bg_color(scr, C(C_GRUND), 0);
  lv_obj_set_style_bg_opa(scr, LV_OPA_COVER, 0);
  lv_obj_remove_flag(scr, LV_OBJ_FLAG_SCROLLABLE);
  int W = lv_display_get_horizontal_resolution(NULL), H = lv_display_get_vertical_resolution(NULL);

  // Navigation links
  lv_obj_t *rail = box(scr);
  lv_obj_set_size(rail, 56, H);
  lv_obj_set_style_bg_color(rail, C(C_DUNKEL), 0);
  lv_obj_set_style_bg_opa(rail, LV_OPA_COVER, 0);
  lv_obj_set_flex_flow(rail, LV_FLEX_FLOW_COLUMN);
  lv_obj_set_style_pad_all(rail, 4, 0);
  for (int i = 0; i < PAGE_COUNT; i++) {
    lv_obj_t *b = box(rail);
    lv_obj_add_flag(b, LV_OBJ_FLAG_CLICKABLE);
    lv_obj_set_width(b, lv_pct(100));
    lv_obj_set_flex_grow(b, 1);
    lv_obj_set_style_radius(b, 6, 0);
    lv_obj_set_style_bg_color(b, C(C_AKZENT), LV_STATE_PRESSED);
    lv_obj_set_style_bg_opa(b, LV_OPA_COVER, LV_STATE_PRESSED);
    lv_obj_set_style_bg_color(b, C(C_FLAECHE), LV_STATE_CHECKED);
    lv_obj_set_style_bg_opa(b, LV_OPA_COVER, LV_STATE_CHECKED);
    lv_obj_t *ic = lv_image_create(b);
    lv_image_set_src(ic, page_icons[i]);
    lv_obj_center(ic);
    lv_obj_add_event_cb(b, nav_cb, LV_EVENT_CLICKED, (void *)(intptr_t)i);
    rail_btn[i] = b;
  }

  // Kopfzeile
  lv_obj_t *head = box(scr);
  lv_obj_set_pos(head, 56, 0);
  lv_obj_set_size(head, W - 56, 36);
  lv_obj_set_style_pad_hor(head, 12, 0);
  lv_obj_t *tr = row(head, 7);
  lv_obj_set_size(tr, 260, 36);
  lv_obj_set_flex_align(tr, LV_FLEX_ALIGN_START, LV_FLEX_ALIGN_CENTER, LV_FLEX_ALIGN_CENTER);
  title_ic = label(tr, "", &kz_icons_14, C_MATT);
  zustand_zeigen(title_ic, Z_KEIN);
  title_lbl = label(tr, "", &kz_18b, C_TINTE);
  lv_obj_set_flex_grow(title_lbl, 1);
  lv_label_set_long_mode(title_lbl, LV_LABEL_LONG_DOT);
  lv_obj_t *rr = row(head, 9);
  lv_obj_set_width(rr, LV_SIZE_CONTENT);
  lv_obj_set_height(rr, 36);
  lv_obj_set_flex_align(rr, LV_FLEX_ALIGN_START, LV_FLEX_ALIGN_CENTER, LV_FLEX_ALIGN_CENTER);
  lv_obj_align(rr, LV_ALIGN_RIGHT_MID, 0, 0);
  lv_obj_add_flag(rr, LV_OBJ_FLAG_CLICKABLE);
  lv_obj_set_ext_click_area(rr, 6);
  lv_obj_add_event_cb(rr, status_cb, LV_EVENT_CLICKED, NULL);
  ic_cam = label(rr, ICON_CAM, &kz_icons_14, C_MATT);
  ic_wifi = label(rr, ICON_WIFI, &kz_icons_14, C_MATT);
  ic_prn = label(rr, ICON_PRINTER, &kz_icons_14, C_MATT);
  status_lbl = label(rr, "", &kz_13b, C_TINTE);

  // Inhalt
  for (int i = 0; i < PAGE_COUNT; i++) {
    lv_obj_t *p = box(scr);
    lv_obj_set_pos(p, 56, 36);
    lv_obj_set_size(p, W - 56, H - 36);
    lv_obj_set_style_pad_hor(p, 12, 0);
    lv_obj_set_style_pad_top(p, 2, 0);
    lv_obj_set_style_pad_bottom(p, 10, 0);
    page[i] = p;
  }
  page_start(page[PAGE_START]);
  page_filament(page[PAGE_FILAMENT]);
  page_jobs(page[PAGE_JOBS]);
  page_control(page[PAGE_CONTROL]);
  page_maint(page[PAGE_MAINT]);
  page_settings(page[PAGE_SETTINGS]);

  // Hinweis unten
  toast_lbl = label(scr, "", &kz_13b, 0xFFFFFF);
  lv_obj_set_style_bg_color(toast_lbl, C(C_TINTE), 0);
  lv_obj_set_style_bg_opa(toast_lbl, LV_OPA_90, 0);
  lv_obj_set_style_radius(toast_lbl, 10, 0);
  lv_obj_set_style_pad_hor(toast_lbl, 14, 0);
  lv_obj_set_style_pad_ver(toast_lbl, 8, 0);
  lv_obj_align(toast_lbl, LV_ALIGN_BOTTOM_MID, 28, -58);
  show(toast_lbl, false);

  lv_screen_load(scr);
  if (old) lv_obj_delete(old);
  ui_show(PAGE_START);
}

void ui_show(page_t p) {
  cur_page = p;
  for (int i = 0; i < PAGE_COUNT; i++) {
    show(page[i], i == (int)p);
    if (i == (int)p) lv_obj_add_state(rail_btn[i], LV_STATE_CHECKED);
    else lv_obj_remove_state(rail_btn[i], LV_STATE_CHECKED);
    lv_obj_t *ic = lv_obj_get_child(rail_btn[i], 0);
    lv_obj_set_style_image_recolor(ic, C(i == (int)p ? C_DUNKEL : 0xFFFFFF), 0);
    lv_obj_set_style_image_recolor_opa(ic, LV_OPA_COVER, 0);
  }
  lv_label_set_text(title_lbl, page_titles[p]);
  zustand_zeigen(title_ic, Z_KEIN);
  if (p == PAGE_JOBS && !J.loading[J.tab_sel] && ((J.tab_sel == 0 && !SF) || (J.tab_sel == 1 && !SH))) jobs_load(J.tab_sel);
  if (p == PAGE_JOBS && J.tab_sel < 2 && (J.tab_sel == 0 ? SF : (void *)SH)) jobs_load(J.tab_sel); // im Hintergrund auffrischen
  if (p == PAGE_SETTINGS) data_want_info();
  if (p == PAGE_MAINT || p == PAGE_FILAMENT) data_want_pd();
  ui_update(true);
}

// ---------------------------------------------------------------- Meldungen des U1 und Fortsetzen nach Stromausfall

static exc_t cur_exc;
static int exc_seen_n;
static exc_t exc_seen[8];
static bool exc_was_seen(const exc_t *e) {
  for (int i = 0; i < exc_seen_n; i++)
    if (exc_seen[i].id == e->id && exc_seen[i].index == e->index && exc_seen[i].code == e->code) return true;
  return false;
}
static void exc_clear(void) { mr_gcode("CLEAR_EXCEPTION ID=%d INDEX=%d CODE=%d", cur_exc.id, cur_exc.index, cur_exc.code); }
static void pl_restore(void) { mr_gcode("SDCARD_PRINT_PL_RESTORE"); toast("Druck wird fortgesetzt …"); ui_show(PAGE_START); }
static void pl_clear(void) { mr_gcode("SDCARD_PRINT_PL_CLEAR_ENV"); }

static void pz_resume(void);
// ---------------------------------------------------------------- Assistent: Spule wechseln
// Führt Schritt für Schritt durch Herausnehmen, Aussuchen, Einstecken und Laden. Springt von selbst weiter, wenn der U1
// meldet, dass das Filament draußen bzw. eingesteckt ist. Weiches Filament (TPU) geht nicht durch den Einzug und wird von
// Hand in den Schlauch geschoben. FW.resume: Spule ist im laufenden Druck leer, danach geht der Druck weiter.
enum { TAG_FW = 341 };
enum { FS_PICK, FS_OUT, FS_UNLOAD, FS_SOFTPULL, FS_PULL, FS_WHAT, FS_MAT, FS_COLOR, FS_INSERT, FS_PRELOAD, FS_SOFTPREP, FS_SOFTIN, FS_LOAD, FS_FLUSH, FS_FINISH, FS_RESUME, FS_DONE, FS_FAIL };
typedef struct {
  bool set;
  char type[16], sub[24], vendor[32], name[64], pd[40];
  uint32_t color;
} fw_fil_t;
static struct {
  bool on, resume, soft, hot, emptied; // hot: weiches Filament, die Düse wartet geheizt auf den Menschen
  int step, tool, retry;
  bool pd_keep, by_tag;       // by_tag: der U1 soll die Sorte vom Tag der Spule lesen (macht er erst beim Einstecken)
  uint32_t seq, since, tag_since;
  bool tag_wait;
  fw_fil_t old, neu;
  lv_obj_t *stat, *bar, *dots[3], *lamp, *next;
  lv_timer_t *timer;
  int dir;                    // Bewegung im Bild: 1 hinein, -1 heraus, 0 steht
} FW;

static fw_fil_t fw_seen[PDS_TOOLS]; // zuletzt bekannte Sorte je Kopf: der U1 vergisst sie, sobald eine Spule leer ist
static void fw_go(int step);
static void fw_again_cb(lv_event_t *e);
static bool fw_type_soft(const char *t) { return !strncasecmp(t, "TPU", 3) || !strncasecmp(t, "PEBA", 4) || !strncasecmp(t, "TPE", 3); }
static void fw_cmd(const char *fmt, ...) {
  char g[400];
  va_list a;
  va_start(a, fmt);
  vsnprintf(g, sizeof g, fmt, a);
  va_end(a);
  state_lock();
  FW.seq = g_state.done_seq;
  state_unlock();
  pds_log("spule: %s", g);
  mr_gcode_tag(TAG_FW, "%s", g);
}
static void fw_from_slot(fw_fil_t *f, const slot_t *s) {
  memset(f, 0, sizeof *f);
  if (!s->loaded || !s->type_raw[0]) return;
  f->set = true;
  snprintf(f->type, sizeof f->type, "%s", s->type_raw);
  snprintf(f->sub, sizeof f->sub, "%s", s->sub_raw);
  snprintf(f->vendor, sizeof f->vendor, "%s", s->vendor_raw[0] ? s->vendor_raw : "Generic");
  snprintf(f->name, sizeof f->name, "%s", s->material);
  f->color = s->color;
}
static void fw_watch(const state_t *st) {
  for (int i = 0; i < PDS_TOOLS; i++)
    if (st->slot[i].loaded && st->slot[i].type_raw[0]) fw_from_slot(&fw_seen[i], &st->slot[i]);
}
// PrintDock-Spule → Bezeichnungen, die der U1 kennt
static void fw_from_pd(fw_fil_t *f, const pd_spool_t *p) {
  memset(f, 0, sizeof *f);
  f->set = true;
  size_t bl = 0;
  snprintf(f->type, sizeof f->type, "PLA");
  for (int i = 0; fe_types[i]; i++) {
    size_t l = strlen(fe_types[i]);
    if (l > bl && !strncasecmp(p->material, fe_types[i], l)) bl = l, snprintf(f->type, sizeof f->type, "%s", fe_types[i]);
  }
  snprintf(f->vendor, sizeof f->vendor, "Generic");
  for (int i = 0; fe_vendors[i]; i++)
    if (!strncasecmp(p->brand, fe_vendors[i], strlen(fe_vendors[i]))) snprintf(f->vendor, sizeof f->vendor, "%s", fe_vendors[i]);
  const char *subs[16];
  int n = fe_subtypes(f->vendor, f->type, subs);
  snprintf(f->sub, sizeof f->sub, "%s", subs[0]);
  const char *rest = p->material + (bl < strlen(p->material) ? bl : 0);
  while (*rest == ' ') rest++;
  for (int i = 0; i < n; i++)
    if (subs[i][0] && !strncasecmp(rest, subs[i], strlen(subs[i]) < 4 ? strlen(subs[i]) : 4)) snprintf(f->sub, sizeof f->sub, "%s", subs[i]);
  snprintf(f->name, sizeof f->name, "%.31s %.31s", p->material, p->color_name);
  snprintf(f->pd, sizeof f->pd, "%s", p->id);
  f->color = p->color;
}
// Sorte am U1 eintragen; er wählt danach die Temperatur zum Laden
static void fw_apply(void) {
  if (!FW.neu.set) return;
  state_lock();
  slot_t s = g_state.slot[FW.tool];
  state_unlock();
  if (s.official) return; // kommt vom Tag der Spule, lässt sich nicht ändern
  if (!strcmp(s.type_raw, FW.neu.type) && !strcmp(s.sub_raw, FW.neu.sub) && !strcmp(s.vendor_raw, FW.neu.vendor) && s.color == FW.neu.color) return;
  mr_gcode("SET_PRINT_FILAMENT_CONFIG CONFIG_EXTRUDER=%d VENDOR=%s FILAMENT_TYPE=%s FILAMENT_SUBTYPE=%s FILAMENT_COLOR_RGBA=%06lXFF", FW.tool, FW.neu.vendor,
           FW.neu.type, FW.neu.sub, (unsigned long)(FW.neu.color & 0xFFFFFF));
}

// ---- Bild: Spule → Einzug → Kopf, Punkte zeigen die Laufrichtung
static const pkt_t fw_weg[] = { { 60, 16 }, { 76, 13.5f }, { 92, 13 }, { 106, 16 }, { 118, 22 }, { 127, 31 }, { 133, 42 }, { 136, 54 }, { 136, 124 } };
#define FW_WEG ((int)(sizeof fw_weg / sizeof *fw_weg))
static void fw_dot_anim(void *o, int32_t v) { // v 0..1000 entlang des Wegs
  float l[FW_WEG], g = 0;
  for (int i = 1; i < FW_WEG; i++) g += l[i] = hypotf(fw_weg[i].x - fw_weg[i - 1].x, fw_weg[i].y - fw_weg[i - 1].y);
  float r = g * v / 1000;
  int i = 1;
  while (i < FW_WEG - 1 && r > l[i]) r -= l[i++];
  float t = r / l[i];
  lv_obj_set_pos(o, (int)(fw_weg[i - 1].x + (fw_weg[i].x - fw_weg[i - 1].x) * t) - 4, (int)(fw_weg[i - 1].y + (fw_weg[i].y - fw_weg[i - 1].y) * t) - 4);
}
static lv_obj_t *fw_shape(lv_obj_t *p, int x, int y, int w, int h, int rad, uint32_t c, uint32_t border) {
  lv_obj_t *o = box(p);
  lv_obj_set_pos(o, x, y);
  lv_obj_set_size(o, w, h);
  lv_obj_set_style_radius(o, rad, 0);
  lv_obj_set_style_bg_color(o, C(c), 0);
  lv_obj_set_style_bg_opa(o, LV_OPA_COVER, 0);
  if (border) {
    lv_obj_set_style_border_color(o, C(border), 0);
    lv_obj_set_style_border_width(o, 2, 0);
  }
  return o;
}
static void fw_scene(lv_obj_t *parent, uint32_t color, bool spool, bool hot, int dir) {
  lv_obj_t *s = card(parent);
  lv_obj_set_size(s, 172, 204);
  FW.dir = dir;
  bool by_hand = FW.soft;
  bild_t *b;
  bild_neu(s, 172, 204, &b);
  bild_spule(b, 10, 8, 100, color, .75f, !spool);
  bild_linie(b, fw_weg, FW_WEG, 6, C_SPUR); // Schlauch
  bild_linie(b, fw_weg, FW_WEG, 3, farbe_mix(color, 0, 22));
  FW.lamp = NULL;
  if (!by_hand) {
    bild_quader(b, 136, 42, 22, 22, 24, C_TEIL);
    bild_ellipse(b, 136, 53, 5, 3, C_TINTE);
    bild_linie(b, (pkt_t[]){ { 136, 42 }, { 136, 53 } }, 2, 3, farbe_mix(color, 0, 22));
    FW.lamp = fw_shape(s, 142, 68, 9, 9, LV_RADIUS_CIRCLE, C_LINIE, 0);
  }
  zeichne_kopf(b, 136, 120, 24, hot);
  if (FW.step == FS_PULL) { // Spule zurückdrehen: Pfeil gegen den Uhrzeigersinn um die Vorderseite
    pkt_t w[14];
    for (int i = 0; i < 14; i++) {
      float a = (185 - i * 7.5f) / 57.29578f;
      w[i] = (pkt_t){ 48.4f + 50 * .866f * cosf(a), 71 + 50 * sinf(a) + 25 * cosf(a) };
    }
    bild_pfeil(b, w, 14, 6, C_AKZENT);
  }
  char t[24];
  snprintf(t, sizeof t, "Spule %d", FW.tool + 1);
  lv_obj_set_pos(label(s, t, &kz_13b, C_TINTE), 10, 138);
  lv_obj_set_pos(label(s, FW.tool < 2 ? "linke Seite" : "rechte Seite", &kz_12, C_MATT), 10, 154);
  lv_obj_t *l = label(s, by_hand ? "Schlauch" : "Einzug", &kz_12, C_MATT);
  lv_obj_align(l, LV_ALIGN_TOP_RIGHT, -56, 114);
  snprintf(t, sizeof t, "Kopf %d", FW.tool + 1);
  lv_obj_align(label(s, t, &kz_13b, C_TINTE), LV_ALIGN_TOP_RIGHT, -62, 176);
  if (hot) lv_obj_align(label(s, "heiß!", &kz_13b, C_HEISS), LV_ALIGN_TOP_RIGHT, -122, 176);
  if (dir)
    for (int i = 0; i < 3; i++) {
      lv_obj_t *d = fw_shape(s, 0, 0, 9, 9, LV_RADIUS_CIRCLE, C_AKZENT, C_FLAECHE);
      lv_obj_set_style_border_width(d, 1, 0);
      lv_anim_t a;
      lv_anim_init(&a);
      lv_anim_set_var(&a, d);
      lv_anim_set_exec_cb(&a, fw_dot_anim);
      lv_anim_set_values(&a, dir > 0 ? 0 : 1000, dir > 0 ? 1000 : 0);
      lv_anim_set_duration(&a, 1800);
      lv_anim_set_delay(&a, (uint32_t)i * 600);
      lv_anim_set_repeat_count(&a, LV_ANIM_REPEAT_INFINITE);
      lv_anim_start(&a);
      fw_dot_anim(d, dir > 0 ? i * 330 : 1000 - i * 330);
    }
}
static lv_obj_t *fw_wrap(lv_obj_t *p, const char *t, const lv_font_t *f, uint32_t c) {
  lv_obj_t *l = label(p, t, f, c);
  lv_obj_set_width(l, lv_pct(100));
  lv_label_set_long_mode(l, LV_LABEL_LONG_WRAP);
  return l;
}
// Bild links, Überschrift, Anweisung und kleiner Hinweis rechts
static lv_obj_t *fw_page(const char *head, const char *text, const char *hint, uint32_t color, bool spool, bool hot, int dir) {
  lv_obj_t *r = row(OV.body, 14);
  fw_scene(r, color, spool, hot, dir);
  lv_obj_t *c = col(r, 8);
  lv_obj_set_flex_grow(c, 1);
  fw_wrap(c, head, &kz_18b, C_TINTE);
  fw_wrap(c, text, &kz_15b, C_TINTE);
  if (hint) fw_wrap(c, hint, &kz_13, C_MATT);
  FW.stat = fw_wrap(c, "", &kz_13b, C_AKZENT);
  return c;
}
static lv_obj_t *fw_btn(const char *t, btn_kind_t k, lv_event_cb_t cb) {
  lv_obj_t *b = button(OV.foot, t, k, cb, NULL);
  lv_obj_set_flex_grow(b, 1);
  return b;
}

// ---- Knöpfe
static void fw_close_cb(lv_event_t *e) { ov_close(e); }
static void fw_out_cb(lv_event_t *e) {
  (void)e;
  if (FW.soft) fw_cmd("AUTO_FEEDING EXTRUDER=%d UNLOAD=1 STAGE=prepare", FW.tool);
  else fw_cmd("AUTO_FEEDING EXTRUDER=%d UNLOAD=1", FW.tool);
  fw_go(FS_UNLOAD);
}
static void fw_softpull_cb(lv_event_t *e) {
  (void)e;
  FW.hot = false;
  FW.emptied = true;
  fw_cmd("AUTO_FEEDING EXTRUDER=%d UNLOAD=1 STAGE=doing", FW.tool);
  fw_go(FS_UNLOAD);
}
static void fw_isout_cb(lv_event_t *e) {
  (void)e;
  fw_go(FW.resume ? FS_INSERT : FS_WHAT);
}
static void fw_insert(void) { // Auswahl steht: Einzug passend einstellen und zum Einstecken
  state_lock();
  feed_t f = g_state.feed[FW.tool];
  state_unlock();
  FW.soft = fw_type_soft(FW.neu.type) || !f.present;
  if (!FW.soft) {
    if (f.auto_off) mr_gcode("AUTO_FEEDING EXTRUDER=%d AUTO=1", FW.tool);
    fw_go(FS_INSERT);
    return;
  }
  if (f.present && !f.auto_off) mr_gcode("AUTO_FEEDING EXTRUDER=%d AUTO=0", FW.tool);
  fw_apply();
  fw_cmd("MANUAL_FEEDING EXTRUDER=%d STAGE=prepare", FW.tool);
  fw_go(FS_SOFTPREP);
}
static void fw_same_cb(lv_event_t *e) {
  (void)e;
  FW.neu = FW.old;
  FW.by_tag = false;
  FW.pd_keep = true;
  fw_insert();
}
static void fw_tag_cb(lv_event_t *e) {
  (void)e;
  memset(&FW.neu, 0, sizeof FW.neu);
  FW.pd_keep = false;
  FW.by_tag = true;
  fw_insert();
}
static void fw_pd_cb(lv_event_t *e) {
  int i = (int)(intptr_t)lv_event_get_user_data(e);
  if (!SP || i >= SP->nspools) return;
  fw_from_pd(&FW.neu, &SP->spools[i]);
  FW.by_tag = false;
  FW.pd_keep = false;
  fw_insert();
}
static void fw_other_cb(lv_event_t *e) {
  (void)e;
  memset(&FW.neu, 0, sizeof FW.neu);
  FW.pd_keep = FW.by_tag = false;
  fw_go(FS_MAT);
}
static void fw_mat_cb(lv_event_t *e) {
  snprintf(FW.neu.type, sizeof FW.neu.type, "%s", (const char *)lv_event_get_user_data(e));
  snprintf(FW.neu.vendor, sizeof FW.neu.vendor, "Generic");
  FW.neu.sub[0] = 0;
  snprintf(FW.neu.name, sizeof FW.neu.name, "%s", FW.neu.type);
  fw_go(FS_COLOR);
}
static void fw_load(void);
static void fw_color_cb(lv_event_t *e) {
  FW.neu.color = (uint32_t)(uintptr_t)lv_event_get_user_data(e);
  FW.neu.set = true;
  state_lock();
  bool in = !strcmp(g_state.feed[FW.tool].state, "preload_finish");
  state_unlock();
  if (in && !fw_type_soft(FW.neu.type)) fw_load(); // Tag war nicht lesbar, das Filament steckt schon
  else fw_insert();
}
static void fw_back_cb(lv_event_t *e) {
  (void)e;
  state_lock();
  bool in = g_state.feed[FW.tool].detected;
  state_unlock();
  fw_go(FW.step == FS_COLOR || in ? FS_MAT : FS_WHAT);
}
static void fw_softin_cb(lv_event_t *e) {
  (void)e;
  FW.hot = false;
  fw_cmd("MANUAL_FEEDING EXTRUDER=%d STAGE=extrude\nMANUAL_FEEDING EXTRUDER=%d STAGE=flush", FW.tool, FW.tool);
  fw_go(FS_LOAD);
}
static void fw_flush_cb(lv_event_t *e) {
  (void)e;
  fw_cmd("MANUAL_FEEDING EXTRUDER=%d STAGE=flush", FW.tool);
  fw_go(FS_LOAD);
}
static void fw_flushed_cb(lv_event_t *e) {
  (void)e;
  FW.hot = false;
  fw_cmd("MANUAL_FEEDING EXTRUDER=%d STAGE=finish", FW.tool);
  fw_go(FS_FINISH);
}
static void fw_load(void) {
  state_lock();
  slot_t s = g_state.slot[FW.tool];
  state_unlock();
  if (s.official || (FW.by_tag && s.loaded)) { // was auf dem Tag steht, gilt
    char pd[40];
    snprintf(pd, sizeof pd, "%s", FW.neu.pd);
    fw_from_slot(&FW.neu, &s);
    snprintf(FW.neu.pd, sizeof FW.neu.pd, "%s", pd);
  }
  fw_apply();
  fw_cmd("AUTO_FEEDING EXTRUDER=%d LOAD=1", FW.tool);
  fw_go(FS_LOAD);
}
static void fw_empty_cb(lv_event_t *e) {
  if (SP && SP->online && pd_spool_at(FW.tool) >= 0) {
    char k[8];
    snprintf(k, sizeof k, "T%d", FW.tool);
    data_pd_assign(k, NULL);
  }
  ov_close(e);
}
static void fw_retry_cb(lv_event_t *e) {
  if (FW.retry == FS_LOAD) fw_load();
  else if (FW.retry == FS_OUT) fw_out_cb(e);
  else if (FW.retry == FS_SOFTPREP) fw_insert();
  else fw_go(FW.retry);
}
static void fw_resume_cb(lv_event_t *e) {
  if (cur_exc.index == FW.tool && (cur_exc.id == 523 || cur_exc.id == 525)) exc_clear();
  pz_resume();
  ov_close(e);
}
static bool resume_old(int t) { return FW.resume && fw_seen[t].set; }
static void fw_pick(int t) {
  state_lock();
  slot_t s = g_state.slot[t];
  feed_t f = g_state.feed[t];
  bool head = !g_state.runout[t], exist = g_state.slot[t].exist;
  state_unlock();
  FW.tool = t;
  fw_from_slot(&FW.old, &s);
  if (!FW.old.set && resume_old(t)) FW.old = fw_seen[t];
  FW.soft = s.soft || !f.present;
  if (FW.resume) {
    FW.neu = FW.old;
    fw_go(f.detected ? FS_PULL : FS_INSERT);
  } else if (!exist) fw_go(FS_WHAT);
  else if (!head && f.detected) fw_go(FS_PULL); // nur vorgeschoben, noch nicht im Kopf: lässt sich einfach herausziehen
  else fw_go(FS_OUT);
}
static void fw_pick_cb(lv_event_t *e) { fw_pick((int)(intptr_t)lv_event_get_user_data(e)); }

static const char *fw_error(int *retry) { // Fehler des Einzugs in Klartext, *retry: womit es weitergeht
  state_lock();
  feed_t f = g_state.feed[FW.tool];
  state_unlock();
  const char *x = f.err;
  if (!strcmp(x, "residual_filament")) {
    *retry = FS_OUT;
    return "Im Kopf steckt noch ein Rest vom alten Filament. Der muss zuerst raus. Zieh das neue Filament wieder heraus und tippe auf „Weiter“.";
  }
  if (!strcmp(x, "no_filament")) {
    *retry = FW.soft ? FS_SOFTPREP : FS_PULL;
    return "Der Einzug findet das Filament nicht. Zieh es heraus, schneide das Ende gerade ab und stecke es noch einmal bis zum Anschlag hinein.";
  }
  if (!strcmp(x, "wheel_speed") || !strcmp(x, "motor_speed") || !strcmp(x, "timeout") || !strcmp(x, "distance") || !strcmp(x, "move_extrude"))
    return "Das Filament kommt nicht durch. Schau nach, ob die Spule sich frei dreht und nichts verknotet ist. Hilft das nicht, ist vielleicht die Düse verstopft.";
  if (!strcmp(x, "heat")) return "Die Düse ist nicht warm geworden. Drucker einmal aus- und einschalten.";
  if (!strncmp(x, "move", 4)) return "Der Kopf konnte nicht fahren. Schau nach, ob etwas im Weg liegt.";
  return "Das hat nicht geklappt. Versuch es noch einmal.";
}

static int fw_stage(int step) { // für „Schritt x von 4“; 0 = nicht zählen
  switch (step) {
    case FS_OUT: case FS_UNLOAD: case FS_SOFTPULL: case FS_PULL: return 1;
    case FS_WHAT: case FS_MAT: case FS_COLOR: return 2;
    case FS_INSERT: case FS_PRELOAD: case FS_SOFTPREP: case FS_SOFTIN: return 3;
    case FS_LOAD: case FS_FLUSH: case FS_FINISH: return 4;
  }
  return 0;
}
static void fw_go(int step) {
  FW.step = step;
  FW.since = lv_tick_get();
  FW.tag_wait = false;
  FW.stat = FW.lamp = FW.next = NULL;
  lv_obj_clean(OV.body);
  lv_obj_clean(OV.foot);
  lv_obj_scroll_to_y(OV.body, 0, LV_ANIM_OFF);
  char t[320], h[64];
  int st = fw_stage(step);
  if (FW.resume) snprintf(h, sizeof h, "Kopf %d: neue Spule", FW.tool + 1);
  else if (st) snprintf(h, sizeof h, "Spule wechseln, Schritt %d von 4", st);
  else snprintf(h, sizeof h, "Spule wechseln");
  lv_label_set_text(OV.title, h);
  uint32_t oc = FW.old.set ? FW.old.color : C_SPUR, nc = FW.neu.set ? FW.neu.color : C_SPUR;
  switch (step) {
    case FS_PICK: {
      fw_wrap(OV.body, "Welche Spule möchtest du wechseln?", &kz_18b, C_TINTE);
      fw_wrap(OV.body, "1 und 2 sitzen links am Drucker, 3 und 4 rechts.", &kz_13, C_MATT);
      lv_obj_t *r = row(OV.body, 8);
      state_t s;
      state_lock();
      memcpy(&s, &g_state, sizeof s);
      state_unlock();
      for (int i = 0; i < PDS_TOOLS; i++) {
        const slot_t *sl = &s.slot[i];
        bool full = sl->loaded && sl->exist;
        lv_obj_t *k = card(r);
        lv_obj_set_flex_grow(k, 1);
        lv_obj_set_width(k, 0);
        lv_obj_set_height(k, 146);
        lv_obj_set_flex_flow(k, LV_FLEX_FLOW_COLUMN);
        lv_obj_set_flex_align(k, LV_FLEX_ALIGN_CENTER, LV_FLEX_ALIGN_CENTER, LV_FLEX_ALIGN_CENTER);
        lv_obj_set_style_pad_row(k, 2, 0);
        lv_obj_add_flag(k, LV_OBJ_FLAG_CLICKABLE);
        lv_obj_add_style(k, &st_btn_pr, LV_STATE_PRESSED);
        lv_obj_add_event_cb(k, fw_pick_cb, LV_EVENT_CLICKED, (void *)(intptr_t)i);
        bild_t *b;
        bild_neu(k, 76, 87, &b);
        int g = spool_rest(&s, i);
        bild_spule(b, 0, 0, 76, full ? sl->color : C_SPUR, g < 0 ? .7f : g / 1000.f, !full);
        snprintf(t, sizeof t, "Spule %d", i + 1);
        label(k, t, &kz_15b, C_TINTE);
        lv_obj_t *l = label(k, full ? sl->material : "leer", &kz_13, C_MATT);
        lv_obj_set_width(l, lv_pct(100));
        lv_label_set_long_mode(l, LV_LABEL_LONG_DOT);
        lv_obj_set_style_text_align(l, LV_TEXT_ALIGN_CENTER, 0);
      }
      fw_btn("Abbrechen", B_NORMAL, fw_close_cb);
      break;
    }
    case FS_OUT:
      fw_page("Altes Filament raus", "Der Drucker heizt die Düse und schiebt das alte Filament heraus. Das dauert etwa ein bis zwei Minuten.",
              "Hände aus dem Drucker und Tür zu, der Kopf bewegt sich.", oc, true, false, 0);
      fw_btn("Abbrechen", B_NORMAL, fw_close_cb);
      fw_btn("Los geht's", B_GO, fw_out_cb);
      break;
    case FS_UNLOAD:
      fw_page("Bitte warten", "Das alte Filament kommt raus. Du musst gerade nichts tun.", NULL, oc, true, true, -1);
      break;
    case FS_SOFTPULL:
      fw_page("Jetzt leicht ziehen", "Das Filament ist weich, der Drucker braucht deine Hilfe: Tippe auf „Ich ziehe“ und zieh es dabei langsam aus dem Schlauch.",
              "Nicht an die Düse fassen, sie ist heiß.", oc, true, true, -1);
      fw_btn("Ich ziehe", B_GO, fw_softpull_cb);
      break;
    case FS_PULL:
      if (FW.soft) {
        fw_page("Alte Spule abnehmen", "Zieh das Filament ganz aus dem Schlauch und nimm die Spule ab.", "Das Ende gleich an der Spule festklemmen, sonst verknotet es sich.", oc, true, false, -1);
        fw_btn("Ist draußen", B_GO, fw_isout_cb);
      } else {
        fw_page("Alte Spule abnehmen", "Dreh die Spule zurück, bis das Filament ganz aus dem Einzug ist. Dann nimm sie ab.",
                "Das Ende gleich an der Spule festklemmen, sonst verknotet es sich. Hier geht es von selbst weiter.", oc, true, false, -1);
        fw_btn("Abbrechen", B_NORMAL, fw_close_cb);
      }
      break;
    case FS_WHAT: {
      snprintf(t, sizeof t, "Häng die neue Spule auf Halter %d. Was ist drauf?", FW.tool + 1);
      fw_wrap(OV.body, t, &kz_18b, C_TINTE);
      lv_obj_t *it;
      if (FW.old.set) {
        snprintf(t, sizeof t, "wieder %s", FW.old.name);
        it = list_item(OV.body, NULL, ICON_SPOOL, "Das Gleiche wie vorher", t, "", C_MATT, fw_same_cb, NULL);
        lv_obj_set_style_bg_color(lv_obj_get_child(it, 0), C(FW.old.color), 0);
        lv_obj_clean(lv_obj_get_child(it, 0));
      }
      list_item(OV.body, NULL, ICON_OK, "Original-Spule von Snapmaker", "erkennt der Drucker selbst", "", C_MATT, fw_tag_cb, NULL);
      list_item(OV.body, NULL, ICON_EDIT, "Etwas anderes", "Material und Farbe selbst antippen", "", C_MATT, fw_other_cb, NULL);
      if (SP && SP->online && SP->nspools) {
        overline(OV.body, "Spulen aus PrintDock");
        for (int i = 0; i < SP->nspools; i++) {
          const pd_spool_t *p = &SP->spools[i];
          char a[96], c[120];
          snprintf(a, sizeof a, "%s%s%s", p->material, p->color_name[0] ? " " : "", p->color_name);
          snprintf(c, sizeof c, "%s%s%d g übrig", p->brand, p->brand[0] ? " · " : "", p->remaining);
          it = list_item(OV.body, NULL, ICON_SPOOL, a, c, p->nr, C_MATT, fw_pd_cb, (void *)(intptr_t)i);
          lv_obj_set_style_bg_color(lv_obj_get_child(it, 0), C(p->color), 0);
          lv_obj_clean(lv_obj_get_child(it, 0));
        }
      }
      fw_btn("Halter leer lassen", B_NORMAL, fw_empty_cb);
      break;
    }
    case FS_MAT: {
      fw_wrap(OV.body, "Welches Material steht auf der Spule?", &kz_18b, C_TINTE);
      lv_obj_t *g = row(OV.body, 8);
      lv_obj_set_flex_flow(g, LV_FLEX_FLOW_ROW_WRAP);
      lv_obj_set_style_pad_row(g, 8, 0);
      for (int i = 0; fe_types[i]; i++) {
        lv_obj_t *b = button(g, fe_types[i], B_NORMAL, fw_mat_cb, (void *)fe_types[i]);
        lv_obj_set_size(b, 108, 44);
      }
      fw_btn("Zurück", B_NORMAL, fw_back_cb);
      break;
    }
    case FS_COLOR: {
      fw_wrap(OV.body, "Welche Farbe kommt am ehesten hin?", &kz_18b, C_TINTE);
      lv_obj_t *g = row(OV.body, 8);
      lv_obj_set_flex_flow(g, LV_FLEX_FLOW_ROW_WRAP);
      lv_obj_set_style_pad_row(g, 8, 0);
      for (int i = 0; i < 16; i++) {
        lv_obj_t *b = fw_shape(g, 0, 0, 49, 62, 10, fe_colors[i], C_LINIE);
        lv_obj_add_flag(b, LV_OBJ_FLAG_CLICKABLE);
        lv_obj_add_event_cb(b, fw_color_cb, LV_EVENT_CLICKED, (void *)(uintptr_t)fe_colors[i]);
      }
      fw_btn("Zurück", B_NORMAL, fw_back_cb);
      break;
    }
    case FS_INSERT:
      if (FW.resume) snprintf(t, sizeof t, "Häng eine neue Spule %s auf Halter %d und schieb das Ende in den Einzug, bis er es greift.", FW.old.set ? FW.old.name : "mit demselben Filament", FW.tool + 1);
      else snprintf(t, sizeof t, "Schieb das Ende in den Einzug von Halter %d, bis er es greift und von selbst zieht.", FW.tool + 1);
      fw_page("Neues Filament einstecken", t, FW.resume ? "Gleiches Material und gleiche Farbe wie vorher. Schneid das Ende vorher gerade ab." : "Schneid das Ende vorher gerade ab. Hier geht es von selbst weiter.", nc, true, false, 1);
      fw_btn("Abbrechen", B_NORMAL, fw_close_cb);
      break;
    case FS_PRELOAD:
      fw_page("Super, es zieht", "Loslassen genügt. Der Drucker holt das Filament bis zum Kopf.", "Achte nur darauf, dass die Spule sich frei dreht.", nc, true, false, 1);
      break;
    case FS_SOFTPREP:
      fw_page("Bitte warten", "Der Kopf fährt an seinen Platz.", NULL, nc, true, false, 0);
      break;
    case FS_SOFTIN:
      fw_page("Von Hand einschieben", "Zieh am Einzug den Schlauch ab und schieb das Filament direkt in den Schlauch, bis es am Kopf ansteht.",
              "Weiches Filament bleibt im Einzug stecken, darum geht es hier von Hand.", nc, true, false, 1);
      fw_btn("Abbrechen", B_NORMAL, fw_close_cb);
      fw_btn("Steckt drin", B_GO, fw_softin_cb);
      break;
    case FS_LOAD:
      fw_page("Bitte warten", "Die Düse wird heiß und das neue Filament läuft hinein. Du musst gerade nichts tun.", "Hände aus dem Drucker und Tür zu.", nc, true, true, 1);
      break;
    case FS_FLUSH:
      fw_page("Kommt die richtige Farbe?", "Unten aus der Düse soll jetzt nur noch das neue Filament kommen.", "Nicht an die Düse fassen, sie ist heiß.", nc, true, true, 1);
      fw_btn("Noch einmal spülen", B_NORMAL, fw_flush_cb);
      fw_btn("Ja, passt", B_GO, fw_flushed_cb);
      break;
    case FS_FINISH:
      fw_page("Gleich fertig", "Die Düse kühlt wieder ab.", NULL, nc, true, false, 0);
      break;
    case FS_RESUME:
      fw_page("Es kann weitergehen", "Das neue Filament ist da. Der Druck läuft genau an der Stelle weiter.", "Klebt noch ein Faden an der Düse, erst wegnehmen. Vorsicht, heiß.", nc, true, true, 0);
      fw_btn("Weiter drucken", B_GO, fw_resume_cb);
      break;
    case FS_DONE: {
      lv_obj_t *c = fw_page("Fertig!", "", NULL, nc, true, false, 0);
      snprintf(t, sizeof t, "Kopf %d druckt jetzt mit %s.", FW.tool + 1, FW.neu.name[0] ? FW.neu.name : "dem neuen Filament");
      lv_label_set_text(lv_obj_get_child(c, 1), t);
      fw_btn("Noch eine wechseln", B_NORMAL, fw_again_cb);
      fw_btn("Fertig", B_GO, fw_close_cb);
      break;
    }
    case FS_FAIL:
      break;
  }
}
static void fw_fail(int retry) {
  FW.retry = retry;
  const char *why = fw_error(&FW.retry);
  char msg[320];
  snprintf(msg, sizeof msg, "%s", why);
  FW.hot = false;
  fw_go(FS_FAIL);
  fw_page("Da hakt es", msg, NULL, FW.neu.set ? FW.neu.color : FW.old.set ? FW.old.color : C_SPUR, true, false, 0);
  fw_btn("Aufhören", B_NORMAL, fw_close_cb);
  fw_btn(FW.retry == FS_OUT ? "Weiter" : "Noch einmal", B_GO, fw_retry_cb);
}
static void fw_done(void) {
  fw_apply(); // falls der U1 die Angaben unterwegs zurückgesetzt hat
  if (SP && SP->online && !FW.pd_keep) {
    char k[8];
    snprintf(k, sizeof k, "T%d", FW.tool);
    if (FW.neu.pd[0]) data_pd_assign(k, FW.neu.pd);
    else if (pd_spool_at(FW.tool) >= 0) data_pd_assign(k, NULL); // die alte Spule hängt nicht mehr dran
  }
  fw_go(FS_DONE);
}
static bool fw_working(void) { // Display wach halten
  if (!FW.on || !OV.root || OV.kind != 14) return false;
  return FW.step != FS_PICK && FW.step != FS_DONE && lv_tick_elaps(FW.since) < 1200000;
}
static void fw_tick(lv_timer_t *tm) {
  if (!OV.root || OV.kind != 14) { // Fenster zu
    if (FW.hot) mr_gcode(FW.step == FS_SOFTPULL ? "AUTO_FEEDING EXTRUDER=%d UNLOAD=1 STAGE=cancel" : "MANUAL_FEEDING EXTRUDER=%d STAGE=cancel", FW.tool);
    FW.on = FW.hot = false;
    FW.timer = NULL;
    lv_timer_delete(tm);
    return;
  }
  state_lock();
  feed_t f = g_state.feed[FW.tool];
  heater_t x = g_state.ext[FW.tool];
  uint32_t seq = g_state.done_seq;
  bool mine = seq != FW.seq && g_state.done_tag == TAG_FW, ok = g_state.done_ok;
  state_unlock();
  if (FW.lamp) lv_obj_set_style_bg_color(FW.lamp, C(strstr(f.state, "fail") ? C_FEHL : f.detected ? 0x8CE0A0 : C_LINIE), 0);
  if (FW.stat && (FW.step == FS_UNLOAD || FW.step == FS_LOAD)) {
    char t[64] = "";
    if (strstr(f.state, "homing") || strstr(f.state, "picking") || strstr(f.state, "prepare")) snprintf(t, sizeof t, "Der Kopf wird geholt …");
    else if (x.target > 0 && x.temp < x.target - 4) snprintf(t, sizeof t, "Düse heizt: %.0f von %.0f °C", x.temp, x.target);
    else if (strstr(f.state, "flush")) snprintf(t, sizeof t, "Neue Farbe wird durchgespült …");
    else snprintf(t, sizeof t, FW.step == FS_LOAD ? "Filament läuft …" : "Filament kommt raus …");
    lv_label_set_text(FW.stat, t);
  }
  uint32_t el = lv_tick_elaps(FW.since);
  if (mine) FW.seq = seq;
  switch (FW.step) {
    case FS_UNLOAD:
      if (!mine) break;
      if (!ok) fw_fail(FS_OUT);
      else if (FW.soft && !FW.emptied) FW.hot = true, fw_go(FS_SOFTPULL);
      else fw_go(FS_PULL);
      break;
    case FS_PULL:
      if (!FW.soft && !f.detected && el > 800) fw_go(FW.resume ? FS_INSERT : FS_WHAT);
      break;
    case FS_INSERT:
      if (f.detected && el > 800) fw_go(FS_PRELOAD);
      break;
    case FS_PRELOAD:
      if (!strcmp(f.state, "preload_finish") || !strcmp(f.state, "load_finish")) {
        if (FW.by_tag) { // der Tag wird während des Einziehens gelesen; etwas Zeit lassen
          state_lock();
          bool known = g_state.slot[FW.tool].loaded && g_state.slot[FW.tool].type_raw[0];
          state_unlock();
          if (!known) {
            if (!FW.tag_wait) FW.tag_wait = true, FW.tag_since = lv_tick_get();
            if (lv_tick_elaps(FW.tag_since) < 8000) break;
            FW.by_tag = false;
            toast("Die Spule hat keinen lesbaren Tag, bitte selbst auswählen");
            snprintf(FW.neu.vendor, sizeof FW.neu.vendor, "Generic");
            fw_go(FS_MAT);
            break;
          }
        }
        if (FW.resume) {
          fw_apply(); // gleiche Sorte wieder eintragen, sonst lädt der U1 mit Standardtemperatur
          fw_go(FS_RESUME);
        } else fw_load();
      } else if (!strcmp(f.state, "preload_fail") && el > 1500) fw_fail(FS_PULL);
      else if (!f.detected && el > 3000) fw_go(FS_INSERT);
      else if (el > 90000) fw_fail(FS_PULL);
      break;
    case FS_SOFTPREP:
      if (!mine) break;
      if (!ok) fw_fail(FS_SOFTPREP);
      else FW.hot = true, fw_go(FS_SOFTIN);
      break;
    case FS_LOAD:
      if (!mine) break;
      if (!ok) fw_fail(FW.soft ? FS_SOFTPREP : FS_LOAD);
      else if (FW.soft) FW.hot = true, fw_go(FS_FLUSH);
      else fw_done();
      break;
    case FS_FINISH:
      if (mine) fw_done();
      break;
  }
  if (FW.hot && el > 600000) ov_close(NULL); // niemand da: Düse nicht ewig heiß lassen
}
static void fw_start(int tool, bool resume) {
  if (!resume) {
    if (busy_now()) return;
    state_lock();
    bool idle = g_state.klippy == KLIPPY_READY && (!g_state.main_state[0] || !strcmp(g_state.main_state, "IDLE"));
    state_unlock();
    if (!idle || M.running) {
      toast("Der Drucker ist gerade beschäftigt");
      return;
    }
  }
  lv_timer_t *old = FW.timer;
  memset(&FW, 0, sizeof FW);
  FW.on = true;
  FW.resume = resume;
  FW.timer = old ? old : lv_timer_create(fw_tick, 250, NULL);
  ov_open(14, "Spule wechseln", true);
  if (tool >= 0) fw_pick(tool);
  else fw_go(FS_PICK);
}
static void fw_again_cb(lv_event_t *e) {
  (void)e;
  fw_start(-1, false);
}
static void fw_open_cb(lv_event_t *e) {
  (void)e;
  fw_start(-1, false);
}
static int fw_runout_tool;
static void fw_runout_do(void) { fw_start(fw_runout_tool, true); }
// Spule im Druck leer: kann der Assistent helfen? (Einzug vorhanden und an)
static bool fw_can_refill(const state_t *st, int t) {
  return t >= 0 && t < PDS_TOOLS && st->job == JOB_PAUSED && st->runout[t] && st->feed[t].present && !st->feed[t].auto_off && !st->slot[t].soft;
}

static void u1_messages(const state_t *st) {
  // erledigte Meldungen vergessen, damit sie beim nächsten Mal wieder erscheinen
  for (int i = 0; i < exc_seen_n;) {
    bool still = false;
    for (int k = 0; k < st->nexc; k++)
      if (st->exc[k].id == exc_seen[i].id && st->exc[k].index == exc_seen[i].index && st->exc[k].code == exc_seen[i].code) still = true;
    if (!still) exc_seen[i] = exc_seen[--exc_seen_n];
    else i++;
  }
  if (dlg) return;
  for (int k = 0; k < st->nexc; k++) {
    if (exc_was_seen(&st->exc[k])) continue;
    // Druckplatte fehlt/liegt noch: dafür hat der laufende Ablauf einen eigenen Dialog mit „Weiter“
    if (M.running && st->exc[k].id == 530 && (st->exc[k].code == 10 || st->exc[k].code == 11 || st->exc[k].code == 17)) {
      if (exc_seen_n < 8) exc_seen[exc_seen_n++] = st->exc[k];
      cur_exc = st->exc[k];
      exc_clear();
      continue;
    }
    // Der Assistent zeigt Fehler des Einzugs selbst, verständlicher
    if (FW.on && !FW.resume && (st->exc[k].id == 525 || st->exc[k].id == 523)) {
      if (exc_seen_n < 8) exc_seen[exc_seen_n++] = st->exc[k];
      cur_exc = st->exc[k];
      exc_clear();
      continue;
    }
    if (exc_seen_n < 8) exc_seen[exc_seen_n++] = st->exc[k];
    cur_exc = st->exc[k];
    if (cur_exc.id == 523 && cur_exc.code == 0 && fw_can_refill(st, cur_exc.index)) { // Spule leer
      fw_runout_tool = cur_exc.index;
      char w[200];
      snprintf(w, sizeof w, "Die Spule an Kopf %d ist leer. Der Druck wartet, bis eine neue drin ist.", fw_runout_tool + 1);
      alarm_show(false, "Spule leer", w);
      confirm_ex("Spule leer", w, "Neue Spule einlegen", B_GO, fw_runout_do, "Später", NULL);
      return;
    }
    char t[260];
    snprintf(t, sizeof t, "%s\n\nCode %04d-%04d-%04d", cur_exc.msg[0] ? cur_exc.msg : "Ohne Beschreibung", cur_exc.id, cur_exc.index, cur_exc.code);
    if (cur_exc.level > 1) alarm_show(true, "Der U1 meldet ein Problem", cur_exc.msg[0] ? cur_exc.msg : "Ohne Beschreibung");
    confirm_ex(cur_exc.level <= 1 ? "Hinweis vom U1" : "Der U1 meldet ein Problem", t, "Quittieren", B_GO, exc_clear, "Schließen", NULL);
    return;
  }
  static bool pl_asked;
  if (st->pl_valid && !pl_asked && !dlg && st->klippy == KLIPPY_READY && st->job != JOB_PRINTING && st->job != JOB_PAUSED) {
    pl_asked = true;
    pl_fragen(st);
  }
}

static void update_tick(void);

// Neue Stände aus dem Hintergrund übernehmen
static void take_data(void) {
  update_tick();
  bool detail_open = OV.root && (OV.kind == 2 || OV.kind == 3 || OV.kind == 8); // Bilder der Detailansicht nicht wegnehmen
  if (!detail_open) {
    files_t *f = data_take_files();
    if (f) {
      files_t *old = SF;
      SF = f;
      J.loading[0] = false;
      if (J.tab_sel == 0) jobs_rebuild();
      data_free_files(old);
    }
    history_t *h = data_take_history();
    if (h) {
      history_t *old = SH;
      SH = h;
      J.loading[1] = false;
      if (J.tab_sel == 1) jobs_rebuild();
      data_free_history(old);
    }
  }
  jobinfo_t *ji = data_take_jobinfo();
  if (ji) {
    if (OV.root && OV.kind == 6 && !strcmp(ji->path, PR.path)) {
      free(PR.ji);
      PR.ji = ji;
      prep_build();
    } else {
      free(LI);
      LI = ji;
    }
  }
  devinfo_t *i = data_take_info();
  if (i) {
    free(SI);
    SI = i;
  }
  pd_t *p = data_take_pd();
  if (p) {
    bool changed = true;
    if (SP) {
      long s1 = SP->synced, s2 = p->synced;
      SP->synced = p->synced;
      changed = memcmp(SP, p, sizeof *p) != 0;
      SP->synced = s1;
      (void)s2;
    }
    pd_t *old = SP;
    SP = p;
    J.loading[2] = false;
    // Listen nur neu aufbauen, wenn sich etwas geändert hat (sonst springt die Liste beim Scrollen)
    if (changed) {
      if (J.tab_sel == 2 && !(OV.root && OV.kind == 4)) jobs_rebuild();
      if (!(OV.root && OV.kind == 5)) maint_pd_rebuild();
    }
    free(old);
  }
  cam_tick();
  char msg[120];
  if (data_pd_message(msg, sizeof msg)) toast(msg);
}

// Pause, die nicht vom Display kam (Filament gerissen/leer, verheddert, Makro): Grund suchen und anzeigen
static struct {
  int phase;          // 0 nichts, 1 warte auf Konsole, 2 Dialog gezeigt
  uint32_t since;
} PZ;
static void pz_resume(void) {
  mr_post("/printer/print/resume");
  toast("Druck wird fortgesetzt …");
}
static void pause_check(const state_t *st) {
  static job_t prev = JOB_IDLE;
  static int planned; // zuletzt gesehene geplante Pause; der U1 löscht sie, sobald sie ausgelöst hat
  if (st->job == JOB_PRINTING && (st->pause_layer || st->layer + 1 < planned || st->layer > planned)) planned = st->pause_layer;
  if (st->job != JOB_PAUSED) {
    PZ.phase = 0;
    pause_reason[0] = pause_kurz[0] = 0;
    pause_art = 0;
    prev = st->job;
    return;
  }
  if (prev == JOB_PRINTING) { // gerade pausiert
    prev = st->job;
    if (lv_tick_elaps(user_pause_tick) < 8000 && user_pause_tick) return; // selbst pausiert
    PZ.phase = 1;
    PZ.since = lv_tick_get();
    data_want_console();
    return;
  }
  prev = st->job;
  if (PZ.phase != 1) return;
  char con[200];
  bool got = data_take_console(con, sizeof con);
  if (!got && lv_tick_elaps(PZ.since) < 4000) return;
  if (st->nexc > 0) { // der U1 hat eine eigene Meldung – die zeigt u1_messages()
    PZ.phase = 2;
    return;
  }
  int t = st->active_tool;
  pause_art = 2;
  snprintf(pause_kurz, sizeof pause_kurz, "Druck angehalten");
  if (planned && st->layer >= planned - 1 && st->layer <= planned && st->pexc_id == 0 && !(t >= 0 && t < PDS_TOOLS && st->runout[t])) {
    pause_art = 1;
    snprintf(pause_kurz, sizeof pause_kurz, "%s", st->hinweis[0] ? st->hinweis : "Geplante Pause");
    if (st->hinweis[0]) snprintf(pause_reason, sizeof pause_reason, "%s\n\nHinweis aus dem Slicer, Pause vor Schicht %d.", st->hinweis, planned);
    else snprintf(pause_reason, sizeof pause_reason, "Geplante Pause vor Schicht %d. Teile einlegen oder Filament wechseln, dann fortsetzen. Achte darauf, dass nichts übersteht.", planned);
    planned = 0;
  } else if (st->pexc_id == 532) { // KI-Überwachung: meldet der U1 nur in print_stats, nicht als offene Störung
    static const char *const why[] = { [1] = "Die Kamera sieht noch etwas auf der Druckplatte. Platte räumen, dann fortsetzen.",
                                       [2] = "Die Kamera hat Spaghetti erkannt. Druck ansehen: misslungenes Teil unter „Anpassen“ überspringen, stoppen oder bei Fehlalarm fortsetzen.",
                                       [4] = "Die Kamera erkennt Filamentreste an der Düse. Düse säubern (Vorsicht, heiß), dann fortsetzen.",
                                       [5] = "Die Kamera erkennt, dass Filament am Druckkopf klebt. Kopf prüfen und säubern (Vorsicht, heiß), dann fortsetzen." };
    int k = st->pexc_code;
    static const char *const kz[] = { [1] = "Platte ist nicht leer", [2] = "Spaghetti erkannt", [4] = "Düse verschmutzt", [5] = "Filament klebt am Kopf" };
    snprintf(pause_kurz, sizeof pause_kurz, "%s", k > 0 && k < 6 && kz[k] ? kz[k] : "Kamera hat etwas erkannt");
    snprintf(pause_reason, sizeof pause_reason, "%s", k > 0 && k < 6 && why[k] ? why[k] : "Die KI-Überwachung hat den Druck angehalten. Druck prüfen, dann fortsetzen.");
  } else if (t >= 0 && t < PDS_TOOLS && st->runout[t]) {
    snprintf(pause_kurz, sizeof pause_kurz, "Kopf %d: Filament fehlt", t + 1);
    snprintf(pause_reason, sizeof pause_reason, "Am Kopf %d kommt kein Filament mehr an – leer oder gerissen. Filament prüfen, neu einlegen und dann fortsetzen.", t + 1);
  } else if (got && strstr(con, "tangled")) {
    snprintf(pause_kurz, sizeof pause_kurz, "Filament hängt");
    snprintf(pause_reason, sizeof pause_reason, "Das Filament hat sich verheddert oder hängt fest. Spule und Zuführung prüfen, dann fortsetzen.");
  } else if (got && (strstr(con, "runout") || strstr(con, "Runout"))) {
    snprintf(pause_kurz, sizeof pause_kurz, "Filament ist leer");
    snprintf(pause_reason, sizeof pause_reason, "Filament ist leer oder gerissen. Neu einlegen und dann fortsetzen.");
  } else {
    int found = -1;
    for (int i = 0; i < PDS_TOOLS; i++)
      if (st->runout[i]) found = i;
    if (found >= 0) snprintf(pause_kurz, sizeof pause_kurz, "Kopf %d: Filament fehlt", found + 1);
    else if (st->hinweis[0]) snprintf(pause_kurz, sizeof pause_kurz, "%s", st->hinweis), pause_art = 1;
    else pause_art = got && con[0] ? 2 : 1;
    if (found >= 0) snprintf(pause_reason, sizeof pause_reason, "Am Kopf %d kommt kein Filament mehr an – leer oder gerissen. Filament prüfen, dann fortsetzen.", found + 1);
    else if (got && con[0]) snprintf(pause_reason, sizeof pause_reason, "Meldung vom Drucker: %s", con[0] == '!' && con[1] == '!' ? con + 3 : con);
    else if (st->message[0]) snprintf(pause_reason, sizeof pause_reason, "Meldung vom Drucker: %s", st->message);
    else if (st->hinweis[0]) snprintf(pause_reason, sizeof pause_reason, "%s\n\nHinweis aus dem Slicer.", st->hinweis);
    else snprintf(pause_reason, sizeof pause_reason, "Der Drucker hat ohne Angabe pausiert (z. B. durch ein Makro im G-Code). Kopf und Filament prüfen, dann fortsetzen.");
  }
  PZ.phase = 2;
  alarm_show(false, "Druck pausiert", pause_reason);
  for (int i = 0; i < PDS_TOOLS; i++) {
    int k = (t < 0 ? 0 : t) + i; // zuerst der aktive Kopf
    if (!fw_can_refill(st, k % PDS_TOOLS)) continue;
    fw_runout_tool = k % PDS_TOOLS;
    confirm_ex("Druck pausiert", pause_reason, "Neue Spule einlegen", B_GO, fw_runout_do, "Schließen", NULL);
    return;
  }
  confirm_ex("Druck pausiert", pause_reason, "Fortsetzen", B_GO, pz_resume, "Schließen", NULL);
}

// ---------------------------------------------------------------- Druck fertig: Ergebnis, Platte frei, nächster Auftrag
static const pd_job_t *fin_next_job(void) {
  if (!SP || !SP->online) return NULL;
  const pd_job_t *best = NULL;
  for (int i = 0; i < SP->njobs; i++) {
    const pd_job_t *j = &SP->jobs[i];
    if (strcmp(j->status, "queued")) continue;
    if (j->mine) return j;
    if (!best) best = j;
  }
  return best;
}
// Klipper fällt mitten im Druck aus (Notabschaltung)
static void halt_check(const state_t *st) {
  static bool busy, shown;
  if (st->klippy == KLIPPY_READY) {
    shown = false;
    busy = st->job == JOB_PRINTING || st->job == JOB_PAUSED;
  } else if ((st->klippy == KLIPPY_SHUTDOWN || st->klippy == KLIPPY_ERROR) && busy && !shown) {
    shown = true;
    alarm_show(true, "Drucker angehalten", st->klippy_msg[0] ? st->klippy_msg : "Klipper hat sich mitten im Druck abgeschaltet.");
  }
}

// Hinweis, wenn ein Druck endet
static void print_end_check(const state_t *st) {
  static job_t prev = JOB_IDLE;
  static bool init;
  if (!init) {
    prev = st->job;
    init = true;
    return;
  }
  if (st->job == prev) return;
  bool was = prev == JOB_PRINTING || prev == JOB_PAUSED;
  prev = st->job;
  if (!was || st->job == JOB_PRINTING || st->job == JOB_PAUSED) return;
  char name[128], t[260], d[32];
  file_title(st->filename, name, sizeof name);
  fmt_dur(d, sizeof d, st->print_duration);
  data_want_history();
  data_want_pd();
  if (st->job == JOB_COMPLETE) {
    ov_close(NULL);
    ui_show(PAGE_START);
  } else if (st->job == JOB_CANCELLED) {
    snprintf(t, sizeof t, "„%s“ wurde nach %s abgebrochen.", name, d);
    notice("Druck abgebrochen", t);
  } else if (st->job == JOB_ERROR) {
    snprintf(t, sizeof t, "„%s“ wurde mit Fehler beendet: %s", name, st->message[0] ? st->message : "keine Angabe");
    alarm_show(true, "Druck abgebrochen", t);
    notice("Druck mit Fehler beendet", t);
  }
}

static int rest;
static bool ansicht_ruht(void) { return rest != 0; }
static bool saver_an(void);
// ---------------------------------------------------------------- Läuft gerade: alles, was der U1 außerhalb eines Drucks tut
static struct {
  lv_obj_t *root, *title, *step, *gross, *klein, *bar, *time, *stage[4], *bild;
  bild_t *b;
  int b_was; // was das Bild gerade zeigt
  uint32_t since, warm_since;
  bool hidden;
} AC;
// Druckbett von schräg oben: heiz = warm mit Dampf, punkte = schon gemessene Punkte im Raster
static void ac_bett(bild_t *b, bool heiz, int punkte, int gesamt) {
  int n = gesamt > 0 ? (int)ceilf(sqrtf(gesamt)) : 6;
  const float s = 104, x = 103, y = 34, c = .8660254f;
  bild_quader(b, x, y, s, s, 11, 0x7C847D);
  uint32_t f = heiz ? 0xE8792B : 0xB9BFB9;
  bild_flaeche(b, (pkt_t[]){ { x, y + 7 }, { x + (s - 7) * c, y + s / 2 + 3.5f }, { x, y + s - 7 }, { x - (s - 7) * c, y + s / 2 + 3.5f } }, 4, f);
  bild_flaeche(b, (pkt_t[]){ { x, y + 18 }, { x + (s - 18) * c, y + s / 2 }, { x, y + s - 18 }, { x - (s - 18) * c, y + s / 2 } }, 4, farbe_mix(f, 0xFFFFFF, 30));
  for (int j = 0, k = 0; j < n; j++)
    for (int i = 0; i < n; i++, k++) {
      float u = 20 + (s - 40) * i / (n - 1.f), v = 20 + (s - 40) * j / (n - 1.f);
      bild_ellipse(b, x + (u - v) * c, y + (u + v) / 2, 3.6f, 2.1f, k < punkte ? C_AKZENT : 0xFFFFFF);
    }
  for (int i = 0; heiz && i < 3; i++) {
    float wx = x - 34 + i * 34, wy = y + (i == 1 ? 0 : 16);
    bild_linie(b, (pkt_t[]){ { wx, wy }, { wx - 3, wy - 6 }, { wx + 3, wy - 13 }, { wx, wy - 20 } }, 4, 3.6f, C_HEISS);
  }
}

// Was der U1 gerade tut, in einem Satz; NULL, wenn er nichts meldet
static const char *action_text(const char *ac) {
  static const struct { const char *code, *text; } t[] = {
    { "HOMING", "Achsen fahren zum Start" }, { "DETECT_PLATE", "Druckplatte wird geprüft" }, { "PRINT_BED_DETECTING", "Druckplatte wird geprüft" },
    { "PREHEAT_CHAMBER", "Bauraum wird aufgewärmt" }, { "BED_PREHEATING", "Bett wird aufgewärmt" }, { "BED_PRESCANNING", "Bett wird an den Ecken geprüft" },
    { "BED_LEVELING", "Bett wird vermessen" }, { "CLEAN_NOZZLE", "Düse wird gereinigt" }, { "COOL_NOZZLE", "Düse kühlt ab" },
    { "OFFSET_PROBE", "Düse wird vermessen" }, { "FLOW_CALIBRATING", "Fluss wird gemessen" }, { "SHAPER_CALIBRATING", "Schwingungen werden gemessen" },
    { "AUTO_LOADING", "Filament wird geladen" }, { "PRINT_AUTO_FEEDING", "Filament wird geladen" }, { "AUTO_UNLOADING", "Filament wird entladen" },
    { "PRINT_AUTO_UNLOADING", "Filament wird entladen" }, { "MANUAL_LOADING", "Filament wird von Hand geladen" }, { "PRINT_PREEXTRUDING", "Düse wird gefüllt" },
    { "PRINT_REPLENISHING", "Wechsel auf die nächste Spule" }, { "PRINT_SWITCH_CHECKING", "Kopfwechsel wird geprüft" },
    { "PRINT_RESUMING", "Druck wird fortgesetzt" }, { "PRINT_PL_RESTORE", "Druck wird wiederhergestellt" }, { "RESET_TO_INITIAL", "Ausgangslage wird angefahren" },
    { "PROBE_REFERENCE_POINTS", "Ecken werden angetastet" }, { "PICK_VERIFY", "Kopf aufnehmen wird geprüft" }, { "PARK_VERIFY", "Kopf ablegen wird geprüft" },
    { "PARK_POINT_CALIBRATING", "Ablageplätze werden eingemessen" }, { "HOMING_ORIGIN_CALIBRATING", "Nullpunkt wird eingemessen" }, { "STEPPER_CALIBRATING", "Motoren werden eingemessen" },
  };
  for (size_t i = 0; i < sizeof t / sizeof *t; i++)
    if (!strcmp(ac, t[i].code)) return t[i].text;
  return NULL;
}

static const char *activity_title(const state_t *st) {
  static const struct { const char *ms; int tag; const char *title; } t[] = {
    { "BED_LEVELING", TAG_MESH, "Bett vermessen" }, { "XYZ_OFFSET_CALIBRATE", TAG_XY2, "Düsenversatz messen" }, { "XYZ_OFFSET_CALIBRATE", TAG_XY1, "Düsenversatz messen" },
    { "SHAPER_CALIBRATE", TAG_SHAPER, "Resonanz messen" }, { "FLOW_CALIBRATION", TAG_PA, "Fluss kalibrieren" }, { "SCREWS_TILT_ADJUST", 0, "Bettschrauben einstellen" },
    { "AUTO_LOAD", 0, "Filament laden" }, { "MANUAL_LOAD", 0, "Filament laden" }, { "AUTO_UNLOAD", 0, "Filament entladen" }, { "UPGRADING", 0, "Firmware wird aktualisiert" },
    { "PARK_POINT_MANUAL_CALIBRATION", 0, "Ablageplätze einmessen" }, { "HOMING_ORIGIN_CALIBRATION", 0, "Nullpunkt einmessen" }, { "STEPPER_RESONANCE_CALIBRATE", TAG_VIB, "Motoren einmessen" },
  };
  for (size_t i = 0; i < sizeof t / sizeof *t; i++)
    if ((t[i].tag && M.running == t[i].tag) || !strcmp(st->main_state, t[i].ms)) return t[i].title;
  return NULL;
}

static void activity_close(void) {
  if (AC.root) lv_obj_delete(AC.root);
  AC.root = NULL;
}
static void activity_hide_cb(lv_event_t *e) {
  (void)e;
  AC.hidden = true;
  if (AC.root) lv_obj_delete_async(AC.root);
  AC.root = NULL;
}

static void activity_update(const state_t *st) {
  const char *title = activity_title(st);
  bool printing = st->job == JOB_PRINTING || st->job == JOB_PAUSED;
  if (!title || printing || st->klippy != KLIPPY_READY) {
    activity_close();
    AC.hidden = false;
    AC.since = AC.warm_since = 0;
    return;
  }
  if (!AC.since) AC.since = lv_tick_get();
  // Eigene Anzeigen und Rückfragen haben Vorrang
  if (dlg || M.wait || M.running == TAG_XY1 || M.running == TAG_XY2 || M.running == TAG_XY_PLATE || M.running == TAG_SHAPER || FW.on || (OV.root && OV.kind == 10) || AC.hidden) {
    activity_close();
    return;
  }
  bool mesh = !strcmp(title, "Bett vermessen");
  if (!AC.root) {
    if (rest) return;
    AC.root = box(lv_layer_top());
    lv_obj_add_flag(AC.root, LV_OBJ_FLAG_CLICKABLE);
    lv_obj_set_size(AC.root, lv_pct(100), lv_pct(100));
    lv_obj_set_style_bg_color(AC.root, C(C_GRUND), 0);
    lv_obj_set_style_bg_opa(AC.root, LV_OPA_COVER, 0);
      AC.title = kopf(AC.root, "", NULL);
    lv_obj_set_width(AC.title, 300);
    AC.time = label(lv_obj_get_parent(AC.title), "", &kz_13, g_akz.matt);
    lv_obj_align(AC.time, LV_ALIGN_RIGHT_MID, -14, 0);
    lv_obj_t *k = card(AC.root);
    lv_obj_set_pos(k, 14, 56);
    lv_obj_set_size(k, 206, 162);
    AC.bild = bild_neu(k, 206, 162, &AC.b);
    AC.b_was = -1;
    lv_obj_t *c = col(AC.root, 6);
    lv_obj_set_pos(c, 236, 56);
    lv_obj_set_size(c, 230, 162);
    lv_obj_set_flex_align(c, LV_FLEX_ALIGN_CENTER, LV_FLEX_ALIGN_START, LV_FLEX_ALIGN_START);
    AC.step = label(c, "", &kz_18b, C_TINTE);
    lv_obj_set_width(AC.step, lv_pct(100));
    lv_label_set_long_mode(AC.step, LV_LABEL_LONG_WRAP);
    lv_obj_t *r = row(c, 6);
    lv_obj_set_flex_align(r, LV_FLEX_ALIGN_START, LV_FLEX_ALIGN_END, LV_FLEX_ALIGN_END);
    AC.gross = label(r, "", &kz_48b, C_TINTE);
    AC.klein = label(r, "", &kz_15b, C_TINTE);
    lv_obj_set_style_pad_bottom(AC.klein, 8, 0);
    AC.bar = bar(c, 12);
    lv_obj_set_width(AC.bar, lv_pct(100));
    label(c, "Bitte nicht hineingreifen.", &kz_13, C_TINTE);
    static const char *const names[4] = { "Platte prüfen", "Aufheizen", "Durchwärmen", "Messen" };
    for (int i = 0; i < 4; i++) {
      AC.stage[i] = label(AC.root, names[i], &kz_13, C_MATT);
      lv_obj_set_pos(AC.stage[i], 14 + i * 115, 228);
      lv_obj_set_width(AC.stage[i], 107);
      lv_obj_set_style_border_width(AC.stage[i], 6, 0);
      lv_obj_set_style_border_side(AC.stage[i], LV_BORDER_SIDE_TOP, 0);
      lv_obj_set_style_pad_top(AC.stage[i], 4, 0);
    }
    lv_obj_t *b = button(AC.root, "Ausblenden", B_NORMAL, activity_hide_cb, NULL);
    lv_obj_set_size(b, 230, 44);
    lv_obj_set_pos(b, 236, 266);
  }
  lv_label_set_text(AC.title, title);

  const char *what = action_text(st->action_code);
  char gr[16] = "", kl[40] = "";
  int value = -1, stage = -1;
  bool bed_heating = st->bed.target > 0 && st->bed.temp < st->bed.target - 1.5f;
  int hot = -1;
  for (int i = 0; i < PDS_TOOLS; i++)
    if (st->ext[i].target > 0 && st->ext[i].temp < st->ext[i].target - 3) hot = i;
  bool probing = !strcmp(st->action_code, "BED_LEVELING") && st->mesh_total > 0 && st->mesh_point > 0;
  if (bed_heating) {
    what = "Bett heizt auf";
    snprintf(gr, sizeof gr, "%.0f°", st->bed.temp);
    snprintf(kl, sizeof kl, "von %.0f°", st->bed.target);
    value = (int)(1000 * st->bed.temp / st->bed.target);
    stage = 1;
  } else if (hot >= 0) {
    what = "Düse heizt auf";
    snprintf(gr, sizeof gr, "%.0f°", st->ext[hot].temp);
    snprintf(kl, sizeof kl, "von %.0f°, Kopf %d", st->ext[hot].target, hot + 1);
    value = (int)(1000 * st->ext[hot].temp / st->ext[hot].target);
  } else if (probing) {
    snprintf(gr, sizeof gr, "%d", st->mesh_point);
    snprintf(kl, sizeof kl, "von %d Punkten", st->mesh_total);
    value = 1000 * st->mesh_point / st->mesh_total;
    stage = 3;
  } else if (mesh && !strcmp(st->action_code, "DETECT_PLATE")) stage = 0;
  else if (mesh && M.running == TAG_MESH && st->bed.target > 0) {
    // AUTO_BED_MESH_CALIBRATE wartet bei heißem Bett zwei Minuten, ohne etwas zu melden
    if (!AC.warm_since) AC.warm_since = lv_tick_get();
    int left = 120 - (int)(lv_tick_elaps(AC.warm_since) / 1000);
    if (left > 0) {
      what = "Bett wärmt durch, damit es richtig gemessen wird";
      snprintf(gr, sizeof gr, "%d:%02d", left / 60, left % 60);
      snprintf(kl, sizeof kl, "min übrig");
      value = 1000 - 1000 * left / 120;
      stage = 2;
    } else stage = 3;
  }
  lv_label_set_text(AC.step, what ? what : "Der U1 arbeitet …");
  lv_label_set_text(AC.gross, gr);
  lv_label_set_text(AC.klein, kl);
  show(lv_obj_get_parent(AC.gross), gr[0] != 0);
  bool duese = hot >= 0 && !bed_heating;
  int was = duese ? 10000 : (bed_heating || stage == 2 ? 5000 : 0) + (probing ? st->mesh_point : 0);
  if (was != AC.b_was) {
    AC.b_was = was;
    bild_leeren(AC.b);
    if (duese) zeichne_kopf(AC.b, 103, 14, 48, true);
    else ac_bett(AC.b, bed_heating || stage == 2, probing ? st->mesh_point : 0, st->mesh_total);
    lv_obj_invalidate(AC.bild);
  }
  show(AC.bar, value >= 0);
  if (value >= 0) lv_bar_set_value(AC.bar, value > 1000 ? 1000 : value, LV_ANIM_OFF);
  for (int i = 0; i < 4; i++) {
    show(AC.stage[i], mesh);
    lv_obj_set_style_text_color(AC.stage[i], C(i == stage ? C_TINTE : C_MATT), 0);
    lv_obj_set_style_border_color(AC.stage[i], C(i <= stage ? C_AKZENT : C_SPUR), 0);
  }
  int s = (int)(lv_tick_elaps(AC.since) / 1000);
  char tm[40];
  snprintf(tm, sizeof tm, "läuft seit %d:%02d", s / 60, s % 60);
  lv_label_set_text(AC.time, tm);
  lv_obj_align(AC.time, LV_ALIGN_RIGHT_MID, -14, 0);
}

#include "ui_endless.inc"

void ui_update(bool force) {
  static time_t last_clock;
  state_t st;
  state_lock();
  memcpy(&st, &g_state, sizeof st);
  state_unlock();
  time_t now = time(NULL);
  if (!force && st.revision == last_rev && now == last_clock) {
    take_data(); // Daten aus dem Hintergrund kommen unabhängig vom Druckerzustand
    return;
  }
  last_rev = st.revision;
  last_clock = now;

  char clk[8], buf[64];
  strftime(clk, sizeof clk, "%H:%M", localtime(&now));
  snprintf(buf, sizeof buf, "%s", clk);
  lv_label_set_text(status_lbl, buf);
  update_status_icons(&st);
  if (status_box) update_status_box(&st);

  take_data();
  fw_watch(&st);
  halt_check(&st);
  print_end_check(&st);
  pause_check(&st);
  cal_check(&st);
  sc_tick(&st);
  em_tick(&st);
  if (OV.root && OV.kind == 1) tu_show(&st);
  ob_show(&st);
  if (OV.root && OV.kind == 11) {
    if (st.job == JOB_PRINTING || st.job == JOB_PAUSED) pl_show();
    else ov_close(NULL);
  }
  if (OV.root && OV.kind == 9 && st.job != JOB_PRINTING && st.job != JOB_PAUSED) ov_close(NULL);
  if (OV.root && OV.kind == 6) prep_refresh();
  u1_messages(&st);
  activity_update(&st);

  bool druck = st.job == JOB_PRINTING || st.job == JOB_PAUSED;
  bool liegt = st.job == JOB_COMPLETE && !S.weg;
  bool plant = OV.root && OV.kind == 6 && PR.path[0]; // „Druck vorbereiten“ zeigt das ganze Teil
  if (plant) sz_zeige(PR.path, 0, true);
  else sz_zeige(druck || liegt ? st.filename : "", st.layer, liegt);
  sz_bett(druck && st.layer < 1 && st.bed.temp > 30 ? LV_CLAMP(1, (int)((st.bed.temp - 26) / 4.5f), 8) : 0);
  sz_ruhe(!el_will_lage() && ((rest && !saver_an()) || (!rest && cur_page != PAGE_START && !plant)));
  erste_schicht(&st);
  vs_tick(&st);
  an_tick(&st);
  sp_tick(&st);
  el_tick(&st);
  leise_tick(&st);
  pl_tick(&st);
  sz_dunkel(saver_an());
  static uint32_t geholt;
  static job_t letzter = (job_t)-1;
  if (cur_page == PAGE_START && st.mr_online && (letzter != st.job || lv_tick_elaps(geholt) > 300000)) { // für „Heute“ und „Neueste Datei“
    letzter = st.job;
    geholt = lv_tick_get();
    data_want_history();
    data_want_files();
    data_want_pd();
  }

  mehr_update(&st);
  switch (cur_page) {
    case PAGE_START: update_start(&st); break;
    case PAGE_FILAMENT: update_filament(&st); break;
    case PAGE_CONTROL: update_control(&st); break;
    case PAGE_MAINT: update_maint(&st); break;
    case PAGE_SETTINGS: update_settings(&st); break;
    default: break;
  }
}

int ui_exit_request(void) { return exit_code; }

// ---------------------------------------------------------------- Ruhe: dunkler, Fortschritt groß oder aus; nachts aus

static int rest;                  // 0 wach, sonst g_cfg.sleep_mode + 1 bzw. 3 (Nacht)
static lv_obj_t *wake_catcher;    // fängt die erste Berührung ab (weckt nur, löst nichts aus)
static struct {
  lv_obj_t *root, *box, *pct, *state, *file, *line, *clock, *bar, *bild;
  bild_t *b;
  uint32_t seq;
} SV;
static bool saver_an(void) { return SV.root != NULL; }
static uint32_t rest_since;
#define SAVER_AFTER_DIM_MS (10u * 60000u)
static uint32_t last_bl_write;
static bool night_now(void) {
  if (g_cfg.night_from < 0 || g_cfg.night_to < 0 || g_cfg.night_from == g_cfg.night_to) return false;
  time_t now = time(NULL);
  struct tm tm;
  localtime_r(&now, &tm);
  int h = tm.tm_hour;
  return g_cfg.night_from < g_cfg.night_to ? (h >= g_cfg.night_from && h < g_cfg.night_to) : (h >= g_cfg.night_from || h < g_cfg.night_to);
}
static void saver_close(void) {
  if (SV.root) lv_obj_delete(SV.root);
  memset(&SV, 0, sizeof SV);
}
void ui_wake(void) {
  if (!rest) return;
  rest = 0;
  saver_close();
  if (wake_catcher) lv_obj_delete_async(wake_catcher);
  wake_catcher = NULL;
  backlight_set(g_cfg.backlight, g_cfg.brightness);
  last_bl_write = lv_tick_get();
  lv_display_trigger_activity(NULL);
}
static void wake_cb(lv_event_t *e) {
  (void)e;
  ui_wake();
}
// Gegen Einbrennen: der ganze Block wandert jede Minute ein Stück und läuft dabei über die Fläche
static int zigzag(long v, int max) {
  if (max <= 0) return 0;
  long m = v % (2L * max);
  return (int)(m <= max ? m : 2L * max - m);
}
static void saver_move(bool busy, time_t now) {
  int w = busy ? 392 : 280;
  lv_obj_set_width(SV.box, w);
  lv_obj_update_layout(SV.box);
  long n = (long)(now / 60);
  lv_obj_set_pos(SV.box, 8 + zigzag(n * 23, 480 - 16 - w), 8 + zigzag(n * 31, 320 - 16 - lv_obj_get_height(SV.box)));
}
static void saver_update(const state_t *st) {
  if (!SV.root) return;
  static sz_info_t z;
  sz_info(&z);
  bool teil = z.ok && z.dunkel && (st->job == JOB_PRINTING || st->job == JOB_PAUSED);
  show(SV.bild, teil);
  if (teil && z.seq != SV.seq) {
    SV.seq = z.seq;
    sz_bild(bild_punkte(SV.b));
    lv_obj_invalidate(SV.bild);
  }
  lv_obj_set_style_margin_top(SV.bar, teil ? 34 : 6, 0);
  time_t now = time(NULL);
  struct tm tm;
  localtime_r(&now, &tm);
  char b[160];
  strftime(b, sizeof b, "%H:%M", &tm);
  lv_label_set_text(SV.clock, b);
  bool busy = st->job == JOB_PRINTING || st->job == JOB_PAUSED;
  if (busy) {
    int pct = (int)(st->progress * 100 + 0.5f);
    snprintf(b, sizeof b, "%d%%", pct);
    lv_label_set_text(SV.pct, b);
    lv_bar_set_value(SV.bar, pct, LV_ANIM_OFF);
    lv_obj_remove_flag(SV.bar, LV_OBJ_FLAG_HIDDEN);
    lv_label_set_text(SV.state, st->job == JOB_PAUSED ? "Pausiert" : "Druckt");
    char name[128];
    file_title(st->filename, name, sizeof name);
    lv_label_set_text(SV.file, name);
    float p = st->progress < 0 ? 0 : st->progress > 1 ? 1 : st->progress, left = -1;
    if (st->total_duration > 0) left = st->total_duration - st->print_duration;
    else if (p > 0.02f) left = st->print_duration / p - st->print_duration;
    if (left >= 0) {
      char d[32], at[16];
      fmt_dur(d, sizeof d, left);
      time_t end = now + (time_t)left;
      struct tm te;
      localtime_r(&end, &te);
      strftime(at, sizeof at, "%H:%M", &te);
      snprintf(b, sizeof b, "noch %s  ·  fertig um %s", d, at);
    } else
      b[0] = 0;
    lv_label_set_text(SV.line, b);
  } else {
    lv_label_set_text(SV.pct, b); // Uhrzeit groß
    lv_label_set_text(SV.clock, "");
    lv_obj_add_flag(SV.bar, LV_OBJ_FLAG_HIDDEN);
    lv_label_set_text(SV.state, st->job == JOB_COMPLETE ? "Druck fertig" : st->job == JOB_ERROR ? "Fehler – bitte nachsehen" : "Bereit");
    lv_label_set_text(SV.file, "");
    snprintf(b, sizeof b, "Düse %.0f°  ·  Bett %.0f°", st->ext[st->active_tool >= 0 ? st->active_tool : 0].temp, st->bed.temp);
    lv_label_set_text(SV.line, b);
  }
  saver_move(busy, now);
}
static void saver_open(void) {
  saver_close();
  SV.root = lv_obj_create(lv_layer_top());
  lv_obj_remove_style_all(SV.root);
  lv_obj_set_size(SV.root, lv_pct(100), lv_pct(100));
  lv_obj_set_style_bg_color(SV.root, lv_color_hex(0x0E0C0B), 0);
  lv_obj_set_style_bg_opa(SV.root, LV_OPA_COVER, 0);
  lv_obj_remove_flag(SV.root, LV_OBJ_FLAG_SCROLLABLE);
  SV.box = lv_obj_create(SV.root);
  lv_obj_remove_style_all(SV.box);
  lv_obj_set_size(SV.box, 392, LV_SIZE_CONTENT);
  lv_obj_set_flex_flow(SV.box, LV_FLEX_FLOW_COLUMN);
  lv_obj_remove_flag(SV.box, LV_OBJ_FLAG_SCROLLABLE);
  SV.clock = label(SV.box, "", &kz_18b, 0x8A7F76);
  SV.state = label(SV.box, "", &kz_15b, 0xEDE4D8);
  SV.pct = label(SV.box, "", &kz_72b, 0xFFFFFF);
  SV.bar = lv_bar_create(SV.box);
  lv_obj_set_size(SV.bar, lv_pct(100), 8);
  lv_obj_set_style_bg_color(SV.bar, lv_color_hex(0x2A2522), LV_PART_MAIN);
  lv_obj_set_style_bg_opa(SV.bar, LV_OPA_COVER, LV_PART_MAIN);
  lv_obj_set_style_bg_color(SV.bar, C(C_AKZENT), LV_PART_INDICATOR);
  lv_obj_set_style_radius(SV.bar, 4, LV_PART_MAIN);
  lv_obj_set_style_radius(SV.bar, 4, LV_PART_INDICATOR);
  lv_bar_set_range(SV.bar, 0, 100);
  SV.file = label(SV.box, "", &kz_13b, 0xEDE4D8);
  lv_label_set_long_mode(SV.file, LV_LABEL_LONG_DOT);
  lv_obj_set_width(SV.file, lv_pct(100));
  SV.line = label(SV.box, "", &kz_13, 0xA89C92);
  SV.bild = bild_neu(SV.box, SZ_W, SZ_H, &SV.b); // das Teil wächst neben der Prozentzahl mit
  lv_obj_add_flag(SV.bild, LV_OBJ_FLAG_IGNORE_LAYOUT);
  lv_obj_set_pos(SV.bild, 194, -4);
  show(SV.bild, false);
  lv_obj_set_style_margin_top(SV.bar, 6, 0);
  lv_obj_set_style_margin_top(SV.file, 12, 0);
  state_t st;
  state_lock();
  memcpy(&st, &g_state, sizeof st);
  state_unlock();
  saver_update(&st);
}
static void rest_enter(int mode) {
  if (OV.kind == 12) ov_close(NULL); // Live-Ansicht nicht im Dunkeln weiterlaufen lassen
  rest = mode;
  rest_since = lv_tick_get();
  if (mode == 2) { // Fortschritt groß, Display gedimmt
    saver_open();
    backlight_set(g_cfg.backlight, g_cfg.brightness / 3 < 20 ? 20 : g_cfg.brightness / 3);
  } else if (mode == 1) // nur dunkler
    backlight_set(g_cfg.backlight, g_cfg.brightness / 6 < 10 ? 10 : g_cfg.brightness / 6);
  else // aus
    backlight_set(g_cfg.backlight, 0);
  if (!wake_catcher) {
    wake_catcher = box(lv_layer_top());
    lv_obj_set_size(wake_catcher, lv_pct(100), lv_pct(100));
    lv_obj_add_flag(wake_catcher, LV_OBJ_FLAG_CLICKABLE);
    lv_obj_add_event_cb(wake_catcher, wake_cb, LV_EVENT_PRESSED, NULL);
  }
  lv_obj_move_foreground(wake_catcher);
}
void ui_sleep_tick(void) {
  // Ereignisse, die man sehen muss, wecken das Display (Druck fertig, Pause, Fehler, Dialog offen)
  static job_t prev_job = JOB_IDLE;
  static int prev_exc;
  state_t st;
  state_lock();
  memcpy(&st, &g_state, sizeof st);
  state_unlock();
  bool event = (st.job != prev_job && (st.job == JOB_COMPLETE || st.job == JOB_PAUSED || st.job == JOB_ERROR || st.job == JOB_CANCELLED)) || st.nexc > prev_exc;
  prev_job = st.job;
  prev_exc = st.nexc;
  if (event && rest) ui_wake();
  bool alarm = alarm_tick(&st);
  if (rest) {
    // „nur dunkler“ lässt die Oberfläche stehen – nach einer Weile übernimmt die wandernde Anzeige
    if (rest == 1 && !SV.root && lv_tick_elaps(rest_since) > SAVER_AFTER_DIM_MS) {
      saver_open();
      if (wake_catcher) lv_obj_move_foreground(wake_catcher);
    }
    if (SV.root) saver_update(&st);
    if (rest == 3 && !night_now()) ui_wake();
    return;
  }
  // Wach: Helligkeit regelmäßig neu setzen – falls jemand anders das Display ausgeschaltet hat, kommt es so zurück
  if (lv_tick_elaps(last_bl_write) > 60000) {
    backlight_set(g_cfg.backlight, g_cfg.brightness);
    last_bl_write = lv_tick_get();
  }
  if (alarm) return;
  if (el_bewegt() || M.wait || sc_running() || fw_working() || AC.root) return; // wartet auf den Menschen: Display anlassen
  uint32_t idle = lv_display_get_inactive_time(NULL);
  if (night_now() && idle > 60000u) return rest_enter(3);
  if (g_cfg.sleep_min <= 0 || idle < (uint32_t)g_cfg.sleep_min * 60000u) return;
  rest_enter(g_cfg.sleep_mode == 0 ? 1 : g_cfg.sleep_mode == 1 ? 2 : 3);
}

// Für Bildschirmfotos im Simulator: Übersicht bzw. Editor öffnen und wieder schließen
static void elt_zeigen(int was);
static void elt_zu(void);
void ui_debug_open(int what) {
  if (what == 2 && el_an()) el_beenden(), elt_zu();
  if (what == 2) em_ende(), EM.dauer = -1;
  state_t st;
  state_lock();
  memcpy(&st, &g_state, sizeof st);
  state_unlock();
  ui_update(true);
  if (what == 0) status_cb(NULL);
  else if (what == 60) akzent_open(NULL);
  else if (what > 60 && what <= 60 + F_AKZENTE) akzent_setzen(akzent_liste[what - 61].farbe), g_cfg.accent = (int)akzent_liste[what - 61].farbe, akzent_neu(NULL);
  else if (what == 1) filament_editor(0, &st.slot[0]);
  else if (what == 3) tune_open(NULL);
  else if (what == 4) file_detail_open(0);
  else if (what == 6 || what == 80) { // 80: Datei passt nicht
    prep_open("Halterung_Werkbank_v3.gcode", "Halterung Werkbank v3");
    jobinfo_t *j = calloc(1, sizeof *j);
    snprintf(j->path, sizeof j->path, "%s", PR.path);
    j->ok = true;
    j->est = 9200;
    j->weight = 86;
    j->n = 3;
    const char *ty[3] = { "PLA", "PETG", "PLA" };
    uint32_t co[3] = { 0xFF7A1A, 0xFFFFFF, 0x1565C0 };
    float gr[3] = { 52, 30, 4 };
    for (int i = 0; i < 3; i++) {
      snprintf(j->f[i].type, sizeof j->f[i].type, "%s", ty[i]);
      j->f[i].color = co[i];
      j->f[i].has_color = true;
      j->f[i].grams = gr[i];
      j->f[i].used = true;
      j->f[i].temp = what == 80 && i == 1 ? 290 : i == 1 ? 240 : 220;
      j->f[i].nozzle = what == 80 && i == 0 ? 0.6f : 0.4f;
      j->f[i].flow = 0.98f;
    }
    PR.ji = j;
    state_lock();
    for (int i = 0; i < 4; i++) g_state.nozzle[i] = 0.4f;
    state_unlock();
    prep_build();
    for (int i = 0; i < 20; i++) usleep(60000), lv_timer_handler(), ui_update(true);
  } else if (what == 7) {
    state_lock();
    g_state.nexc = 1;
    g_state.exc[0] = (exc_t){ 523, 1, 4, 2, "Filament an T1 verheddert. Spule prüfen, Filament freilegen und den Druck fortsetzen." };
    state_unlock();
    ui_update(true);
  }
  else if (what == 8) { // Pause durch gerissenes Filament
    state_lock();
    g_state.job = JOB_PRINTING;
    g_state.nexc = 0;
    state_unlock();
    ui_update(true);
    state_lock();
    g_state.job = JOB_PAUSED;
    g_state.active_tool = 1;
    g_state.runout[1] = true;
    g_state.revision++;
    state_unlock();
    user_pause_tick = 0;
    ui_update(true);
    PZ.since = lv_tick_get() - 5000;
    state_lock();
    g_state.revision++;
    state_unlock();
    ui_update(true);
  } else if (what == 9 || what == 78 || what == 79) { // Kamera mit Testbild; 78 Platte frei?, 79 erste Schicht
    camimg_t *c = calloc(1, sizeof *c);
    int w = what == 9 ? 456 : 300, h = what == 9 ? 256 : 172;
    uint8_t *px = malloc((size_t)w * h * 4);
    for (int y = 0; y < h; y++)
      for (int x = 0; x < w; x++) {
        uint8_t *o = px + ((size_t)y * w + x) * 4;
        int bed = y > h * 0.55f, part = what != 78 && x > w * 0.37f && x < w * 0.64f && y > h * (what == 79 ? 0.66f : 0.37f) && y < h * 0.70f;
        int r = bed ? 40 + (x + y) % 7 : 70 + y / 6, g = bed ? 44 : 74 + y / 6, bl = bed ? 52 : 82 + y / 5;
        if (part) r = 230, g = 120 - (y - 95), bl = 30;
        o[0] = bl, o[1] = g, o[2] = r, o[3] = 255;
      }
    c->dsc.header.magic = LV_IMAGE_HEADER_MAGIC;
    c->dsc.header.cf = LV_COLOR_FORMAT_ARGB8888;
    c->dsc.header.w = w;
    c->dsc.header.h = h;
    c->dsc.header.stride = w * 4;
    c->dsc.data_size = (uint32_t)w * h * 4;
    c->dsc.data = px;
    c->ok = true;
    data_free_camera(CAM.img);
    CAM.img = c;
    if (what == 78) platte_frei(NULL, NULL);
    else if (what == 79) erste_schicht_zeigen();
    else cam_open(NULL);
    if (what != 9) lv_image_set_src(CAM.obj, &CAM.img->dsc), lv_obj_add_flag(CAM.lbl, LV_OBJ_FLAG_HIDDEN);
    CAM.pending = true;
    CAM.req = lv_tick_get();
  }
  else if (what == 5) {
    F.sel = 1;
    spool_cb(NULL);
  } else if (what == 190) { // Steuern: Mehr
    mehr_open(NULL);
  } else if (what >= 220 && what <= 231) { // Einmessen
    em_debug(what - 220);
  } else if (what >= 200 && what <= 209) { // Endless Print
    elt_zeigen(what - 200);
  } else if (what >= 10 && what <= 12) {
    J.tab_sel = what - 10;
    jobs_rebuild();
  } else if (what == 13) { // Teile überspringen
    static const char *nm[5] = { "Gehaeuse_Deckel.stl_id_0_copy_0", "Gehaeuse_Deckel.stl_id_0_copy_1", "Clip.stl_id_1_copy_0", "Clip.stl_id_1_copy_1", "Schild_gross.stl_id_2_copy_0" };
    static const float bx[5][4] = { { 40, 150, 110, 230 }, { 130, 150, 200, 230 }, { 40, 60, 75, 100 }, { 90, 60, 125, 100 }, { 150, 40, 235, 120 } };
    state_lock();
    g_state.job = JOB_PRINTING;
    g_state.nobj = 5;
    for (int i = 0; i < 5; i++) {
      memset(&g_state.obj[i], 0, sizeof g_state.obj[i]);
      snprintf(g_state.obj[i].name, sizeof g_state.obj[i].name, "%s", nm[i]);
      g_state.obj[i].x0 = bx[i][0], g_state.obj[i].y0 = bx[i][1], g_state.obj[i].x1 = bx[i][2], g_state.obj[i].y1 = bx[i][3];
      g_state.obj[i].has_box = true;
    }
    g_state.obj[3].excluded = true;
    snprintf(g_state.cur_obj, sizeof g_state.cur_obj, "%s", nm[1]);
    state_unlock();
    objects_open(NULL);
  } else if (what == 14 || (what >= 75 && what <= 77)) { // 14 fertig, 75 heizt auf, 76 geplante Pause, 77 Störung
    free(LI);
    LI = calloc(1, sizeof *LI);
    snprintf(LI->path, sizeof LI->path, "%s", g_state.filename);
    LI->ok = true;
    LI->weight = 140;
    state_lock();
    g_state.job = JOB_PRINTING;
    g_state.nexc = 0;
    g_state.nmap = 2, g_state.map[0] = 0, g_state.map[1] = 1;
    state_unlock();
    ui_update(true);
    for (int i = 0; i < 25; i++) usleep(60000), lv_timer_handler(), ui_update(true);
    state_lock();
    if (what == 14) {
      g_state.job = JOB_COMPLETE;
      g_state.print_duration = 3 * 3600 + 42 * 60;
      g_state.bed.temp = 48, g_state.bed.target = 0;
      g_state.ext[0].temp = 88, g_state.ext[0].target = 0, g_state.ext[1].temp = 61, g_state.ext[1].target = 0;
    } else if (what == 75) {
      g_state.layer = 0;
      g_state.progress = g_state.print_duration = 0;
      g_state.bed.temp = 41, g_state.ext[0].temp = 140, g_state.ext[1].temp = 26, g_state.ext[1].target = 0;
      g_state.pref_bed_level = true;
      g_state.pause_layer = 178;
    } else g_state.job = JOB_PAUSED;
    if (what == 76) g_state.layer = 177, g_state.progress = 0.77f, snprintf(g_state.hinweis, sizeof g_state.hinweis, "Magnete einlegen");
    state_unlock();
    if (what == 76) PZ.phase = 2, pause_art = 1, snprintf(pause_kurz, sizeof pause_kurz, "Magnete einlegen"), snprintf(pause_reason, sizeof pause_reason, "Hinweis");
    if (what == 77) PZ.phase = 2, pause_art = 2, snprintf(pause_kurz, sizeof pause_kurz, "Filament hängt"), snprintf(pause_reason, sizeof pause_reason, "Das Filament hat sich verheddert oder hängt fest. Spule und Zuführung prüfen, dann fortsetzen.");
    int art = pause_art;
    char kz[130], gr[300];
    snprintf(kz, sizeof kz, "%s", pause_kurz);
    snprintf(gr, sizeof gr, "%s", pause_reason);
    for (int i = 0; i < 25; i++) {
      user_pause_tick = lv_tick_get(); // kein eigener Dialog
      ui_update(true);
      if (what > 75) pause_art = art, snprintf(pause_kurz, sizeof pause_kurz, "%s", kz), snprintf(pause_reason, sizeof pause_reason, "%s", gr);
      ui_update(true);
      usleep(60000), lv_timer_handler();
    }
    state_lock();
    g_state.hinweis[0] = 0;
    g_state.pause_layer = 0;
    g_state.pref_bed_level = false;
    state_unlock();
  } else if (what == 15) { // Bildschirmschoner
    rest_enter(2);
    for (int i = 0; i < 25; i++) usleep(60000), lv_timer_handler(), ui_update(true), ui_sleep_tick();
  } else if (what == 16) { // Update bereit
    if (SP) snprintf(SP->update_ver, sizeof SP->update_ver, "0.6.1");
    update_tick();
  } else if (what == 19 || what == 20) { // Bettschrauben: drehen / passt
    state_lock();
    snprintf(g_state.screws.step, sizeof g_state.screws.step, "adjust_wait_manual");
    static const float bz[4] = { 0.31f, 0.12f, 0.19f, 0.16f };
    for (int i = 0; i < 4; i++) g_state.screws.base[i] = bz[i], g_state.screws.has_base[i] = true;
    g_state.screws.target = 0.2f;
    g_state.screws.has_target = g_state.screws.has_need = true;
    g_state.screws.tol = 0.025f;
    g_state.screws.point = what == 19 ? 2 : 3;
    g_state.screws.need = what == 19 ? 0.08f : 0.01f;
    state_unlock();
    memset(&SC, 0, sizeof SC);
    M.running = TAG_SC3;
    screws_open();
  } else if (what == 23) { // Pause einplanen
    state_lock();
    g_state.job = JOB_PRINTING;
    g_state.pause_layer = 60;
    state_unlock();
    pl_open(NULL);
    state_lock();
    g_state.pause_layer = 0;
    state_unlock();
  } else if (what == 24) { // geplante Pause ist erreicht
    state_lock();
    g_state.job = JOB_PRINTING;
    g_state.nexc = 0;
    g_state.pause_layer = g_state.layer + 1;
    g_state.revision++;
    memcpy(g_state.runout, (bool[PDS_TOOLS]){ 0 }, sizeof g_state.runout);
    state_unlock();
    user_pause_tick = 0;
    ui_update(true);
    state_lock();
    g_state.job = JOB_PAUSED;
    g_state.pause_layer = 0;
    state_unlock();
    ui_update(true);
    PZ.since = lv_tick_get() - 5000;
    ui_update(true);
  } else if (what >= 25 && what <= 27) { // Schichten: live, Lupe, Vorschau einer Datei
    state_lock();
    g_state.job = what == 27 ? JOB_IDLE : JOB_PRINTING;
    g_state.pause_layer = 0;
    snprintf(g_state.filename, sizeof g_state.filename, "%s", what == 27 ? "" : "Halterung_Werkbank_v3.gcode");
    state_unlock();
    gv_sim(142, 0.58f);
    layers_open("Halterung_Werkbank_v3.gcode");
    for (int i = 0; i < 25; i++) usleep(60000), lv_timer_handler();
    if (what == 26) gv_zoom(150, 100);
    if (what == 27) ly_pick(150);
    for (int i = 0; i < 12; i++) usleep(60000), lv_timer_handler();
  } else if (what == 70 || what == 73) { // Startseite im Druck, mit Pause und Zuordnung; 73: Spule reicht nicht
    free(LI);
    LI = calloc(1, sizeof *LI);
    snprintf(LI->path, sizeof LI->path, "%s", g_state.filename);
    LI->ok = true;
    LI->weight = 140;
    if (what == 73 && SP) SP->spools[0].remaining = 22;
    LI->n = 2;
    LI->f[0].grams = LI->weight * 0.9f;
    LI->f[1].grams = LI->weight * 0.1f;
    state_lock();
    g_state.nmap = 2, g_state.map[0] = 0, g_state.map[1] = 1;
    g_state.pause_layer = 178;
    state_unlock();
    ui_update(true);
    for (int i = 0; i < 30; i++) usleep(60000), lv_timer_handler();
    ui_update(true);
    state_lock();
    g_state.pause_layer = 0;
    state_unlock();
    if (SP) SP->spools[0].remaining = 820;
  } else if (what == 71 || what == 72 || what == 74) { // Startseite bereit, Auswahl Vorheizen, ohne PrintDock
    state_lock();
    for (int i = 0; i < 4; i++) g_state.ext[i].temp = 25, g_state.ext[i].target = 0;
    g_state.bed.temp = 24, g_state.bed.target = 0;
    state_unlock();
    if (what == 74 && SP) SP->online = false;
    ui_update(true);
    if (what == 74 && SP) SP->online = true;
    if (what == 72) vorheizen_cb(NULL);
  } else if (what >= 81 && what <= 88) { // Wartung: Köpfe, Anleitungen, Hilfe
    state_lock();
    static const int w[4] = { 4210, 2380, 1195, 640 }, r[4] = { 3, 61, 0, 1 };
    for (int i = 0; i < 4; i++) g_state.kopf[i].ok = true, g_state.kopf[i].wechsel = w[i] + 800, g_state.kopf[i].seit = w[i], g_state.kopf[i].wieder = r[i], g_state.kopf[i].fehler = i == 1, g_state.nozzle[i] = i == 2 ? 0.6f : 0.4f, g_state.highflow[i] = i == 2;
    g_state.ext[0].temp = 128;
    state_unlock();
    VS.v[0] = 1240, VS.v[1] = 610, VS.v[2] = 2550, VS.v[3] = 90;
    if (what == 81) koepfe_open(NULL);
    else if (what == 82) anleitungen_open(NULL);
    else if (what == 83) hilfe_liste(NULL);
    else if (what == 84) hilfe_open(1);
    else if (what == 85) an_start("Düse wechseln", duese_schritte, N_VON(duese_schritte), 2, 0);
    else if (what == 86) an_start("Düse wechseln", duese_schritte, N_VON(duese_schritte), 3, 0);
    else if (what == 87) an_start("Düse wechseln", duese_schritte, N_VON(duese_schritte), 8, 1);
    else an_start("Cold Pull", cold_schritte, N_VON(cold_schritte), 4, 0);
    ui_update(true);
  } else if (what >= 89 && what <= 91) { // später starten: Auswahl, geplant; Stromausfall
    if (what == 91) {
      g_cfg.power_resume = 1;
      state_lock();
      g_state.bed.temp = 52;
      memcpy(&st, &g_state, sizeof st);
      state_unlock();
      pl_fragen(&st);
      pl_lauf = false;
      g_cfg.power_resume = 0;
      return;
    }
    free(PR.ji);
    PR.ji = calloc(1, sizeof *PR.ji);
    PR.ji->ok = true;
    PR.ji->est = 13320;
    PR.schwer = false;
    snprintf(PR.name, sizeof PR.name, "Halterung Werkbank v3");
    sp_open_cb(NULL);
    if (what == 90) ov_close(NULL), sp_merken();
    ui_update(true);
    if (what == 90) SPT.an = false;
  } else if (what == 28) { // Bettkarte
    static mesh_t m = { .ok = true, .name = "default", .nx = 7, .ny = 7 };
    for (int y = 0; y < 7; y++)
      for (int x = 0; x < 7; x++) m.z[y][x] = 0.05f * (x - 3) - 0.03f * (y - 3) - 0.012f * ((x - 3) * (x - 3) + (y - 3) * (y - 3)) + 0.02f * ((x * 7 + y * 3) % 5) / 5 + 0.08f;
    mesh_open(NULL);
    static mesh_t junk;
    for (int i = 0; i < 40 && !mesh_take(&junk); i++) usleep(50000);
    mesh_sim(&m);
    for (int i = 0; i < 4; i++) usleep(60000), lv_timer_handler();
  } else if (what == 29) alarm_show(false, "Druck pausiert", "Am Kopf T1 kommt kein Filament mehr an – leer oder gerissen. Filament prüfen, neu einlegen und dann fortsetzen.");
  else if (what == 31) alarm_show(true, "Drucker angehalten", "MCU 'mcu' shutdown: Timer too close");
  else if (what >= 40 && what <= 53) { // Assistent Spule wechseln: ein Schritt je Bild
    static const int step[14] = { FS_PICK, FS_OUT, FS_UNLOAD, FS_PULL, FS_WHAT, FS_MAT, FS_COLOR, FS_INSERT, FS_LOAD, FS_DONE, FS_FAIL, FS_SOFTIN, FS_RESUME, FS_FLUSH };
    state_lock();
    g_state.job = JOB_IDLE;
    snprintf(g_state.main_state, sizeof g_state.main_state, "IDLE");
    slot_t s0 = g_state.slot[0];
    snprintf(g_state.feed[0].state, sizeof g_state.feed[0].state, "%s", what == 42 ? "unload_heating" : what == 48 ? "load_heating" : "");
    g_state.ext[0] = (heater_t){ 164, what == 42 || what == 48 ? 230 : 0, true };
    state_unlock();
    fw_start(-1, false);
    fw_from_slot(&FW.old, &s0);
    if (what >= 47) {
      FW.neu = (fw_fil_t){ .set = true, .type = "PETG", .vendor = "Generic", .name = "PETG Blau", .color = 0x1E88E5 };
      if (what == 51 || what == 53) FW.soft = true, snprintf(FW.neu.name, sizeof FW.neu.name, "TPU Blau"), snprintf(FW.neu.type, sizeof FW.neu.type, "TPU");
    }
    int go = step[what - 40];
    if (go == FS_FAIL) {
      state_lock();
      snprintf(g_state.feed[0].err, sizeof g_state.feed[0].err, "wheel_speed");
      state_unlock();
      fw_fail(FS_LOAD);
    } else if (go != FS_PICK) {
      FW.resume = go == FS_RESUME;
      fw_go(go);
    }
    if (what == 42 || what == 48) lv_timer_ready(FW.timer), lv_timer_handler();
    state_lock();
    g_state.slot[0] = s0;
    state_unlock();
  } else if (what == 54 || what == 55) { // Pause beim Vorbereiten: Zeile und Auswahl
    ui_debug_open(6);
    gv_sim(40, 0);
    if (what == 55) {
      snprintf(PR.path, sizeof PR.path, "Halterung_Werkbank_v3.gcode"); // die Beispieldatei gibt es wirklich
      prep_pause_cb(NULL);
      for (int i = 0; i < 25; i++) usleep(60000), lv_timer_handler();
      ly_pick(39);
      for (int i = 0; i < 12; i++) usleep(60000), lv_timer_handler();
    } else {
      prep_pause_done(40, 8.0f);
      lv_obj_update_layout(OV.body);
      lv_obj_scroll_to_y(OV.body, LV_COORD_MAX, LV_ANIM_OFF);
    }
  } else if (what == 56 || what == 57) { // Läuft gerade: Bett heizt / Messpunkte
    state_lock();
    g_state.job = JOB_IDLE;
    snprintf(g_state.main_state, sizeof g_state.main_state, "BED_LEVELING");
    snprintf(g_state.action_code, sizeof g_state.action_code, what == 56 ? "BED_PREHEATING" : "BED_LEVELING");
    g_state.bed.target = 55;
    g_state.bed.temp = what == 56 ? 41 : 55;
    g_state.mesh_point = what == 56 ? 0 : 14;
    g_state.mesh_total = 36;
    g_state.revision++;
    state_unlock();
    ui_update(true);
  } else if (what == 30) {
    do_screws();
  } else if (what == 21) { // KI-Überwachung in den Einstellungen
    state_lock();
    g_state.ai.present = g_state.ai.main = g_state.ai.on[0] = g_state.ai.on[1] = true;
    g_state.ai.on[2] = false;
    snprintf(g_state.ai.sen[0], 8, "high");
    snprintf(g_state.ai.sen[1], 8, "low");
    snprintf(g_state.ai.sen[2], 8, "medium");
    g_state.revision++;
    state_unlock();
    ui_update(true);
    lv_obj_update_layout(E.ai_box);
    lv_obj_scroll_to_y(lv_obj_get_parent(E.ai_box), lv_obj_get_y(E.ai_box) + lv_obj_get_scroll_y(lv_obj_get_parent(E.ai_box)) - 8, LV_ANIM_OFF);
  } else if (what == 22) { // Pause durch KI
    ui_debug_open(8);
    dlg_close(NULL);
    state_lock();
    g_state.pexc_id = 532, g_state.pexc_code = 2;
    g_state.revision++;
    state_unlock();
    PZ.phase = 1;
    PZ.since = lv_tick_get() - 5000;
    ui_update(true);
    state_lock();
    g_state.pexc_id = 0;
    state_unlock();
  } else if (what == 17 || what == 18) { // Kalibrierung: Druckplatte abnehmen / auflegen, während schon ein Hinweis offen ist
    notice("Hinweis", "Ein anderer Dialog ist gerade offen.");
    rest_enter(3);
    M.running = what == 17 ? TAG_XY1 : TAG_MESH;
    if (what == 17) EM.phase = E_REINIGEN, EM.kopf = PDS_TOOLS - 1, EM.kette = false; // letzter Kopf ist sauber
    state_lock();
    g_state.done_tag = what == 17 ? TAG_XY1 : TAG_MESH_PLATE;
    g_state.done_ok = what == 17;
    snprintf(g_state.done_msg, sizeof g_state.done_msg, "%s", what == 17 ? "" : "The plate has been removed");
    g_state.done_seq++;
    g_state.revision++;
    state_unlock();
    ui_update(true);
    printf("Dialog wartet: %d, Display wach: %s\n", dlg_nwait, rest ? "nein" : "ja");
    dlg_close(NULL);
  } else {
    status_close(NULL);
    fe_close(NULL);
    ov_close(NULL);
    dlg_nwait = 0;
    dlg_close(NULL);
    alarm_close();
    M.running = 0;
    M.wait = NULL;
    ui_wake();
    if (SP) SP->update_ver[0] = 0;
  }
  if (what != 29 && what != 31) alarm_close(); // auf den Bildern soll der Dialog darunter zu sehen sein
}

// Ablauf-Test: tut, was ein Mensch am Display täte, und protokolliert die Anzeige
// Pause beim Vorbereiten gegen tests/fake_pause.py durchspielen; 1 = alles wie erwartet
static void pump_ui(int n) {
  for (int i = 0; i < n; i++) usleep(30000), lv_timer_handler();
}
static jobinfo_t *test_jobinfo(void) {
  jobinfo_t *j = calloc(1, sizeof *j);
  snprintf(j->path, sizeof j->path, "%s", PR.path);
  j->ok = true;
  j->est = 3600;
  j->n = 1;
  snprintf(j->f[0].type, sizeof j->f[0].type, "PLA");
  j->f[0].used = true;
  j->f[0].temp = 220;
  j->f[0].flow = 0.98f;
  return j;
}
// Test: geplanter Start, Leise-Modus, Stromausfall – alles, was ohne Zutun etwas auslöst
int ui_komfort_test(void) {
#define CHECK(c, t) do { bool ok_ = (c); printf("%s  %s\n", ok_ ? "ok  " : "FEHLT", t); bad += !ok_; } while (0)
  int bad = 0;
  state_t st;
#define PLAN() do { while (dlg) dlg_close(NULL); free(PR.ji); PR.ji = test_jobinfo(); for (int i = 0; i < PR.ji->n; i++) PR.map[i] = 0; SPT.wahl = time(NULL) + 600; sp_merken(); state_lock(); g_state.job = JOB_IDLE; g_state.nexc = 0; for (int i = 0; i < 4; i++) g_state.slot[i].loaded = true; snprintf(g_state.main_state, sizeof g_state.main_state, "IDLE"); memcpy(&st, &g_state, sizeof st); state_unlock(); } while (0)
  int n = druck_starts;
  PLAN();
  sp_tick(&st);
  CHECK(SPT.an && druck_starts == n, "vor der Zeit passiert nichts");
  SPT.wann = time(NULL) - 1;
  sp_tick(&st);
  CHECK(!SPT.an && druck_starts == n + 1, "zur Zeit startet er genau einmal");
  sp_tick(&st);
  CHECK(druck_starts == n + 1, "kein zweiter Start");
  PLAN();
  st.job = JOB_PRINTING;
  sp_tick(&st);
  st.job = JOB_COMPLETE;
  SPT.wann = time(NULL) - 1;
  sp_tick(&st);
  CHECK(!SPT.an && druck_starts == n + 1, "anderer Druck dazwischen: Start fällt aus");
  PLAN();
  SPT.wann = time(NULL) - 1;
  st.slot[0].loaded = false;
  sp_tick(&st);
  CHECK(!SPT.an && druck_starts == n + 1, "leerer Kopf: Start fällt aus");
  PLAN();
  SPT.wann = time(NULL) - 1;
  snprintf(st.main_state, sizeof st.main_state, "BED_LEVELING");
  sp_tick(&st);
  CHECK(SPT.an && druck_starts == n + 1, "Drucker beschäftigt: wartet");
  SPT.wann = time(NULL) - 1000;
  sp_tick(&st);
  CHECK(!SPT.an && druck_starts == n + 1, "nach 15 Minuten fällt er aus");
  PLAN();
  SPT.wann = time(NULL) - 1;
  st.nexc = 1;
  sp_tick(&st);
  CHECK(!SPT.an && druck_starts == n + 1, "offene Störung: Start fällt aus");
  while (dlg) dlg_close(NULL);

  g_cfg.quiet_from = 0, g_cfg.quiet_to = 24;
  st.job = JOB_PRINTING, st.layer = 0, st.speed_factor = 1;
  leise_tick(&st);
  CHECK(!LS.wirkt, "leise: wartet auf die erste Schicht");
  st.layer = 1;
  leise_tick(&st);
  CHECK(LS.wirkt, "leise: ab Schicht 1");
  LS.zuletzt = 0;
  st.speed_factor = 0.8f;
  leise_tick(&st);
  CHECK(!LS.wirkt, "leise: von Hand geändertes Tempo bleibt");
  leise_tick(&st);
  CHECK(!LS.wirkt, "leise: greift nicht wieder ein");
  st.job = JOB_COMPLETE;
  leise_tick(&st);
  g_cfg.quiet_from = g_cfg.quiet_to = -1;

  st.pl_valid = true, st.klippy = KLIPPY_READY, st.job = JOB_IDLE;
  g_cfg.power_resume = 1;
  st.bed.temp = 30;
  pl_fragen(&st);
  CHECK(!pl_lauf, "Stromausfall, Bett kalt: fragt nur");
  while (dlg) dlg_close(NULL);
  st.bed.temp = 55;
  pl_fragen(&st);
  CHECK(pl_lauf, "Stromausfall, Bett warm: läuft an");
  pl_tick(&st);
  CHECK(pl_lauf, "wartet zwei Minuten");
  st.bed.temp = 36;
  pl_tick(&st);
  CHECK(!pl_lauf && dlg, "Bett kühlt aus: fragt statt loszulegen");
  while (dlg) dlg_close(NULL);
  g_cfg.power_resume = 0;
  pl_fragen(&st);
  CHECK(!pl_lauf, "ausgeschaltet: fragt nur");
  while (dlg) dlg_close(NULL);
#undef PLAN
#undef CHECK
  return bad == 0;
}

// Test: Pfeile bewegen in die gezeigte Richtung und bleiben in den Grenzen
int ui_steuern_test(void) {
#define CHECK(c, t) do { bool ok_ = (c); printf("%s  %s\n", ok_ ? "ok  " : "FEHLT", t); bad += !ok_; } while (0)
  int bad = 0;
  float p[3] = { 135, 135, 100 }, z;
  CHECK(pfeile[4].achse == 2 && pfeile[4].dir < 0 && pfeile[4].bild == &sym_hoch, "Pfeil hoch: Bett hoch, Z wird kleiner");
  CHECK(pfeile[5].achse == 2 && pfeile[5].dir > 0 && pfeile[5].bild == &sym_runter, "Pfeil runter: Bett runter, Z wird größer");
  CHECK(!jog_ziel(p, 2, -1, 10, &z) && z == 90, "Bett 10 mm hoch");
  p[2] = 30;
  CHECK(!jog_ziel(p, 2, -1, 50, &z) && z == 5, "großer Schritt hält 5 mm vor der Düse");
  p[2] = 5;
  CHECK(jog_ziel(p, 2, -1, 10, &z), "großer Schritt nahe der Düse gesperrt");
  CHECK(!jog_ziel(p, 2, -1, 1, &z) && z == 4, "kleiner Schritt geht weiter");
  p[2] = .5f;
  CHECK(!jog_ziel(p, 2, -1, 1, &z) && z == 0, "nie unter 0");
  p[2] = 0;
  CHECK(jog_ziel(p, 2, -1, 1, &z), "bei 0 ist Schluss");
  CHECK(!jog_ziel(p, 2, 1, 50, &z) && z == 50, "Bett runter geht immer");
  p[2] = 100, p[1] = 260;
  CHECK(!jog_ziel(p, 1, 1, 50, &z) && z == 270, "hinten Halt vor den Ablagen");
  p[1] = 332;
  CHECK(jog_ziel(p, 0, 1, 10, &z) && jog_ziel(p, 0, -1, 10, &z) && jog_ziel(p, 1, 1, 1, &z), "bei den Ablagen kein seitliches Fahren");
  CHECK(!jog_ziel(p, 1, -1, 10, &z) && z == 270, "bei den Ablagen nur nach vorne");
  char g[160];
  float n[3] = { 135, 135, 3 };
  kopf_befehl(g, sizeof g, 1, true, n);
  CHECK(!strcmp(g, "G90\nG1 Z20.0 F600\nT1 A0\nM400"), "Kopf holen: erst Bett absenken");
  n[2] = 200;
  kopf_befehl(g, sizeof g, -1, true, n);
  CHECK(!strcmp(g, "PARK_EXTRUDER\nM400"), "Kopf ablegen: Bett ist schon tief genug");
  kopf_befehl(g, sizeof g, 0, false, n);
  CHECK(!strncmp(g, "G28\nG90\nG1 Z20.0", 16), "ohne Grundstellung erst G28, dann absenken");
#undef CHECK
  return bad == 0;
}

// Endless Print ohne Drucker: Antworten, Bilder und Zeit kommen vom Test
static state_t elt;
static void elt_quad(uint16_t *h, float x0, float y0, float x1, float y1, float z) {
  for (int y = (int)(y0 / SZ_FELD); y < (int)(y1 / SZ_FELD); y++)
    for (int x = (int)(x0 / SZ_FELD); x < (int)(x1 / SZ_FELD); x++) h[y * SZ_RASTER + x] = (uint16_t)(z * 10);
}
static camimg_t *elt_bild(int teil, float hell) { // teil: Kantenlänge eines hellen Teils in Bildpunkten, 0 = leere Platte
  camimg_t *c = calloc(1, sizeof *c);
  int W = 448, H = 252;
  uint8_t *p = malloc((size_t)W * H * 4);
  uint32_t r = 7;
  for (int i = 0; i < W * H; i++) {
    int x = i % W, y = i / W;
    r = r * 1103515245u + 12345u;
    float v = (y < 40 ? 130 : y > 220 ? 70 : 60 + x / 12.f) + (int)(r >> 16 & 7) - 3;
    if (x >= 200 && x < 200 + teil && y >= 180 && y < 180 + teil) v = 190;
    v *= hell;
    p[4 * i] = p[4 * i + 1] = p[4 * i + 2] = (uint8_t)(v > 255 ? 255 : v);
    p[4 * i + 3] = 255;
  }
  c->ok = true;
  c->dsc.header.magic = LV_IMAGE_HEADER_MAGIC;
  c->dsc.header.cf = LV_COLOR_FORMAT_ARGB8888;
  c->dsc.header.w = W, c->dsc.header.h = H, c->dsc.header.stride = W * 4;
  c->dsc.data = p;
  c->dsc.data_size = (uint32_t)(W * H * 4);
  return c;
}
static void elt_tick(uint32_t ms) { EL.vor += ms; el_tick(&elt); }
static void elt_ok(bool ok, const char *msg) {
  elt.done_seq++;
  elt.done_tag = EL.tag;
  elt.done_ok = ok;
  snprintf(elt.done_msg, sizeof elt.done_msg, "%s", msg);
  cal_check(&elt); // derselbe Weg wie am Gerät
}
static void elt_hoch(void) { // vor dem Foto mit Teil fährt das Bett auf die Fotohöhe
  if (EL.ph != EL_VORHER || EL.pose) return;
  for (int i = 0; i < 40 && !EL.wartet && EL.ph == EL_VORHER; i++) elt_tick(1000);
  if (EL.ph != EL_VORHER) return;
  state_lock(), g_state.pos[2] = EL_FOTO_Z, state_unlock();
  elt_ok(true, "");
}
static void elt_foto(int teil, float hell) {
  elt_hoch();
  for (int i = 0; i < 40 && !EL.will_foto; i++) elt_tick(1000);
  for (int i = 0; i < 3 && EL.will_foto; i++) el_kamera(elt_bild(teil, hell));
  if (EL.ph == EL_FOTO && EL.zeigen) elt_tick(7000);
}
static void elt_zu(void) {
  while (dlg) dlg_close(NULL);
  if (AL.root) lv_obj_delete(AL.root), AL.root = NULL;
}
static void elt_anfang(int n) { // drei Kopien einer Datei, erster Druck startet
  elt_zu();
  if (el_an()) el_beenden();
  elt_zu();
  free(PR.ji);
  snprintf(PR.path, sizeof PR.path, "teil.gcode");
  PR.ji = test_jobinfo();
  EL.ji = *PR.ji;
  EL.reiter = 1, EL.datei = true, EL.mal = n, EL.njob = n, EL.letztes = false;
  snprintf(EL.path, sizeof EL.path, "teil.gcode");
  snprintf(EL.name, sizeof EL.name, "Halterung Werkbank");
  for (int i = 0; i < n; i++) snprintf(EL.job[i].name, sizeof EL.job[i].name, "%s", EL.name);
  memset(EL.map, 0, sizeof EL.map);
  state_lock();
  g_state.job = JOB_IDLE, g_state.nexc = 0, g_state.klippy = KLIPPY_READY, g_state.nobj = 0;
  g_state.ai.present = g_state.ai.main = g_state.ai.on[1] = true;
  g_state.homed_xyz = g_state.has_pos = true;
  g_state.pos[2] = 200;
  g_state.active_tool = 1;
  g_cfg.endless_geprueft = 1;
  for (int i = 0; i < 4; i++) g_state.halter[i] = 1;
  for (int i = 0; i < 4; i++) g_state.slot[i].loaded = true, g_state.ext[i].temp = 30;
  g_state.bed.temp = 60;
  memcpy(&elt, &g_state, sizeof elt);
  state_unlock();
  el_beginnen();
}
static void elt_job(job_t j) {
  elt.job = j;
  state_lock();
  g_state.job = j;
  state_unlock();
  elt_tick(1000);
}
static void elt_druck(void) { // Druck läuft durch, Teil steht in der Mitte
  static uint16_t h[SZ_RASTER * SZ_RASTER];
  memset(h, 0, sizeof h);
  elt_quad(h, 105, 90, 165, 150, 30);
  elt_job(JOB_PRINTING);
  el_lage(h, &EL.lage);
  EL.lage_da = true;
  elt_job(JOB_COMPLETE);
}
static void elt_schieben(void) { // von „kalt“ bis zum Foto danach
  elt.bed.temp = 29;
  elt_tick(1000);
  elt_ok(true, "");
  elt_tick(3000);
  for (int i = 0; i < 400 && EL.ph == EL_BAHN; i++) elt_ok(true, "");
  if (EL.ph == EL_POSE) elt_ok(true, "");
}
int ui_endless_test(void) {
#define CHECK(c, t) do { bool ok_ = (c); printf("%s  %s\n", ok_ ? "ok  " : "FEHLT", t); bad += !ok_; } while (0)
  int bad = 0, wo[4];
  static uint16_t h[SZ_RASTER * SZ_RASTER];
  static el_lage_t l;
  static el_foto_t a, b;
  // Lage
  elt_quad(h, 105, 90, 165, 150, 30);
  el_lage(h, &l);
  CHECK(!l.grund[0] && fabsf(l.hoehe - 30) < .1f && fabsf(l.bahn[0] - 135) < 3, "ein Teil: erste Bahn geht durch die Mitte");
  CHECK(l.n >= 2 && el_frei_um(h, l.tx, l.ty), "Antastpunkt ist frei");
  CHECK(!el_frei_um(h, 135, 135), "Bettmitte wäre im Teil");
  elt_quad(h, 200, 90, 220, 110, 6);
  el_lage(h, &l);
  CHECK(strstr(l.grund, "6,0 mm"), "zu flaches Teil daneben wird abgelehnt");
  memset(h, 0, sizeof h);
  elt_quad(h, 105, 90, 165, 150, 30);
  elt_quad(h, 90, 75, 180, 78, .2f);
  el_lage(h, &l);
  CHECK(strstr(l.grund, "Skirt"), "loser Rand wird abgelehnt");
  memset(h, 0, sizeof h);
  elt_quad(h, 105, 90, 165, 150, 150);
  el_lage(h, &l);
  CHECK(strstr(l.grund, "kippt"), "zu hohes Teil wird abgelehnt");
  memset(h, 0, sizeof h);
  elt_quad(h, 105, 60, 165, 110, 60);
  el_lage(h, &l);
  CHECK(strstr(l.grund, "Vorne"), "hohes Teil vorne passt nicht unter den Kopf beim Foto");
  memset(h, 0, sizeof h);
  elt_quad(h, 105, 105, 165, 150, 100);
  el_lage(h, &l);
  CHECK(!l.grund[0], "hohes Teil weiter hinten geht");
  memset(h, 0, sizeof h);
  elt_quad(h, 105, 200, 165, 240, 30);
  el_lage(h, &l);
  CHECK(strstr(l.grund, "Hinten"), "zu weit hinten wird abgelehnt");
  memset(h, 0, sizeof h);
  elt_quad(h, 30, 30, 240, 175, 30);
  el_lage(h, &l);
  CHECK(strstr(l.grund, "zu voll"), "volle Platte wird abgelehnt");
  memset(h, 0, sizeof h);
  el_lage(h, &l);
  CHECK(l.grund[0], "leere Datei wird abgelehnt");
  // echte Datei durch den Leser: zwei Klötze, Startlinie im Startcode zählt nicht mit
  sz_info_t z = { 0 };
  sz_ruhe(false);
  sz_zeige("kloetze.gcode", 0, true);
  for (int i = 0; i < 200 && !z.ok && !z.fehler; i++) usleep(30000), sz_info(&z);
  CHECK(z.ok && sz_raster(h), "Datei gelesen");
  el_lage(h, &l);
  CHECK(!l.grund[0] && fabsf(l.hoehe - 12) < .1f && fabsf(l.y1 - 150) <= 3, "Höhe und hintere Kante aus der Datei");
  CHECK(fabsf(l.bahn[0] - 100) < 3 && fabsf(l.bahn[1] - 170) < 3, "je Teil eine Bahn durch die Mitte");
  sz_zeige("", 0, false);
  // Fotos
  camimg_t *c = elt_bild(0, 1);
  el_foto_lesen(c, &a), data_free_camera(c);
  c = elt_bild(0, .8f), el_foto_lesen(c, &b), data_free_camera(c);
  CHECK(el_vergleich(&a, 1, &b, wo) == 0, "gleiche Platte bei anderem Licht ist frei");
  c = elt_bild(24, 1), el_foto_lesen(c, &b), data_free_camera(c);
  CHECK(el_vergleich(&a, 1, &b, wo) >= EL_ANDERS && wo[0] == 25, "kleiner Rest wird gefunden");
  c = elt_bild(0, .1f), el_foto_lesen(c, &b), data_free_camera(c);
  CHECK(el_vergleich(&a, 1, &b, wo) < 0, "dunkles Bild zählt nicht als frei");
  c = elt_bild(0, 1);
  uint8_t *px = (uint8_t *)c->dsc.data;
  for (int y = 0; y < 40; y++) for (int x = 0; x < 448; x++) px[(y * 448 + x) * 4] = px[(y * 448 + x) * 4 + 1] = px[(y * 448 + x) * 4 + 2] = 250;
  el_foto_lesen(c, &b), data_free_camera(c);
  CHECK(el_vergleich(&a, 1, &b, wo) == 0, "Änderung am Gehäuse über der Platte zählt nicht");
  c = elt_bild(0, 1);
  px = (uint8_t *)c->dsc.data;
  for (int y = 180; y < 204; y++) for (int x = 200; x < 224; x++) { // rot, aber so hell wie die Platte
    uint8_t *q = px + (y * 448 + x) * 4;
    float v = q[1];
    q[0] = q[1] = (uint8_t)(v * .72f), q[2] = (uint8_t)fminf(255, v * 1.65f);
  }
  el_foto_lesen(c, &b), data_free_camera(c);
  CHECK(el_vergleich(&a, 1, &b, wo) >= EL_ANDERS, "rotes Teil wird an der Farbe erkannt");
  // ganzer Ablauf
  int n = druck_starts;
  elt_anfang(2);
  CHECK(EL.ph == EL_FAHRT && strstr(EL.letzter, "G28\n") && druck_starts == n, "erst die leere Platte anfahren");
  elt_ok(true, "");
  elt_foto(0, 1);
  CHECK(EL.ph == EL_START && druck_starts == n + 1, "nach dem Foto startet der erste Druck");
  elt_druck();
  CHECK(EL.ph == EL_VORHER, "nach dem Druck kommt das Foto mit Teil");
  elt_tick(16000);
  CHECK(strstr(EL.letzter, "G1 Z50") && strstr(EL.letzter, "SET_KINEMATIC_POSITION") && !strstr(EL.letzter, "G28") && !EL.will_foto, "erst das Bett auf die Fotohöhe, ohne Referenzieren");
  elt_foto(60, 1);
  CHECK(EL.ph == EL_KUEHL && EL.sieht, "Kamera erkennt das Teil, Platte kühlt ab");
  elt_tick(600000);
  CHECK(EL.ph == EL_KUEHL, "warme Platte: nichts bewegt sich");
  elt.bed.temp = 29, elt.ext[1].temp = 120;
  elt_tick(1000);
  CHECK(EL.ph == EL_KUEHL, "heiße Düse: nichts bewegt sich");
  elt.ext[1].temp = 40;
  elt_tick(1000);
  CHECK(EL.ph == EL_HOME && strstr(EL.letzter, "SET_KINEMATIC_POSITION") && !strstr(EL.letzter, "G28") && !strstr(EL.letzter, "A0") && strstr(EL.letzter, "TIMEOUT=3600"), "kein Referenzieren, kein Werkzeug, Leerlauf verlängert");
  elt_ok(true, "");
  elt_tick(3000);
  CHECK(EL.ph == EL_BAHN && EL.kopf == 1 && strstr(EL.letzter, "G1 Z45.0 F900\nG1 X"), "erst das Bett auf sichere Höhe, dann hinter die Teile");
  elt_ok(true, "");
  CHECK(strstr(EL.letzter, "G1 Z15.0") && strstr(EL.letzter, "CURRENT=0.80"), "absetzen knapp unter der Oberkante, weniger Strom");
  float y = 999;
  bool runter = true, vorne = false, einmessen = false;
  while (EL.ph == EL_BAHN && EL.bahn == 0) {
    elt_ok(true, "");
    char *p = strstr(EL.letzter, "G90\nG1 Y");
    if (p) {
      float v = (float)atof(p + 8);
      runter &= v < y;
      y = v;
      vorne |= v == EL_ENDE_Y;
    }
    if (EL.bahn == 0 && strstr(EL.letzter, "CURRENT=1.20")) einmessen = strstr(EL.letzter, "G1 Z45.0") && !strstr(EL.letzter, "G28");
  }
  CHECK(runter && vorne, "geschoben wird nur nach vorne, bis zur Kante");
  CHECK(einmessen, "nach der Bahn: anheben, voller Strom, kein G28");
  for (int i = 0; i < 400 && EL.ph == EL_BAHN; i++) elt_ok(true, "");
  CHECK(EL.ph == EL_POSE && strstr(EL.letzter, "X5 Y5") && !strstr(EL.letzter, "G28"), "danach dieselbe Stellung wie beim Foto der leeren Platte");
  elt_ok(true, "");
  for (int i = 0; i < 40 && !EL.will_foto; i++) elt_tick(1000);
  for (int i = 0; i < 3 && EL.will_foto; i++) el_kamera(elt_bild(40, 1));
  elt_tick(3000);
  CHECK(EL.ph == EL_FOTO && EL.zeigen && EL.nachgeschoben == 0, "Foto nach dem ersten Schieben bleibt stehen, bevor es weitergeht");
  elt_tick(4000);
  CHECK(EL.ph == EL_BAHN && EL.bahn == 0 && EL.nachgeschoben == 1 && !strstr(EL.letzter, " A0"), "liegt noch etwas: ein zweites Mal schieben, ohne Werkzeug");
  for (int i = 0; i < 400 && EL.ph != EL_FOTO; i++) elt_ok(true, "");
  elt_foto(0, .9f);
  CHECK(EL.ph == EL_KI && strstr(EL.letzter, "G28 I") && strstr(EL.letzter, "DETECT_BED"), "Foto frei: referenzieren am freien Punkt, dann die KI");
  elt_ok(true, "");
  CHECK(EL.ph == EL_PLATTE && strstr(EL.letzter, "DETECT_BED_PLATE") && strstr(EL.letzter, "G28 I"), "dann wird die Druckplatte geprüft");
  elt_ok(true, "");
  CHECK(EL.ph == EL_FREI && druck_starts == n + 1, "frei: Wartezeit läuft");
  elt_tick(29000);
  CHECK(druck_starts == n + 1, "vor Ablauf startet nichts");
  elt_tick(2000);
  CHECK(druck_starts == n + 2 && EL.ph == EL_START, "danach startet genau ein Druck");
  elt_druck();
  CHECK(EL.ph == EL_ENDE && EL.fertig == 2, "letztes Teil bleibt liegen, fertig");
  elt_tick(60000);
  CHECK(druck_starts == n + 2, "danach startet nichts mehr");
  // Störungen
#define BIS_KUEHL() do { elt_anfang(3); elt_ok(true, ""); elt_foto(0, 1); elt_druck(); elt_foto(60, 1); } while (0)
  BIS_KUEHL();
  n = druck_starts;
  elt_schieben();
  elt_foto(40, 1);
  for (int i = 0; i < 400 && EL.ph != EL_FOTO; i++) elt_ok(true, "");
  elt_foto(40, 1);
  elt_tick(600000);
  CHECK(EL.ph == EL_HALT && EL.nochmal && druck_starts == n, "auch nach dem zweiten Schieben belegt: Mensch muss ran");
  el_frei_cb(NULL);
  elt_foto(40, 1);
  CHECK(EL.ph == EL_FREI && EL.nref == 2, "„Platte ist frei“ merkt sich das Aussehen");
  BIS_KUEHL();
  n = druck_starts;
  elt_schieben();
  elt_foto(0, 1);
  elt_ok(false, "detected dirty bed");
  elt_tick(600000);
  CHECK(EL.ph == EL_HALT && !EL.nochmal && druck_starts == n, "KI sieht etwas: nichts startet");
  BIS_KUEHL();
  n = druck_starts;
  elt_schieben();
  elt.ai.on[1] = false;
  state_lock(), g_state.ai.on[1] = false, state_unlock();
  elt_foto(0, 1);
  CHECK(EL.ph == EL_HALT, "KI ausgeschaltet: nicht frei");
  BIS_KUEHL();
  elt_schieben();
  for (int i = 0; i < 40 && !EL.will_foto; i++) elt_tick(1000);
  elt_tick(31000);
  CHECK(EL.ph == EL_HALT, "kein Kamerabild: nicht frei");
  elt_anfang(3), elt_ok(true, ""), elt_foto(0, 1), elt_druck(), elt_foto(0, 1);
  CHECK(EL.ph == EL_KUEHL && !EL.sieht, "Kamera sieht das Teil vorher nicht");
  elt_schieben();
  elt_foto(0, 1);
  CHECK(EL.ph == EL_HALT, "dann zählt ihr „frei“ auch nachher nicht");
  BIS_KUEHL();
  elt.bed.temp = 29;
  elt_tick(1000), elt_ok(true, ""), elt_tick(3000);
  elt_ok(true, ""), elt_ok(true, "");
  el_stopp_cb(NULL);
  elt_ok(true, "");
  CHECK(EL.ph == EL_BAHN && strstr(EL.letzter, "G1 Z45.0") && strstr(EL.letzter, "CURRENT=1.20"), "Stopp mitten in der Bahn hebt den Kopf an");
  elt_ok(true, "");
  CHECK(EL.ph == EL_AUS, "danach ist Schluss");
  BIS_KUEHL();
  elt.bed.temp = 29;
  elt_tick(1000), elt_ok(true, ""), elt_tick(3000);
  elt_ok(false, "Move out of range");
  CHECK(EL.ph == EL_HALT && !EL.geschoben, "Fehler beim Schieben: anhalten, Strom zurück");
  BIS_KUEHL();
  g_cfg.endless_geprueft = 0;
  elt.bed.temp = 29;
  elt_tick(1000), elt_ok(true, ""), elt_tick(3000), elt_ok(true, "");
  elt_tick(600000);
  CHECK(EL.ph == EL_FRAGE && !strstr(EL.letzter, "Z1.5"), "erstes Mal: über den Teilen halten und fragen");
  g_cfg.path[0] = 0; // im Test nichts speichern
  el_steht_cb(NULL);
  CHECK(EL.ph == EL_BAHN && strstr(EL.letzter, "Z15.0") && g_cfg.endless_geprueft, "nach dem Ja geht es weiter, gefragt wird nur einmal");
  elt_anfang(3), elt_ok(true, ""), elt_foto(0, 1), elt_druck();
  state_lock(), g_state.pos[2] = 90, state_unlock();
  elt_tick(16000);
  CHECK(EL.ph == EL_HALT && !strstr(EL.letzter, "G1 Z50 F900"), "Bett nach dem Druck woanders: es fährt nicht zum Foto");
  BIS_KUEHL();
  state_lock(), g_state.pos[2] = 90, state_unlock();
  elt.bed.temp = 29;
  elt_tick(1000);
  CHECK(EL.ph == EL_HALT, "Bett steht woanders als nach dem Druck: nichts bewegt sich");
  BIS_KUEHL();
  elt_job(JOB_PRINTING);
  CHECK(EL.ph == EL_AUS, "fremder Druck beendet den Ablauf");
  elt_anfang(3), elt_ok(true, ""), elt_foto(0, 1);
  elt_job(JOB_PRINTING), elt_job(JOB_CANCELLED);
  CHECK(EL.ph == EL_AUS, "abgebrochener Druck beendet den Ablauf");
  elt_anfang(3), elt_ok(true, ""), elt_foto(0, 1);
  elt_job(JOB_PRINTING);
  snprintf(EL.lage.grund, sizeof EL.lage.grund, "Zu flach.");
  EL.lage_da = true;
  elt_job(JOB_COMPLETE);
  elt_tick(1000);
  CHECK(EL.ph == EL_HALT, "zu flach: von Hand, der Kopf fährt nicht los");
  BIS_KUEHL();
  elt.klippy = KLIPPY_SHUTDOWN;
  elt_tick(1000);
  CHECK(EL.ph == EL_AUS, "Klipper angehalten beendet den Ablauf");
  elt_zu();
#undef CHECK
  return bad == 0;
}
// Derselbe Ablauf über HTTP gegen tests/fake_endless.py: Befehle, Antworten, Zustand und Kamera laufen auf dem echten Weg
int ui_endless_live(void) { // 1 läuft, 0 fertig, -1 hängt oder abgebrochen
  static uint32_t los;
  static el_ph_t zuletzt;
  if (!los) {
    los = lv_tick_get();
    free(PR.ji);
    snprintf(PR.path, sizeof PR.path, "kloetze.gcode");
    PR.ji = test_jobinfo();
    EL.ji = *PR.ji;
    EL.reiter = 1, EL.datei = true, EL.mal = EL.njob = 3;
    snprintf(EL.path, sizeof EL.path, "%s", PR.path);
    snprintf(EL.name, sizeof EL.name, "Klötze");
    el_beginnen();
    return el_an() ? 1 : -1;
  }
  EL.vor += 200; // Wartezeiten laufen fünfmal so schnell
  if (EL.ph == EL_FRAGE) el_steht_cb(NULL);
  if (EL.ph != zuletzt) printf("Phase %d\n", zuletzt = EL.ph);
  if (EL.ph == EL_ENDE) return EL.fertig == 3 && EL.geraeumt == 2 && !EL.nachgeschoben ? 0 : -1;
  return EL.ph == EL_AUS || EL.ph == EL_HALT || lv_tick_elaps(los) > 240000 ? -1 : 1;
}
// Bilder für die Anleitung, 0–9
static void elt_zeigen(int was) {
  if (was == 0) {
    el_open((lv_event_t *)&elt); // nur „vom Benutzer“, das Ereignis wird nicht gelesen
    EL.reiter = 0;
    for (int i = 0; SP && i < 2; i++) snprintf(EL.job[EL.njob++].id, 48, "%s", SP->jobs[i].id);
    el_open(NULL);
    return;
  }
  if (was == 1) {
    elt_anfang(8);
    el_beenden();
    EL.datei = true, EL.reiter = 1, EL.mal = 8;
    el_open(NULL);
    return;
  }
  elt_anfang(8), elt_ok(true, ""), elt_foto(0, 1);
  if (was == 8) { elt_job(JOB_PRINTING); EL.lage_da = true; ov_open(24, "", true); el_ansicht(); return; }
  elt_druck(), elt_foto(70, 1);
  if (was == 9) {
    g_cfg.endless_geprueft = 0;
    elt.bed.temp = 29;
    elt_tick(1000), elt_ok(true, ""), elt_tick(3000), elt_ok(true, "");
    elt_zu();
    el_ansicht();
    return;
  }
  state_lock(), g_state.bed.temp = 41, state_unlock();
  if (was >= 3) {
    elt.bed.temp = 29;
    elt_tick(1000), elt_ok(true, ""), elt_tick(3000);
    for (int i = 0; i < 3; i++) elt_ok(true, "");
  }
  if (was >= 4) {
    for (int i = 0; i < 400 && EL.ph == EL_BAHN; i++) elt_ok(true, "");
    elt_ok(true, "");
  }
  if (was == 4) elt_foto(0, 1);
  if (was == 5) elt_foto(0, 1), elt_ok(true, ""), elt_ok(true, "");
  if (was == 6) {
    elt_foto(40, 1);
    for (int i = 0; i < 400 && EL.ph != EL_FOTO; i++) elt_ok(true, "");
    elt_foto(40, 1);
  }
  if (was == 7) el_phase(EL_ENDE), EL.fertig = 8, EL.geraeumt = 7, EL.nachgeschoben = 1, EL.zeit = 41000;
  elt_zu();
  el_ansicht();
}

int ui_pause_test(const char *file) {
#define CHECK(c, t) do { bool ok_ = (c); printf("%s  %s\n", ok_ ? "ok  " : "FEHLT", t); bad += !ok_; } while (0)
  int bad = 0;
  prep_open(file, "Test");
  CHECK(OV.kind == 6, "Vorbereiten offen");
  free(PR.ji);
  PR.ji = test_jobinfo();
  prep_build();
  PR.map[0] = 2; // von Hand zugeordnet
  prep_pause_cb(NULL);
  for (int i = 0; i < 200 && !LY.init; i++) pump_ui(1);
  pump_ui(20);
  CHECK(OV.kind == 12 && LY.init, "Schichten zum Aussuchen offen");
  ly_pick(39);
  pump_ui(20);
  int no = gv_number(LY.sel);
  ly_pause_cb(NULL);
  pump_ui(3);
  CHECK(OV.kind == 6 && PR.pause == no && no > 1 && PR.pause_z > 0, "Schicht übernommen, zurück beim Vorbereiten");
  printf("      Schicht %d bei %.2f mm\n", PR.pause, PR.pause_z);
  CHECK(PR.map[0] == 2, "Zuordnung von Hand bleibt");
  prep_pause_cb(NULL);
  pump_ui(20);
  ov_close(NULL); // Kreuz
  pump_ui(3);
  CHECK(OV.kind == 6 && PR.pause == no, "Kreuz führt zurück, Pause bleibt");
  prep_pause_cb(NULL);
  pump_ui(20);
  ly_nopause_cb(NULL);
  pump_ui(3);
  CHECK(OV.kind == 6 && PR.pause == 0, "Ohne Pause");
  prep_pause_cb(NULL);
  for (int i = 0; i < 200 && !LY.init; i++) pump_ui(1);
  ly_pick(39);
  pump_ui(20);
  ly_pause_cb(NULL);
  pump_ui(3);
  prep_start_cb(NULL);
  pump_ui(3);
  CHECK(OV.kind == 17 || dlg, "fragt nach der freien Platte");
  if (OV.kind == 17) pf_ja_cb(NULL);
  else dlg_ok(NULL);
  pump_ui(20);
  CHECK(OV.kind == 0, "gestartet");

  // Ruhe: der Block wandert, „nur dunkler“ schaltet nach 10 Minuten um
  g_cfg.sleep_mode = 0;
  rest_enter(1);
  ui_sleep_tick();
  CHECK(!SV.root, "nur dunkler: zuerst bleibt die Oberfläche");
  rest_since -= SAVER_AFTER_DIM_MS + 1000;
  ui_sleep_tick();
  CHECK(SV.root != NULL, "nach 10 Minuten wandernde Anzeige");
  for (int busy = 0; busy < 2 && SV.root; busy++) {
    int x0 = 999, x1 = 0, y0 = 999, y1 = 0, same = 0, px = -1, py = -1;
    bool inside = true;
    for (int m = 0; m < 240; m++) {
      saver_move(busy, 1800000000 + m * 60);
      lv_obj_update_layout(SV.box);
      int x = lv_obj_get_x(SV.box), y = lv_obj_get_y(SV.box);
      same += x == px && y == py, px = x, py = y;
      x0 = x < x0 ? x : x0, x1 = x > x1 ? x : x1, y0 = y < y0 ? y : y0, y1 = y > y1 ? y : y1;
      inside = inside && x >= 0 && y >= 0 && x + lv_obj_get_width(SV.box) <= 480 && y + lv_obj_get_height(SV.box) <= 320;
    }
    printf("      %s: x %d…%d, y %d…%d\n", busy ? "druckt" : "bereit", x0, x1, y0, y1);
    CHECK(!same && inside && x1 - x0 > 50 && y1 - y0 > 50, "Block wandert jede Minute und bleibt im Bild");
  }
  ui_wake();
  CHECK(!SV.root, "Berühren weckt");
  return !bad;
#undef CHECK
}

// Zustand als Zahl wie beim echten U1 (tests/fake_busy.py): erkannt und angezeigt?
int ui_busy_test(void) {
  int bad = 0;
  state_t st;
  state_lock();
  memcpy(&st, &g_state, sizeof st);
  state_unlock();
  bool ok = !strcmp(st.main_state, "BED_LEVELING") && !strcmp(st.action_code, "BED_PRESCANNING");
  printf("%s  Zustand 3/258 erkannt: %s %s\n", ok ? "ok  " : "FEHLT", st.main_state, st.action_code), bad += !ok;
  ui_update(true);
  ok = AC.root && !strcmp(lv_label_get_text(AC.step), "Bett heizt auf") && !strcmp(lv_label_get_text(AC.gross), "54°") && !strcmp(lv_label_get_text(AC.klein), "von 56°");
  printf("%s  Anzeige: %s | %s %s\n", ok ? "ok  " : "FEHLT", AC.root ? lv_label_get_text(AC.step) : "-", AC.root ? lv_label_get_text(AC.gross) : "-", AC.root ? lv_label_get_text(AC.klein) : "-"), bad += !ok;
  return !bad;
}

int ui_flow_step(bool abort_second) {
  static char last[300];
  char t[300] = "";
  bool ov = OV.root && OV.kind == 10;
  if (dlg) snprintf(t, sizeof t, "DIALOG %s", lv_label_get_text(lv_obj_get_child(lv_obj_get_child(dlg, 0), 0)));
  else if (ov) snprintf(t, sizeof t, "ANZEIGE %s | %s", lv_label_get_text(SC.head), lv_label_get_text(SC.dir));
  if (strcmp(t, last)) printf("%s\n", t);
  snprintf(last, sizeof last, "%s", t);
  if (dlg) {
    bool end = !sc_running();
    if (!end) dlg_ok(NULL);
    return end ? 4 : 1;
  }
  if (!sc_running()) return 4;
  if (ov && !lv_obj_has_state(SC.next, LV_STATE_DISABLED) && !strcmp(lv_label_get_text(SC.big), "passt")) sc_next_cb(NULL);
  if (abort_second && ov && strstr(lv_label_get_text(SC.head), "hinten rechts") && !SC.abort) sc_abort_do();
  return 2;
}

// „Alles einmessen“ gegen tests/fake_einmessen.py: tippt, was ein Mensch tippen würde; 4 = Übersicht erreicht
int ui_einmess_step(bool abbrechen) {
  static int last = -1, lastk = -1;
  static uint32_t t0;
  if (dlg) {
    printf("DIALOG %s\n", lv_label_get_text(lv_obj_get_child(lv_obj_get_child(dlg, 0), 0)));
    dlg_ok(NULL);
    return 1;
  }
  if (EM.phase == E_AUS && last < 0) {
    em_oeffnen(false);
    return 1;
  }
  if (EM.phase != last || EM.kopf != lastk) {
    printf("PHASE %d Kopf %d%s%s\n", EM.phase, EM.kopf + 1, EM.phase == E_FEHLER ? " " : "", EM.phase == E_FEHLER ? EM.f_titel : "");
    last = EM.phase, lastk = EM.kopf, t0 = lv_tick_get();
    return 1;
  }
  if (EM.phase == E_AUS) return 4;
  if (lv_tick_elaps(t0) < 600) return 1;
  if (EM.phase == E_START) em_los_cb(NULL);
  else if (EM.phase == E_AB && M.wait) em_ist_ab_cb(NULL);
  else if (EM.phase == E_AUF) em_liegt_cb(NULL);
  else if (EM.phase == E_FEHLER) em_nochmal_cb(NULL);
  else if (abbrechen && EM.phase == E_VERSATZ && EM.kopf == 1 && !EM.abbruch) em_abbrechen_do();
  else if (EM.phase == E_FERTIG) {
    for (int i = 0; i < 4; i++) printf("ERGEBNIS %d %d %s\n", i, EM.stand[i], EM.wahl[i] ? EM.erg[i] : "übersprungen");
    return 4;
  }
  return 1;
}

// Assistent „Spule wechseln“ gegen den Schein-U1 durchspielen; how: 0 normal, 1 TPU, 2 im Druck. Rückgabe 4 = fertig
int ui_spool_step(int how) {
  static int last = -1;
  static uint32_t t0;
  if (!FW.on) {
    if (last >= 0) return 4;
    if (how == 2) {
      if (!dlg) return 1;
      printf("DIALOG %s\n", lv_label_get_text(lv_obj_get_child(lv_obj_get_child(dlg, 0), 0)));
      alarm_close();
      dlg_ok(NULL);
    } else fw_start(0, false);
    return 1;
  }
  if (!OV.root) return 1; // Fenster ist zu, der Zeitgeber räumt gleich auf
  if (FW.step != last) {
    lv_obj_t *r = lv_obj_get_child(OV.body, 0);
    printf("SCHRITT %2d %s | %s\n", FW.step, lv_label_get_text(OV.title),
           lv_obj_check_type(r, &lv_label_class) ? lv_label_get_text(r) : lv_label_get_text(lv_obj_get_child(lv_obj_get_child(r, 1), 0)));
    last = FW.step;
    t0 = lv_tick_get();
    return 1;
  }
  if (lv_tick_elaps(t0) < 500) return 1; // dem Menschen etwas Zeit lassen
  switch (FW.step) {
    case FS_WHAT: how == 3 ? fw_tag_cb(NULL) : fw_other_cb(NULL); break;
    case FS_MAT: snprintf(FW.neu.vendor, 32, "Generic"), snprintf(FW.neu.type, 16, "%s", how == 1 ? "TPU" : "PETG"), snprintf(FW.neu.name, 64, "%s", FW.neu.type), fw_go(FS_COLOR); break;
    case FS_COLOR: FW.neu.color = 0x1E88E5; FW.neu.set = true; fw_insert(); break;
    case FS_OUT: case FS_SOFTPULL: case FS_SOFTIN: case FS_FLUSH: case FS_FAIL: case FS_RESUME: {
      lv_obj_t *b = lv_obj_get_child(OV.foot, -1);
      printf("  Knopf: %s\n", lv_label_get_text(lv_obj_get_child(b, 0)));
      lv_obj_send_event(b, LV_EVENT_CLICKED, NULL);
      break;
    }
    case FS_PULL: if (FW.soft) fw_isout_cb(NULL); break;
    case FS_DONE: return 4;
  }
  return 1;
}
