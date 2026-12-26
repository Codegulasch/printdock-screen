#include "moonraker.h"
#include <ctype.h>
#include <stdarg.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <strings.h>
#include <time.h>
#include <unistd.h>
#include "cJSON.h"
#include "http.h"
#include "net.h"
#include "state.h"

#define QUEUE_MAX 32

static char g_base[128];
static char g_dump[256];
static pthread_t g_thread, g_cmd_thread;
static volatile bool g_run;

static pthread_mutex_t q_lock = PTHREAD_MUTEX_INITIALIZER;
static char *q_items[QUEUE_MAX];
static int q_len;

static char meta_file[128];
static float meta_total;

// ---------------------------------------------------------------- Warteschlange

static void q_push(char *item) {
  pthread_mutex_lock(&q_lock);
  if (q_len < QUEUE_MAX) q_items[q_len++] = item;
  else free(item);
  pthread_mutex_unlock(&q_lock);
}
static char *q_pop(void) {
  char *it = NULL;
  pthread_mutex_lock(&q_lock);
  if (q_len) {
    it = q_items[0];
    memmove(q_items, q_items + 1, sizeof(char *) * (--q_len));
  }
  pthread_mutex_unlock(&q_lock);
  return it;
}

void mr_gcode(const char *fmt, ...) {
  char g[1024];
  va_list ap;
  va_start(ap, fmt);
  vsnprintf(g, sizeof g, fmt, ap);
  va_end(ap);
  char *it = malloc(strlen(g) + 3);
  sprintf(it, "G:%s", g);
  q_push(it);
}

void mr_gcode_tag(int tag, const char *fmt, ...) {
  char g[3000];
  va_list ap;
  va_start(ap, fmt);
  vsnprintf(g, sizeof g, fmt, ap);
  va_end(ap);
  char *it = malloc(strlen(g) + 24);
  sprintf(it, "#%d#G:%s", tag, g);
  q_push(it);
}

void mr_post(const char *path) {
  char *it = malloc(strlen(path) + 3);
  sprintf(it, "P:%s", path);
  q_push(it);
}

static void *post_now_main(void *arg) {
  char url[512], *path = arg;
  snprintf(url, sizeof url, "%s%s", g_base, path);
  http_res_t r = http_request("POST", url, NULL, NULL, 8000);
  // Klipper antwortet hier auch bei Fehlern mit 200 und {"state": "error"}
  if (r.status != 200 || (r.body && strstr(r.body, "\"error\""))) {
    pds_log("moonraker: %s -> %d %.200s", path, r.status, r.body ? r.body : "");
    state_lock();
    g_state.now_fail++;
    g_state.revision++;
    state_unlock();
  }
  http_free(&r);
  free(path);
  return NULL;
}
void mr_post_now(const char *path) {
  char *p = strdup(path);
  pthread_t t;
  if (pthread_create(&t, NULL, post_now_main, p)) free(p);
  else pthread_detach(t);
}

void mr_delete(const char *path) {
  char *it = malloc(strlen(path) + 3);
  sprintf(it, "D:%s", path);
  q_push(it);
}

const char *mr_base(void) { return g_base; }

static char g_cam_url[512];
void mr_cam_url(char *out, int n) {
  state_lock();
  snprintf(out, n, "%s", g_cam_url);
  state_unlock();
}

static void run_item(char *it) {
  char url[4096];
  int tag = 0;
  if (it[0] == '#') {
    tag = atoi(it + 1);
    char *e = strchr(it + 1, '#');
    it = e ? e + 1 : it;
  }
  if (it[0] == 'G') {
    char enc[3600];
    url_encode(it + 2, enc, sizeof enc);
    snprintf(url, sizeof url, "%s/printer/gcode/script?script=%s", g_base, enc);
  } else snprintf(url, sizeof url, "%s%s", g_base, it + 2);
  // Lange Abläufe (Kalibrieren, Laden) laufen in Klipper weiter, auch wenn die Antwort ausbleibt
  http_res_t r = http_request(it[0] == 'D' ? "DELETE" : "POST", url, NULL, NULL, it[0] == 'G' ? 30 * 60000 : 15000);
  if (r.status != 200) pds_log("moonraker: %.200s -> %d %.300s", it + 2, r.status, r.body ? r.body : "");
  if (tag) {
    char msg[160] = "";
    cJSON *o = r.body ? cJSON_Parse(r.body) : NULL;
    cJSON *e = o ? cJSON_GetObjectItemCaseSensitive(o, "error") : NULL;
    cJSON *m = e ? cJSON_GetObjectItemCaseSensitive(e, "message") : NULL;
    if (cJSON_IsString(m)) {
      // U1-Fehler kommen oft als JSON im Text: {"coded": …, "msg":"…"}
      const char *x = strstr(m->valuestring, "\"msg\"");
      if (x && (x = strchr(x + 5, '"'))) {
        snprintf(msg, sizeof msg, "%s", x + 1);
        char *q = strchr(msg, '"');
        if (q) *q = 0;
      } else snprintf(msg, sizeof msg, "%s", m->valuestring);
    } else if (!r.status) snprintf(msg, sizeof msg, "keine Antwort von Moonraker");
    cJSON_Delete(o);
    state_lock();
    g_state.done_tag = tag;
    g_state.done_ok = r.status == 200;
    snprintf(g_state.done_msg, sizeof g_state.done_msg, "%s", msg);
    g_state.done_seq++;
    g_state.revision++;
    state_unlock();
  }
  http_free(&r);
}

