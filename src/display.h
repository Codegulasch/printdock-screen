// Anzeige: DRM (Dumb Buffer, ohne libdrm), Framebuffer oder Simulator; dazu Hintergrundbeleuchtung
#pragma once
#include <stdbool.h>
#include "lvgl.h"

lv_display_t *display_drm_create(const char *dev, int rotation, bool verbose);
lv_display_t *display_fb_create(const char *dev, int rotation);
lv_display_t *display_sim_create(int w, int h);
// Simulator: aktuelles Bild als PPM speichern
bool display_sim_save(lv_display_t *d, const char *path);

void backlight_set(const char *sysfs, int value); // 0..255
