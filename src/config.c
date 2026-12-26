#include "config.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "cJSON.h"
#include "farben.h"

config_t g_cfg;

static void scpy(char *dst, size_t n, const char *src) {
  if (!src) return;
  snprintf(dst, n, "%s", src);
}

void config_defaults(void) {
  memset(&g_cfg, 0, sizeof g_cfg);
  scpy(g_cfg.moonraker, sizeof g_cfg.moonraker, "http://127.0.0.1:7125");
  scpy(g_cfg.display, sizeof g_cfg.display, "auto");
  scpy(g_cfg.drm_device, sizeof g_cfg.drm_device, "/dev/dri/card0");
  scpy(g_cfg.fb_device, sizeof g_cfg.fb_device, "/dev/fb0");
  scpy(g_cfg.touch_device, sizeof g_cfg.touch_device, "/dev/input/event0");
  scpy(g_cfg.backlight, sizeof g_cfg.backlight, "/sys/class/backlight/backlight");
  g_cfg.rotation = 0;
  g_cfg.brightness = 200;
  g_cfg.sleep_min = 10;
  g_cfg.sleep_mode = 1;
  g_cfg.alarm = 1;
  g_cfg.endless_temp = 30;
  g_cfg.first_layer = 1;
  g_cfg.quiet_from = g_cfg.quiet_to = -1;
  g_cfg.accent = F_AKZENT_STANDARD;
  g_cfg.night_from = -1;
  g_cfg.night_to = -1;
  scpy(g_cfg.light_on, sizeof g_cfg.light_on, "SET_LED LED=cavity_led WHITE=1");
  scpy(g_cfg.light_off, sizeof g_cfg.light_off, "SET_LED LED=cavity_led WHITE=0");
  g_cfg.preheat_pla[0] = 210; g_cfg.preheat_pla[1] = 60;
  g_cfg.preheat_petg[0] = 240; g_cfg.preheat_petg[1] = 70;
}

static void jstr(cJSON *o, const char *k, char *dst, size_t n) {
  cJSON *v = cJSON_GetObjectItemCaseSensitive(o, k);
  if (cJSON_IsString(v)) scpy(dst, n, v->valuestring);
}
// wie jstr, aber ein leerer Wert behält den Standard (ältere Einstellungsdateien)
static void jstr_ne(cJSON *o, const char *k, char *dst, size_t n) {
  cJSON *v = cJSON_GetObjectItemCaseSensitive(o, k);
  if (cJSON_IsString(v) && v->valuestring[0]) scpy(dst, n, v->valuestring);
}
static void jint(cJSON *o, const char *k, int *dst) {
  cJSON *v = cJSON_GetObjectItemCaseSensitive(o, k);
  if (cJSON_IsNumber(v)) *dst = v->valueint;
}
static void jpair(cJSON *o, const char *k, int *dst) {
  cJSON *v = cJSON_GetObjectItemCaseSensitive(o, k);
  if (cJSON_IsArray(v) && cJSON_GetArraySize(v) == 2) {
    dst[0] = cJSON_GetArrayItem(v, 0)->valueint;
    dst[1] = cJSON_GetArrayItem(v, 1)->valueint;
  }
}

bool config_load(const char *path) {
  config_defaults();
  scpy(g_cfg.path, sizeof g_cfg.path, path);
  FILE *f = fopen(path, "rb");
  if (!f) return false;
  fseek(f, 0, SEEK_END);
  long n = ftell(f);
  fseek(f, 0, SEEK_SET);
  if (n <= 0 || n > 65536) { fclose(f); return false; }
  char *buf = calloc(1, n + 1);
  fread(buf, 1, n, f);
  fclose(f);
  cJSON *o = cJSON_Parse(buf);
  free(buf);
  if (!o) return false;
  jstr(o, "moonraker", g_cfg.moonraker, sizeof g_cfg.moonraker);
  jstr(o, "display", g_cfg.display, sizeof g_cfg.display);
  jstr(o, "drm_device", g_cfg.drm_device, sizeof g_cfg.drm_device);
  jstr(o, "fb_device", g_cfg.fb_device, sizeof g_cfg.fb_device);
  jstr(o, "touch_device", g_cfg.touch_device, sizeof g_cfg.touch_device);
  jstr(o, "backlight", g_cfg.backlight, sizeof g_cfg.backlight);
  jint(o, "rotation", &g_cfg.rotation);
  jint(o, "brightness", &g_cfg.brightness);
  jint(o, "sleep_min", &g_cfg.sleep_min);
  jint(o, "sleep_mode", &g_cfg.sleep_mode);
  jint(o, "alarm", &g_cfg.alarm);
  jint(o, "endless_temp", &g_cfg.endless_temp);
  jint(o, "endless_geprueft", &g_cfg.endless_geprueft);
  if (g_cfg.endless_temp < 25 || g_cfg.endless_temp > 45) g_cfg.endless_temp = 30;
  jint(o, "nozzle_change", &g_cfg.nozzle_change);
  jint(o, "quiet_from", &g_cfg.quiet_from);
  jint(o, "quiet_to", &g_cfg.quiet_to);
  jint(o, "power_resume", &g_cfg.power_resume);
  jint(o, "first_layer", &g_cfg.first_layer);
  char farbe[16] = "";
  jstr(o, "accent", farbe, sizeof farbe);
  if (farbe[0] == '#' && strlen(farbe) == 7 && strspn(farbe + 1, "0123456789abcdefABCDEF") == 6) g_cfg.accent = (int)strtol(farbe + 1, NULL, 16);
  jint(o, "night_from", &g_cfg.night_from);
  jint(o, "night_to", &g_cfg.night_to);
  if (g_cfg.sleep_mode < 0 || g_cfg.sleep_mode > 2) g_cfg.sleep_mode = 1;
  jstr_ne(o, "light_on", g_cfg.light_on, sizeof g_cfg.light_on);
  jstr_ne(o, "light_off", g_cfg.light_off, sizeof g_cfg.light_off);
  jpair(o, "preheat_pla", g_cfg.preheat_pla);
  jpair(o, "preheat_petg", g_cfg.preheat_petg);
  jstr(o, "printdock_url", g_cfg.pd_url, sizeof g_cfg.pd_url);
  jstr(o, "printdock_key", g_cfg.pd_key, sizeof g_cfg.pd_key);
  jstr(o, "printdock_printer", g_cfg.pd_printer, sizeof g_cfg.pd_printer);
  cJSON_Delete(o);
  if (g_cfg.brightness < 10) g_cfg.brightness = 10;
  if (g_cfg.brightness > 255) g_cfg.brightness = 255;
  return true;
}