// ---------------------------------------------------------------- Werte lesen

static cJSON *obj(cJSON *o, const char *k) { return o ? cJSON_GetObjectItemCaseSensitive(o, k) : NULL; }
static double num(cJSON *o, const char *k, double def) {
  cJSON *v = obj(o, k);
  return cJSON_IsNumber(v) ? v->valuedouble : def;
}
static const char *str(cJSON *o, const char *k) {
  cJSON *v = obj(o, k);
  return cJSON_IsString(v) ? v->valuestring : NULL;
}
// Der U1 meldet Zustand und Tätigkeit als Zahl (machine_state_manager.py), nicht als Wort
static const char *state_name(cJSON *o, const char *k, bool action) {
  cJSON *v = obj(o, k);
  if (cJSON_IsString(v)) return v->valuestring;
  if (!cJSON_IsNumber(v)) return NULL;
  static const char *const main_names[] = { "IDLE", "PRINTING", "XYZ_OFFSET_CALIBRATE", "BED_LEVELING", "FLOW_CALIBRATION", "SHAPER_CALIBRATE",
    "UPGRADING", "", "SCREWS_TILT_ADJUST", "AUTO_LOAD", "AUTO_UNLOAD", "MANUAL_LOAD", "PARK_POINT_MANUAL_CALIBRATION", "HOMING_ORIGIN_CALIBRATION", "STEPPER_RESONANCE_CALIBRATE" };
  static const struct { int code; const char *name; } act[] = { {1, "HOMING"}, {2, "DETECT_PLATE"}, {3, "PREHEAT_CHAMBER"}, {128, "PRINT_PL_RESTORE"},
    {130, "PRINT_RESUMING"}, {131, "PRINT_REPLENISHING"}, {132, "PRINT_SWITCH_CHECKING"}, {133, "PRINT_AUTO_FEEDING"}, {134, "PRINT_PREEXTRUDING"},
    {135, "PRINT_AUTO_UNLOADING"}, {136, "PRINT_BED_DETECTING"}, {192, "CLEAN_NOZZLE"}, {193, "CLEAN_NOZZLE"}, {194, "CLEAN_NOZZLE"}, {195, "CLEAN_NOZZLE"},
    {196, "OFFSET_PROBE"}, {197, "OFFSET_PROBE"}, {198, "OFFSET_PROBE"}, {199, "OFFSET_PROBE"}, {200, "CLEAN_NOZZLE"}, {201, "COOL_NOZZLE"},
    {256, "BED_LEVELING"}, {257, "BED_PREHEATING"}, {258, "BED_PRESCANNING"}, {320, "FLOW_CALIBRATING"}, {321, "FLOW_CALIBRATING"},
    {322, "FLOW_CALIBRATING"}, {323, "FLOW_CALIBRATING"}, {384, "SHAPER_CALIBRATING"}, {512, "RESET_TO_INITIAL"}, {513, "PROBE_REFERENCE_POINTS"},
    {514, "MANUAL_TUNING"}, {515, "PROBING_VERIFY"}, {576, "AUTO_LOADING"}, {640, "AUTO_UNLOADING"}, {704, "MANUAL_LOADING"},
    {768, "PARK_POINT_CALIBRATING"}, {769, "PICK_VERIFY"}, {770, "PARK_VERIFY"}, {832, "HOMING_ORIGIN_CALIBRATING"}, {896, "STEPPER_CALIBRATING"} };
  int n = v->valueint;
  if (!action) return n >= 0 && n < (int)(sizeof main_names / sizeof *main_names) ? main_names[n] : "";
  for (size_t i = 0; i < sizeof act / sizeof *act; i++)
    if (act[i].code == n) return act[i].name;
  return "";
}

static cJSON *obj_ci(cJSON *o, const char *const *keys) {
  if (!o) return NULL;
  for (int i = 0; keys[i]; i++) {
    cJSON *c;
    cJSON_ArrayForEach(c, o) if (c->string && !strcasecmp(c->string, keys[i])) return c;
  }
  return NULL;
}
static bool meaningful(const char *s) {
  return s && *s && strcasecmp(s, "NONE") && strcasecmp(s, "UNKNOWN") && strcasecmp(s, "null") && strcmp(s, "-");
}

// Farbe aus Zahl, "#RRGGBB", "RRGGBB", "RRGGBBAA" oder "0xRRGGBB"
static bool parse_color(cJSON *v, uint32_t *out) {
  if (cJSON_IsNumber(v)) {
    double d = v->valuedouble;
    if (d < 0) return false;
    uint64_t x = (uint64_t)d;
    *out = x > 0xFFFFFF ? (uint32_t)((x >> 8) & 0xFFFFFF) : (uint32_t)x; // RGBA → RGB
    return true;
  }
  if (!cJSON_IsString(v) || !meaningful(v->valuestring)) return false;
  const char *s = v->valuestring;
  if (*s == '#') s++;
  else if (!strncasecmp(s, "0x", 2)) s += 2;
  size_t n = strlen(s);
  if (n != 6 && n != 8) return false;
  for (size_t i = 0; i < n; i++) if (!isxdigit((unsigned char)s[i])) return false;
  char hex[7];
  memcpy(hex, s, 6);
  hex[6] = 0;
  *out = (uint32_t)strtoul(hex, NULL, 16);
  return true;
}

