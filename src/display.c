#include "display.h"
#include "state.h"
#include <errno.h>
#include <fcntl.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/ioctl.h>
#include <sys/mman.h>
#include <unistd.h>

#ifdef __linux__
#include <drm/drm.h>
#include <drm/drm_mode.h>
#endif

// ---------------------------------------------------------------- DRM

typedef struct {
  int fd;
  uint32_t fb_id, handle, pitch, w, h;
  uint64_t size;
  uint8_t *map;
  uint8_t *draw1, *draw2;
  uint8_t *rot;
} pds_drm_t;

static void drm_flush(lv_display_t *disp, const lv_area_t *area, uint8_t *px) {
  pds_drm_t *c = lv_display_get_driver_data(disp);
  lv_display_rotation_t rot = lv_display_get_rotation(disp);
  lv_area_t a = *area;
  int32_t w = lv_area_get_width(area), h = lv_area_get_height(area);
  uint8_t *src = px;
  uint32_t src_stride = w * 4;
  if (rot != LV_DISPLAY_ROTATION_0) {
    uint32_t dst_stride = (rot == LV_DISPLAY_ROTATION_180 ? w : h) * 4;
    lv_draw_sw_rotate(px, c->rot, w, h, src_stride, dst_stride, rot, LV_COLOR_FORMAT_XRGB8888);
    lv_display_rotate_area(disp, &a);
    src = c->rot;
    src_stride = dst_stride;
  }
  int32_t aw = lv_area_get_width(&a);
  for (int32_t y = a.y1; y <= a.y2; y++) {
    if (y < 0 || (uint32_t)y >= c->h) continue;
    memcpy(c->map + y * c->pitch + a.x1 * 4, src + (y - a.y1) * src_stride, aw * 4);
  }
#ifdef __linux__
  if (lv_display_flush_is_last(disp)) {
    struct drm_mode_fb_dirty_cmd d = { .fb_id = c->fb_id };
    ioctl(c->fd, DRM_IOCTL_MODE_DIRTYFB, &d); // nicht jeder Treiber braucht das
  }
#endif
  lv_display_flush_ready(disp);
}