bool config_save(void) {
  if (!g_cfg.path[0]) return false;
  cJSON *o = cJSON_CreateObject();
  cJSON_AddStringToObject(o, "moonraker", g_cfg.moonraker);
  cJSON_AddStringToObject(o, "display", g_cfg.display);
  cJSON_AddStringToObject(o, "drm_device", g_cfg.drm_device);
  cJSON_AddStringToObject(o, "fb_device", g_cfg.fb_device);
  cJSON_AddStringToObject(o, "touch_device", g_cfg.touch_device);
  cJSON_AddStringToObject(o, "backlight", g_cfg.backlight);
  cJSON_AddNumberToObject(o, "rotation", g_cfg.rotation);
  cJSON_AddNumberToObject(o, "brightness", g_cfg.brightness);
  cJSON_AddNumberToObject(o, "sleep_min", g_cfg.sleep_min);
  cJSON_AddNumberToObject(o, "sleep_mode", g_cfg.sleep_mode);
  cJSON_AddNumberToObject(o, "alarm", g_cfg.alarm);
  cJSON_AddNumberToObject(o, "endless_temp", g_cfg.endless_temp);
  cJSON_AddNumberToObject(o, "endless_geprueft", g_cfg.endless_geprueft);
  cJSON_AddNumberToObject(o, "nozzle_change", g_cfg.nozzle_change);
  cJSON_AddNumberToObject(o, "quiet_from", g_cfg.quiet_from);
  cJSON_AddNumberToObject(o, "quiet_to", g_cfg.quiet_to);
  cJSON_AddNumberToObject(o, "power_resume", g_cfg.power_resume);
  cJSON_AddNumberToObject(o, "first_layer", g_cfg.first_layer);
  char farbe[16];
  snprintf(farbe, sizeof farbe, "#%06X", (unsigned)g_cfg.accent & 0xFFFFFF);
  cJSON_AddStringToObject(o, "accent", farbe);
  cJSON_AddNumberToObject(o, "night_from", g_cfg.night_from);
  cJSON_AddNumberToObject(o, "night_to", g_cfg.night_to);
  cJSON_AddStringToObject(o, "light_on", g_cfg.light_on);
  cJSON_AddStringToObject(o, "light_off", g_cfg.light_off);
  int pla[2] = { g_cfg.preheat_pla[0], g_cfg.preheat_pla[1] }, petg[2] = { g_cfg.preheat_petg[0], g_cfg.preheat_petg[1] };
  cJSON_AddItemToObject(o, "preheat_pla", cJSON_CreateIntArray(pla, 2));
  cJSON_AddItemToObject(o, "preheat_petg", cJSON_CreateIntArray(petg, 2));
  cJSON_AddStringToObject(o, "printdock_url", g_cfg.pd_url);
  cJSON_AddStringToObject(o, "printdock_key", g_cfg.pd_key);
  cJSON_AddStringToObject(o, "printdock_printer", g_cfg.pd_printer);
  char *txt = cJSON_Print(o);
  cJSON_Delete(o);
  char tmp[300];
  snprintf(tmp, sizeof tmp, "%s.tmp", g_cfg.path);
  FILE *f = fopen(tmp, "wb");
  bool ok = false;
  if (f) {
    ok = fputs(txt, f) >= 0;
    fclose(f);
    if (ok) ok = rename(tmp, g_cfg.path) == 0;
  }
  free(txt);
  return ok;
}