static const char *arr_str(cJSON *a, int i) {
  cJSON *v = cJSON_IsArray(a) ? cJSON_GetArrayItem(a, i) : NULL;
  return cJSON_IsString(v) ? v->valuestring : NULL;
}

// print_task_config: Materialien je Werkzeug, so wie der U1 sie eingestellt hat
static void read_task_config(cJSON *ptc, slot_t *slots) {
  if (!ptc) return;
  static const char *k_type[] = { "filament_type", NULL };
  static const char *k_sub[] = { "filament_sub_type", "filament_subtype", NULL };
  static const char *k_vendor[] = { "filament_vendor", "filament_brand", "filament_manufacturer", NULL };
  static const char *k_color[] = { "filament_color_rgba", "filament_color", "filament_colour", "filament_rgba", NULL };
  cJSON *t = obj_ci(ptc, k_type), *sub = obj_ci(ptc, k_sub), *ven = obj_ci(ptc, k_vendor), *col = obj_ci(ptc, k_color);
  cJSON *off = obj(ptc, "filament_official");
  for (int i = 0; i < PDS_TOOLS; i++) {
    slot_t *s = &slots[i];
    const char *ty = arr_str(t, i);
    cJSON *o = cJSON_IsArray(off) ? cJSON_GetArrayItem(off, i) : NULL;
    s->official = cJSON_IsTrue(o);
    s->soft = cJSON_IsTrue(cJSON_GetArrayItem(obj(ptc, "filament_soft"), i));
    s->exist = !cJSON_IsFalse(cJSON_GetArrayItem(obj(ptc, "filament_exist"), i));
    const char *r1 = arr_str(t, i), *r2 = arr_str(sub, i), *r3 = arr_str(ven, i);
    snprintf(s->type_raw, sizeof s->type_raw, "%s", meaningful(r1) ? r1 : "");
    snprintf(s->sub_raw, sizeof s->sub_raw, "%s", meaningful(r2) ? r2 : "");
    snprintf(s->vendor_raw, sizeof s->vendor_raw, "%s", meaningful(r3) ? r3 : "");
    if (meaningful(ty)) {
      s->loaded = true;
      const char *st = arr_str(sub, i);
      if (meaningful(st) && strcasecmp(st, "Basic")) snprintf(s->material, sizeof s->material, "%s %s", ty, st);
      else snprintf(s->material, sizeof s->material, "%s", ty);
    }
    const char *vn = arr_str(ven, i);
    if (meaningful(vn)) snprintf(s->vendor, sizeof s->vendor, "%s", vn);
    if (cJSON_IsArray(col)) s->has_color = parse_color(cJSON_GetArrayItem(col, i), &s->color);
  }
}

// filament_detect: was der RFID-Leser auf den Spulen gefunden hat (Format je Firmware leicht verschieden)
static void read_tag_entry(cJSON *e, slot_t *s) {
  static const char *k_type[] = { "MAIN_TYPE", "TYPE", "MATERIAL", "filament_type", NULL };
  static const char *k_sub[] = { "SUB_TYPE", "SUBTYPE", NULL };
  static const char *k_vendor[] = { "VENDOR", "MANUFACTURER", "BRAND", NULL };
  static const char *k_color[] = { "RGB_1", "COLOR", "COLOR_HEX", "RGB", "RGBA", NULL };
  static const char *k_weight[] = { "WEIGHT", "REMAIN_WEIGHT", "REMAINING_WEIGHT", NULL };
  cJSON *ty = obj_ci(e, k_type);
  if (!cJSON_IsString(ty) || !meaningful(ty->valuestring)) return;
  s->loaded = true;
  s->from_tag = true;
  cJSON *sub = obj_ci(e, k_sub);
  if (cJSON_IsString(sub) && meaningful(sub->valuestring) && strcasecmp(sub->valuestring, "Basic"))
    snprintf(s->material, sizeof s->material, "%s %s", ty->valuestring, sub->valuestring);
  else snprintf(s->material, sizeof s->material, "%s", ty->valuestring);
  cJSON *vn = obj_ci(e, k_vendor);
  if (cJSON_IsString(vn) && meaningful(vn->valuestring)) snprintf(s->vendor, sizeof s->vendor, "%s", vn->valuestring);
  uint32_t c;
  if (parse_color(obj_ci(e, k_color), &c)) s->color = c, s->has_color = true;
  cJSON *w = obj_ci(e, k_weight);
  if (cJSON_IsNumber(w) && w->valuedouble > 0) s->weight_g = (int)w->valuedouble;
}
static void read_filament_detect(cJSON *fd, slot_t *slots) {
  if (!fd) return;
  cJSON *arr = NULL, *c;
  cJSON_ArrayForEach(c, fd) if (cJSON_IsArray(c) && cJSON_GetArraySize(c) >= 1 && cJSON_IsObject(cJSON_GetArrayItem(c, 0))) {
    arr = c;
    break;
  }
  if (!arr) return;
  for (int i = 0; i < PDS_TOOLS && i < cJSON_GetArraySize(arr); i++) read_tag_entry(cJSON_GetArrayItem(arr, i), &slots[i]);
}

static job_t job_of(const char *s) {
  if (!s) return JOB_IDLE;
  if (!strcmp(s, "printing")) return JOB_PRINTING;
  if (!strcmp(s, "paused")) return JOB_PAUSED;
  if (!strcmp(s, "complete")) return JOB_COMPLETE;
  if (!strcmp(s, "cancelled")) return JOB_CANCELLED;
  if (!strcmp(s, "error")) return JOB_ERROR;
  return JOB_IDLE;
}