lv_display_t *display_drm_create(const char *dev, int rotation, bool verbose) {
#ifndef __linux__
  (void)dev; (void)rotation;
  return NULL;
#else
  int fd = open(dev, O_RDWR | O_CLOEXEC);
  if (fd < 0) {
    pds_log("drm: %s: %s", dev, strerror(errno));
    return NULL;
  }
  if (ioctl(fd, DRM_IOCTL_SET_MASTER, 0) < 0 && verbose) pds_log("drm: kein Master-Zugriff (%s) – nutzt noch ein anderes Programm das Display?", strerror(errno));

  struct drm_mode_card_res res = { 0 };
  if (ioctl(fd, DRM_IOCTL_MODE_GETRESOURCES, &res) < 0 || !res.count_connectors) goto fail;
  uint32_t *conns = calloc(res.count_connectors, 4), *crtcs = calloc(res.count_crtcs + 1, 4), *encs = calloc(res.count_encoders + 1, 4), *fbs = calloc(res.count_fbs + 1, 4);
  res.connector_id_ptr = (uintptr_t)conns;
  res.crtc_id_ptr = (uintptr_t)crtcs;
  res.encoder_id_ptr = (uintptr_t)encs;
  res.fb_id_ptr = (uintptr_t)fbs;
  if (ioctl(fd, DRM_IOCTL_MODE_GETRESOURCES, &res) < 0) goto fail;

  uint32_t conn_id = 0, crtc_id = 0;
  struct drm_mode_modeinfo mode = { 0 };
  for (uint32_t i = 0; i < res.count_connectors && !conn_id; i++) {
    struct drm_mode_get_connector gc = { .connector_id = conns[i] };
    if (ioctl(fd, DRM_IOCTL_MODE_GETCONNECTOR, &gc) < 0) continue;
    if (verbose) pds_log("drm: Anschluss %u: Status %u, %u Modi", conns[i], gc.connection, gc.count_modes);
    // 1 = verbunden, 3 = unbekannt (manche Panel-Treiber melden ihren Status nicht)
    if ((gc.connection != 1 && gc.connection != 3) || !gc.count_modes) continue;
    struct drm_mode_modeinfo *modes = calloc(gc.count_modes, sizeof *modes);
    uint32_t *encids = calloc(gc.count_encoders + 1, 4);
    uint32_t *props = calloc(gc.count_props + 1, 4);
    uint64_t *pvals = calloc(gc.count_props + 1, 8);
    gc.modes_ptr = (uintptr_t)modes;
    gc.encoders_ptr = (uintptr_t)encids;
    gc.props_ptr = (uintptr_t)props;
    gc.prop_values_ptr = (uintptr_t)pvals;
    if (ioctl(fd, DRM_IOCTL_MODE_GETCONNECTOR, &gc) == 0) {
      mode = modes[0];
      for (uint32_t m = 0; m < gc.count_modes; m++)
        if (modes[m].type & DRM_MODE_TYPE_PREFERRED) { mode = modes[m]; break; }
      // CRTC über den Encoder finden
      uint32_t enc_id = gc.encoder_id;
      for (uint32_t e = 0; !crtc_id && e <= gc.count_encoders; e++) {
        uint32_t id = e == 0 ? enc_id : encids[e - 1];
        if (!id) continue;
        struct drm_mode_get_encoder ge = { .encoder_id = id };
        if (ioctl(fd, DRM_IOCTL_MODE_GETENCODER, &ge) < 0) continue;
        if (ge.crtc_id) crtc_id = ge.crtc_id;
        else for (uint32_t k = 0; k < res.count_crtcs; k++) if (ge.possible_crtcs & (1u << k)) { crtc_id = crtcs[k]; break; }
      }
      // kein Encoder mit CRTC gemeldet: den ersten CRTC nehmen
      if (!crtc_id && res.count_crtcs) crtc_id = crtcs[0];
      if (crtc_id) conn_id = conns[i];
    }
    free(modes); free(encids); free(props); free(pvals);
  }
  free(conns); free(crtcs); free(encs); free(fbs);
  if (!conn_id) {
    if (verbose) pds_log("drm: kein angeschlossenes Display gefunden");
    goto fail;
  }

  pds_drm_t *c = calloc(1, sizeof *c);
  c->fd = fd;
  c->w = mode.hdisplay;
  c->h = mode.vdisplay;
  struct drm_mode_create_dumb cd = { .width = c->w, .height = c->h, .bpp = 32 };
  if (ioctl(fd, DRM_IOCTL_MODE_CREATE_DUMB, &cd) < 0) goto fail_c;
  c->handle = cd.handle;
  c->pitch = cd.pitch;
  c->size = cd.size;
  struct drm_mode_fb_cmd fc = { .width = c->w, .height = c->h, .pitch = c->pitch, .bpp = 32, .depth = 24, .handle = c->handle };
  if (ioctl(fd, DRM_IOCTL_MODE_ADDFB, &fc) < 0) goto fail_c;
  c->fb_id = fc.fb_id;
  struct drm_mode_map_dumb md = { .handle = c->handle };
  if (ioctl(fd, DRM_IOCTL_MODE_MAP_DUMB, &md) < 0) goto fail_c;
  c->map = mmap(NULL, c->size, PROT_READ | PROT_WRITE, MAP_SHARED, fd, md.offset);
  if (c->map == MAP_FAILED) goto fail_c;
  memset(c->map, 0xFF, c->size);
  struct drm_mode_crtc sc = { .crtc_id = crtc_id, .fb_id = c->fb_id, .set_connectors_ptr = (uintptr_t)&conn_id, .count_connectors = 1, .mode = mode, .mode_valid = 1 };
  if (ioctl(fd, DRM_IOCTL_MODE_SETCRTC, &sc) < 0) {
    pds_log("drm: SETCRTC: %s", strerror(errno));
    goto fail_c;
  }
  pds_log("drm: %ux%u, pitch %u", c->w, c->h, c->pitch);

  // Auflösung des Panels; eine Drehung rechnet LVGL selbst um (Bild wird im Flush gedreht)
  lv_display_t *disp = lv_display_create(c->w, c->h);
  lv_display_set_rotation(disp, rotation == 90 ? LV_DISPLAY_ROTATION_90 : rotation == 180 ? LV_DISPLAY_ROTATION_180 : rotation == 270 ? LV_DISPLAY_ROTATION_270 : LV_DISPLAY_ROTATION_0);
  lv_display_set_color_format(disp, LV_COLOR_FORMAT_XRGB8888);
  uint32_t bsz = c->w * c->h * 4 / 4; // Viertel-Bildschirm je Puffer
  c->draw1 = aligned_alloc(64, bsz);
  c->draw2 = aligned_alloc(64, bsz);
  c->rot = aligned_alloc(64, bsz);
  lv_display_set_buffers(disp, c->draw1, c->draw2, bsz, LV_DISPLAY_RENDER_MODE_PARTIAL);
  lv_display_set_driver_data(disp, c);
  lv_display_set_flush_cb(disp, drm_flush);
  return disp;

fail_c:
  pds_log("drm: Einrichtung fehlgeschlagen: %s", strerror(errno));
  free(c);
fail:
  close(fd);
  return NULL;
#endif
}