// Geschätzte Gesamtdauer aus den Dateidaten (einmal je Datei)
static void fetch_meta(const char *file) {
  if (!file || !*file || !strcmp(file, meta_file)) return;
  snprintf(meta_file, sizeof meta_file, "%s", file);
  meta_total = 0;
  char enc[300], url[512];
  url_encode(file, enc, sizeof enc);
  snprintf(url, sizeof url, "%s/server/files/metadata?filename=%s", g_base, enc);
  http_res_t r = http_request("GET", url, NULL, NULL, 4000);
  if (r.status == 200) {
    cJSON *o = cJSON_Parse(r.body);
    meta_total = (float)num(obj(o, "result"), "estimated_time", 0);
    cJSON_Delete(o);
  }
  http_free(&r);
}

// Rohdaten für die Fehlersuche ablegen (nur wenn sich etwas geändert hat)
static void dump_objects(cJSON *status) {
  if (!g_dump[0]) return;
  static char *last;
  static time_t last_t;
  cJSON *d = cJSON_CreateObject();
  const char *keys[] = { "print_task_config", "filament_detect", "toolhead", "print_stats", NULL };
  for (int i = 0; keys[i]; i++) {
    cJSON *v = obj(status, keys[i]);
    if (v) cJSON_AddItemToObject(d, keys[i], cJSON_Duplicate(v, 1));
  }
  cJSON_DeleteItemFromObject(obj(d, "print_stats"), "print_duration");
  cJSON_DeleteItemFromObject(obj(d, "print_stats"), "total_duration");
  cJSON_DeleteItemFromObject(obj(d, "print_stats"), "filament_used");
  char *txt = cJSON_Print(d);
  cJSON_Delete(d);
  if (last && !strcmp(last, txt) && time(NULL) - last_t < 600) {
    free(txt);
    return;
  }
  FILE *f = fopen(g_dump, "wb");
  if (f) {
    fputs(txt, f);
    fclose(f);
  }
  free(last);
  last = txt;
  last_t = time(NULL);
}

static const char *QUERY =
  "/printer/objects/query?webhooks&exclude_object&print_stats&virtual_sdcard&display_status&toolhead&fan"
  "&extruder&extruder1&extruder2&extruder3&heater_bed&print_task_config&filament_detect&led%20cavity_led"
  "&extruder_offset_calibration&phase_stepping_calibrate&gcode_move&bed_mesh=progress&machine_state_manager&filament_feed%20left&filament_feed%20right&exception_manager"
  "&gcode_macro%20SET_PRINT_STATS_INFO&auto_screws_tilt_adjust&defect_detection&filament_motion_sensor%20e0_filament&filament_motion_sensor%20e1_filament&filament_motion_sensor%20e2_filament&filament_motion_sensor%20e3_filament";

static void poll_once(void) {
  char url[1400];
  snprintf(url, sizeof url, "%s%s", g_base, QUERY);
  http_res_t r = http_request("GET", url, NULL, NULL, 3000);
  cJSON *o = r.status == 200 ? cJSON_Parse(r.body) : NULL;
  cJSON *st = obj(obj(o, "result"), "status");

  if (!st) {
    // Moonraker erreichbar, Klipper aber nicht bereit? → Zustand aus /server/info
    klippy_t k = KLIPPY_OFFLINE;
    char msg[160] = "";
    if (r.status) {
      http_res_t ri;
      snprintf(url, sizeof url, "%s/server/info", g_base);
      ri = http_request("GET", url, NULL, NULL, 3000);
      cJSON *io = ri.status == 200 ? cJSON_Parse(ri.body) : NULL;
      const char *ks = str(obj(io, "result"), "klippy_state");
      k = !ks ? KLIPPY_UNKNOWN : !strcmp(ks, "ready") ? KLIPPY_READY : !strcmp(ks, "startup") ? KLIPPY_STARTUP : !strcmp(ks, "shutdown") ? KLIPPY_SHUTDOWN : KLIPPY_ERROR;
      cJSON_Delete(io);
      http_free(&ri);
      snprintf(url, sizeof url, "%s/printer/info", g_base);
      ri = http_request("GET", url, NULL, NULL, 3000);
      io = ri.status == 200 ? cJSON_Parse(ri.body) : NULL;
      const char *m = str(obj(io, "result"), "state_message");
      if (m) snprintf(msg, sizeof msg, "%s", m);
      cJSON_Delete(io);
      http_free(&ri);
    }
    state_lock();
    g_state.mr_online = r.status != 0;
    g_state.klippy = k == KLIPPY_READY ? KLIPPY_STARTUP : k;
    snprintf(g_state.klippy_msg, sizeof g_state.klippy_msg, "%s", msg);
    g_state.revision++;
    state_unlock();
    cJSON_Delete(o);
    http_free(&r);
    return;
  }

  cJSON *ps = obj(st, "print_stats"), *th = obj(st, "toolhead");
  const char *file = str(ps, "filename");
  job_t job = job_of(str(ps, "state"));
  if (job == JOB_PRINTING || job == JOB_PAUSED) fetch_meta(file);

  slot_t slots[PDS_TOOLS];
  memset(slots, 0, sizeof slots);
  for (int i = 0; i < PDS_TOOLS; i++) slots[i].weight_g = -1;
  read_task_config(obj(st, "print_task_config"), slots);
  read_filament_detect(obj(st, "filament_detect"), slots);
  dump_objects(st);

  state_lock();
  g_state.mr_online = true;
  const char *ws = str(obj(st, "webhooks"), "state");
  g_state.klippy = !ws || !strcmp(ws, "ready") ? KLIPPY_READY : !strcmp(ws, "shutdown") ? KLIPPY_SHUTDOWN : !strcmp(ws, "startup") ? KLIPPY_STARTUP : KLIPPY_ERROR;
  const char *wm = str(obj(st, "webhooks"), "state_message");
  snprintf(g_state.klippy_msg, sizeof g_state.klippy_msg, "%s", wm ? wm : "");
  g_state.job = job;
  snprintf(g_state.filename, sizeof g_state.filename, "%s", file ? file : "");
  const char *msg = str(ps, "message");
  snprintf(g_state.message, sizeof g_state.message, "%s", msg ? msg : "");
  const char *m117 = str(obj(st, "display_status"), "message");
  snprintf(g_state.hinweis, sizeof g_state.hinweis, "%s", m117 ? m117 : "");
  float prog = (float)num(obj(st, "virtual_sdcard"), "progress", 0);
  float dprog = (float)num(obj(st, "display_status"), "progress", 0);
  g_state.progress = dprog > 0 ? dprog : prog;
  g_state.print_duration = (float)num(ps, "print_duration", 0);
  g_state.total_duration = meta_total;
  cJSON *info = obj(ps, "info");
  g_state.layer = (int)num(info, "current_layer", 0);
  cJSON *pal = obj(obj(st, "gcode_macro SET_PRINT_STATS_INFO"), "pause_at_layer");
  g_state.pause_layer = cJSON_IsTrue(obj(pal, "enable")) ? (int)num(pal, "layer", 0) : 0;
  g_state.layer_total = (int)num(info, "total_layer", 0);
  static const char *ext_names[PDS_TOOLS] = { "extruder", "extruder1", "extruder2", "extruder3" };
  for (int i = 0; i < PDS_TOOLS; i++) {
    cJSON *e = obj(st, ext_names[i]);
    g_state.ext[i].present = e && cJSON_GetArraySize(e) > 0;
    g_state.ext[i].temp = (float)num(e, "temperature", 0);
    g_state.ext[i].target = (float)num(e, "target", 0);
    const char *ks = str(e, "state"); // Halter-Erkennung (park_detector)
    g_state.halter[i] = !ks ? 0 : !strcmp(ks, "PARKED") ? 1 : !strcmp(ks, "ACTIVATE") ? 2 : 3;
  }
  cJSON *b = obj(st, "heater_bed");
  g_state.bed.present = b && cJSON_GetArraySize(b) > 0;
  g_state.bed.temp = (float)num(b, "temperature", 0);
  g_state.bed.target = (float)num(b, "target", 0);
  {
    cJSON *eo = obj(st, "extruder_offset_calibration");
    static const char *const keys[PDS_TOOLS] = { "extruder_last_xyz_result", "extruder1_last_xyz_result", "extruder2_last_xyz_result", "extruder3_last_xyz_result" };
    for (int i = 0; i < PDS_TOOLS; i++) {
      cJSON *a = obj(eo, keys[i]);
      g_state.off_ok[i] = cJSON_IsArray(a) && cJSON_GetArraySize(a) >= 3;
      for (int k = 0; k < 3 && g_state.off_ok[i]; k++) g_state.off[i][k] = (float)cJSON_GetArrayItem(a, k)->valuedouble;
    }
  }
  const char *ae = str(th, "extruder");
  g_state.active_tool = !ae ? -1 : !strcmp(ae, "extruder") ? 0 : (ae[8] >= '1' && ae[8] <= '3' ? ae[8] - '0' : -1);
  const char *ha = str(th, "homed_axes");
  g_state.homed_xyz = ha && strchr(ha, 'x') && strchr(ha, 'y') && strchr(ha, 'z');
  g_state.fan = (float)num(obj(st, "fan"), "speed", 0);
  cJSON *led = obj(obj(st, "led cavity_led"), "color_data");
  g_state.light = -1;
  if (cJSON_IsArray(led) && cJSON_GetArraySize(led) > 0) {
    cJSON *px = cJSON_GetArrayItem(led, 0), *c;
    g_state.light = 0;
    cJSON_ArrayForEach(c, px) if (cJSON_IsNumber(c) && c->valuedouble > 0.01) g_state.light = 1;
  }
  memcpy(g_state.slot, slots, sizeof slots);
  cJSON *tc = obj(st, "print_task_config");
  g_state.pref_bed_level = cJSON_IsTrue(obj(tc, "auto_bed_leveling"));
  g_state.pref_flow_calib = cJSON_IsTrue(obj(tc, "flow_calibrate"));
  g_state.pref_timelapse = cJSON_IsTrue(obj(tc, "time_lapse_camera"));
  g_state.pref_replenish = cJSON_IsTrue(obj(tc, "auto_replenish_filament"));
  g_state.pref_replenish_any_color = cJSON_IsTrue(obj(tc, "replenish_ignore_color"));
  g_state.pref_entangle = cJSON_IsTrue(obj(tc, "filament_entangle_detect"));
  g_state.pref_end_led_off = cJSON_IsTrue(obj(tc, "end_led_turn_off"));
  const char *sen = str(tc, "filament_entangle_sen");
  snprintf(g_state.pref_entangle_sen, sizeof g_state.pref_entangle_sen, "%s", sen ? sen : "medium");
  cJSON *mt = obj(tc, "extruder_map_table");
  g_state.nmap = 0;
  for (int i = 0; i < 16 && i < cJSON_GetArraySize(mt); i++) {
    int t = cJSON_GetArrayItem(mt, i)->valueint;
    g_state.map[g_state.nmap++] = t >= 0 && t < PDS_TOOLS ? t : 0;
  }
  cJSON *ph = obj(st, "phase_stepping_calibrate");
  g_state.vib = !obj(ph, "calibration_valid") ? -1 : !cJSON_IsTrue(obj(ph, "calibration_valid")) ? 0 : cJSON_IsTrue(obj(ph, "auto_enable")) ? 2 : 1;
  cJSON *eu = obj(tc, "end_unload_filament");
  for (int i = 0; i < PDS_TOOLS; i++) g_state.pref_end_unload[i] = cJSON_IsTrue(cJSON_GetArrayItem(eu, i));
  for (int t = 0; t < PDS_TOOLS; t++) {
    char k[40];
    snprintf(k, sizeof k, t ? "extruder%d" : "extruder", t);
    g_state.nozzle[t] = (float)num(obj(st, k), "nozzle_diameter", 0);
    {
      cJSON *x = obj(st, k);
      const char *vt = str(x, "nozzle_volume_type");
      g_state.highflow[t] = vt && !strcmp(vt, "high_flow");
      g_state.kopf[t].ok = obj(x, "switch_count") != NULL;
      g_state.kopf[t].wechsel = (int)num(x, "switch_count", 0);
      g_state.kopf[t].seit = g_state.kopf[t].wechsel - (int)num(x, "last_maintenance_count", 0);
      g_state.kopf[t].wieder = (int)num(x, "retry_count", 0);
      g_state.kopf[t].fehler = (int)num(x, "error_count", 0);
    }
    snprintf(k, sizeof k, "filament_motion_sensor e%d_filament", t);
    cJSON *ms = obj(st, k);
    g_state.runout[t] = ms && cJSON_IsTrue(obj(ms, "enabled")) && cJSON_IsFalse(obj(ms, "filament_detected"));
  }
  {
    cJSON *eo = obj(st, "exclude_object"), *it, *pt;
    g_state.nobj = 0;
    snprintf(g_state.cur_obj, sizeof g_state.cur_obj, "%s", str(eo, "current_object") ? str(eo, "current_object") : "");
    cJSON_ArrayForEach(it, obj(eo, "objects")) {
      if (g_state.nobj >= (int)(sizeof g_state.obj / sizeof *g_state.obj)) break;
      const char *nm = str(it, "name");
      if (!nm) continue;
      int k = g_state.nobj++;
      memset(&g_state.obj[k], 0, sizeof g_state.obj[k]);
      snprintf(g_state.obj[k].name, sizeof g_state.obj[k].name, "%s", nm);
      cJSON *c = obj(it, "center");
      if (cJSON_GetArraySize(c) >= 2) {
        g_state.obj[k].cx = (float)cJSON_GetArrayItem(c, 0)->valuedouble;
        g_state.obj[k].cy = (float)cJSON_GetArrayItem(c, 1)->valuedouble;
      }
      bool first = true;
      cJSON_ArrayForEach(pt, obj(it, "polygon")) {
        if (cJSON_GetArraySize(pt) < 2) continue;
        float x = (float)cJSON_GetArrayItem(pt, 0)->valuedouble, y = (float)cJSON_GetArrayItem(pt, 1)->valuedouble;
        if (first || x < g_state.obj[k].x0) g_state.obj[k].x0 = x;
        if (first || x > g_state.obj[k].x1) g_state.obj[k].x1 = x;
        if (first || y < g_state.obj[k].y0) g_state.obj[k].y0 = y;
        if (first || y > g_state.obj[k].y1) g_state.obj[k].y1 = y;
        first = false;
      }
      g_state.obj[k].has_box = !first;
      cJSON *ex;
      cJSON_ArrayForEach(ex, obj(eo, "excluded_objects"))
        if (cJSON_IsString(ex) && !strcmp(ex->valuestring, nm)) g_state.obj[k].excluded = true;
    }
  }
  g_state.pl_valid = cJSON_IsTrue(obj(obj(st, "virtual_sdcard"), "pl_env_valid"));
  g_state.nexc = 0;
  cJSON *ex, *exl = obj(obj(st, "exception_manager"), "exceptions");
  cJSON_ArrayForEach(ex, exl) {
    if (g_state.nexc >= 4) break;
    exc_t *e = &g_state.exc[g_state.nexc++];
    e->id = (int)num(ex, "id", 0);
    e->index = (int)num(ex, "index", 0);
    e->code = (int)num(ex, "code", 0);
    e->level = (int)num(ex, "level", 0);
    const char *m = str(ex, "message");
    snprintf(e->msg, sizeof e->msg, "%s", m ? m : "");
  }
  cJSON *gm = obj(st, "gcode_move");
  g_state.speed_factor = (float)num(gm, "speed_factor", 1);
  cJSON *gp = obj(gm, "gcode_position");
  g_state.has_pos = cJSON_GetArraySize(gp) >= 3;
  for (int i = 0; i < 3 && g_state.has_pos; i++) g_state.pos[i] = (float)cJSON_GetArrayItem(gp, i)->valuedouble;
  g_state.extrude_factor = (float)num(gm, "extrude_factor", 1);
  cJSON *ho = obj(gm, "homing_origin");
  g_state.z_offset = cJSON_IsArray(ho) && cJSON_GetArraySize(ho) >= 3 ? (float)cJSON_GetArrayItem(ho, 2)->valuedouble : 0;
  {
    cJSON *a = obj(st, "auto_screws_tilt_adjust"), *v;
    const char *sp = str(a, "probe_step");
    snprintf(g_state.screws.step, sizeof g_state.screws.step, "%s", sp ? sp : "");
    g_state.screws.point = (int)num(a, "current_point", 0);
    for (int i = 0; i < 4; i++) {
      char k[16];
      snprintf(k, sizeof k, "base_point%d", i + 1);
      v = obj(a, k);
      g_state.screws.has_base[i] = cJSON_IsNumber(v);
      g_state.screws.base[i] = (float)num(a, k, 0);
    }
    g_state.screws.has_target = cJSON_IsNumber(obj(a, "target_z"));
    g_state.screws.target = (float)num(a, "target_z", 0);
    g_state.screws.has_need = cJSON_IsNumber(obj(a, "need_adjusted_z"));
    g_state.screws.need = (float)num(a, "need_adjusted_z", 0);
    g_state.screws.tol = (float)num(a, "adjust_tolerance", 0.025);
    g_state.screws.limit = (float)num(a, "screw_adjust_threshold", 0.05);
    cJSON *d = obj(st, "defect_detection");
    static const char *const ak[3] = { "noodle", "clean_bed", "wraphead" };
    g_state.ai.present = obj(d, "main_enable") != NULL;
    g_state.ai.main = cJSON_IsTrue(obj(d, "main_enable"));
    for (int i = 0; i < 3; i++) {
      const char *se = str(obj(d, ak[i]), "sensitivity");
      g_state.ai.on[i] = cJSON_IsTrue(obj(obj(d, ak[i]), "enable"));
      snprintf(g_state.ai.sen[i], sizeof g_state.ai.sen[i], "%s", se ? se : "low");
    }
    cJSON *pe = obj(ps, "exception");
    g_state.pexc_id = (int)num(pe, "id", 0);
    g_state.pexc_code = (int)num(pe, "code", 0);
  }
  cJSON *ms = obj(st, "machine_state_manager");
  const char *mst = state_name(ms, "main_state", false), *mac = state_name(ms, "action_code", true);
  cJSON *mp = obj(obj(st, "bed_mesh"), "progress");
  g_state.mesh_point = (int)num(mp, "current_point", 0);
  g_state.mesh_total = (int)num(mp, "total_points", 0);
  g_state.mesh_preheat_left = (float)num(mp, "preheat_remaining_time", 0);
  snprintf(g_state.main_state, sizeof g_state.main_state, "%s", mst ? mst : "");
  snprintf(g_state.action_code, sizeof g_state.action_code, "%s", mac ? mac : "");
  memset(g_state.feed, 0, sizeof g_state.feed);
  static const char *feeds[2] = { "filament_feed left", "filament_feed right" };
  for (int f = 0; f < 2; f++) {
    cJSON *fo = obj(st, feeds[f]), *ch;
    cJSON_ArrayForEach(ch, fo) {
      if (!ch->string || strncmp(ch->string, "extruder", 8)) continue;
      int t = atoi(ch->string + 8);
      if (t < 0 || t >= PDS_TOOLS) continue;
      g_state.feed[t].present = cJSON_IsTrue(obj(ch, "module_exist"));
      g_state.feed[t].detected = cJSON_IsTrue(obj(ch, "filament_detected"));
      g_state.feed[t].auto_off = cJSON_IsTrue(obj(ch, "disable_auto"));
      const char *ce = str(ch, "channel_error");
      snprintf(g_state.feed[t].err, sizeof g_state.feed[t].err, "%s", ce ? ce : "");
      const char *cs = str(ch, "channel_state");
      snprintf(g_state.feed[t].state, sizeof g_state.feed[t].state, "%s", cs ? cs : "");
    }
  }
  g_state.revision++;
  state_unlock();

  cJSON_Delete(o);
  http_free(&r);
}