// ---------------------------------------------------------------- Framebuffer (Rückfallebene)

lv_display_t *display_fb_create(const char *dev, int rotation) {
#ifndef __linux__
  (void)dev; (void)rotation;
  return NULL;
#else
  if (access(dev, R_OK | W_OK) != 0) return NULL;
  lv_display_t *disp = lv_linux_fbdev_create();
  if (!disp) return NULL;
  lv_linux_fbdev_set_file(disp, dev);
  lv_display_set_rotation(disp, rotation == 90 ? LV_DISPLAY_ROTATION_90 : rotation == 180 ? LV_DISPLAY_ROTATION_180 : rotation == 270 ? LV_DISPLAY_ROTATION_270 : LV_DISPLAY_ROTATION_0);
  return disp;
#endif
}

// ---------------------------------------------------------------- Simulator (für Bildschirmfotos)

typedef struct { uint8_t *fb; int w, h; } sim_ctx_t;

static void sim_flush(lv_display_t *disp, const lv_area_t *a, uint8_t *px) {
  sim_ctx_t *s = lv_display_get_driver_data(disp);
  int32_t w = lv_area_get_width(a);
  for (int32_t y = a->y1; y <= a->y2; y++) memcpy(s->fb + (y * s->w + a->x1) * 4, px + (y - a->y1) * w * 4, w * 4);
  lv_display_flush_ready(disp);
}

lv_display_t *display_sim_create(int w, int h) {
  sim_ctx_t *s = calloc(1, sizeof *s);
  s->w = w;
  s->h = h;
  s->fb = calloc(w * h, 4);
  lv_display_t *disp = lv_display_create(w, h);
  lv_display_set_color_format(disp, LV_COLOR_FORMAT_XRGB8888);
  uint32_t bsz = w * h * 4;
  lv_display_set_buffers(disp, aligned_alloc(64, bsz), NULL, bsz, LV_DISPLAY_RENDER_MODE_PARTIAL);
  lv_display_set_driver_data(disp, s);
  lv_display_set_flush_cb(disp, sim_flush);
  return disp;
}

bool display_sim_save(lv_display_t *disp, const char *path) {
  sim_ctx_t *s = lv_display_get_driver_data(disp);
  FILE *f = fopen(path, "wb");
  if (!f) return false;
  fprintf(f, "P6\n%d %d\n255\n", s->w, s->h);
  for (int i = 0; i < s->w * s->h; i++) {
    uint8_t *p = s->fb + i * 4;
    uint8_t rgb[3] = { p[2], p[1], p[0] };
    fwrite(rgb, 1, 3, f);
  }
  fclose(f);
  return true;
}

// ---------------------------------------------------------------- Hintergrundbeleuchtung

void backlight_set(const char *sysfs, int value) {
  if (!sysfs || !*sysfs) return;
  char p[192];
  snprintf(p, sizeof p, "%s/brightness", sysfs);
  FILE *f = fopen(p, "w");
  if (!f) return;
  fprintf(f, "%d\n", value);
  fclose(f);
}