// Konsole des Druckers: nur während der Resonanzmessung, sie meldet jede Frequenz dort
static volatile bool g_konsole;
static volatile bool g_konsole_neu;
void mr_konsole(bool an) {
  if (an) {
    state_lock();
    g_state.res_phase = 0;
    g_state.res_hz = g_state.res_x = g_state.res_y = 0;
    state_unlock();
    g_konsole_neu = true;
  }
  g_konsole = an;
}
static void konsole_tick(void) {
  static double bis; // Zeit der neuesten schon gesehenen Meldung
  char url[320];
  snprintf(url, sizeof url, "%s/server/gcode_store?count=80", g_base);
  http_res_t r = http_request("GET", url, NULL, NULL, 3000);
  cJSON *o = r.status == 200 ? cJSON_Parse(r.body) : NULL, *e;
  bool erst = g_konsole_neu;
  if (o) g_konsole_neu = false;
  if (erst) bis = 0;
  cJSON_ArrayForEach(e, obj(obj(o, "result"), "gcode_store")) {
    double t = num(e, "time", 0);
    const char *m = str(e, "message"), *p;
    if (!m || t <= bis) continue;
    bis = t;
    if (erst) continue; // alte Meldungen der letzten Messung
    float v;
    state_lock();
    if (strstr(m, "Testing axis x")) g_state.res_phase = 1, g_state.res_hz = 0;
    else if (strstr(m, "Testing axis y")) g_state.res_phase = 2, g_state.res_hz = 0;
    else if ((p = strstr(m, "Testing frequency ")) && sscanf(p + 18, "%f", &v) == 1) g_state.res_hz = v;
    else if (strstr(m, "Calculating the best")) g_state.res_phase = 3;
    if (strstr(m, "Selected") && (p = strstr(m, "shaper_freq_x = ")) && sscanf(p + 16, "%f", &v) == 1) g_state.res_x = v;
    if (strstr(m, "Selected") && (p = strstr(m, "shaper_freq_y = ")) && sscanf(p + 16, "%f", &v) == 1) g_state.res_y = v;
    g_state.revision++;
    state_unlock();
  }
  cJSON_Delete(o);
  http_free(&r);
}

// WLAN alle 5 s lesen und Änderungen ins Protokoll schreiben (Fehlersuche: WLAN-Abbrüche)
static void wifi_tick(void) {
  static wifi_t prev;
  static time_t last_log;
  wifi_t w;
  wifi_read(&w);
  time_t now = time(NULL);
  bool changed = w.up != prev.up || strcmp(w.ip, prev.ip) || strcmp(w.ssid, prev.ssid);
  if (changed || now - last_log >= 600) {
    if (!w.present) pds_log("wlan: keine WLAN-Schnittstelle");
    else if (w.up) pds_log("wlan: verbunden mit \"%s\", %s, Signal %d dBm (%d %%)", w.ssid, w.ip, w.dbm, w.quality);
    else pds_log("wlan: NICHT verbunden (%s)", w.ifname);
    last_log = now;
  }
  prev = w;
  state_lock();
  g_state.wifi = w;
  g_state.revision++;
  state_unlock();
}

// Kamera: läuft, wenn das Standbild der ersten in Moonraker eingerichteten Kamera antwortet
static void camera_tick(void) {
  char url[512];
  int cam = -1;
  snprintf(url, sizeof url, "%s/server/webcams/list", g_base);
  http_res_t r = http_request("GET", url, NULL, NULL, 3000);
  cJSON *o = r.status == 200 ? cJSON_Parse(r.body) : NULL;
  cJSON *list = obj(obj(o, "result"), "webcams");
  cJSON *first = cJSON_IsArray(list) ? cJSON_GetArrayItem(list, 0) : NULL;
  const char *snap = str(first, "snapshot_url");
  if (first) cam = 0;
  bool has_snap = snap && *snap;
  if (has_snap) {
    if (!strncmp(snap, "http://", 7)) snprintf(url, sizeof url, "%s", snap);
    else snprintf(url, sizeof url, "http://127.0.0.1%s%s", snap[0] == '/' ? "" : "/", snap);
    http_res_t s = http_request("GET", url, NULL, NULL, 3000);
    cam = s.status == 200 && s.len > 100 ? 1 : 0;
    http_free(&s);
  }
  cJSON_Delete(o);
  http_free(&r);
  state_lock();
  if (g_state.camera != cam) g_state.revision++;
  g_state.camera = cam;
  if (has_snap) snprintf(g_cam_url, sizeof g_cam_url, "%s", url);
  else g_cam_url[0] = 0;
  state_unlock();
}

// Befehle in eigenem Thread: ein langer Ablauf (z. B. Kalibrieren) hält die Anzeige nicht an
static void *cmd_main(void *arg) {
  (void)arg;
  while (g_run) {
    char *it;
    while ((it = q_pop())) {
      run_item(it);
      free(it);
    }
    usleep(30 * 1000);
  }
  return NULL;
}

static void *thread_main(void *arg) {
  (void)arg;
  struct timespec last = { 0 }, last_wifi = { 0 }, last_cam = { 0 };
  bool first = true;
  while (g_run) {
    struct timespec now;
    clock_gettime(CLOCK_MONOTONIC, &now);
    long ms = (now.tv_sec - last.tv_sec) * 1000 + (now.tv_nsec - last.tv_nsec) / 1000000;
    if (ms >= 1000) {
      last = now;
      poll_once();
      if (g_konsole) konsole_tick();
    }
    if (first || now.tv_sec - last_wifi.tv_sec >= 5) {
      last_wifi = now;
      wifi_tick();
    }
    if (first || now.tv_sec - last_cam.tv_sec >= 30) {
      last_cam = now;
      camera_tick();
    }
    first = false;
    usleep(50 * 1000);
  }
  return NULL;
}

void mr_start(const char *base_url, const char *dump_path) {
  snprintf(g_base, sizeof g_base, "%s", base_url);
  size_t n = strlen(g_base);
  while (n && g_base[n - 1] == '/') g_base[--n] = 0;
  snprintf(g_dump, sizeof g_dump, "%s", dump_path ? dump_path : "");
  g_run = true;
  pthread_create(&g_thread, NULL, thread_main, NULL);
  pthread_create(&g_cmd_thread, NULL, cmd_main, NULL);
}

void mr_stop(void) {
  g_run = false;
  pthread_join(g_thread, NULL);
  pthread_detach(g_cmd_thread); // kann in einem langen Befehl stecken
}
