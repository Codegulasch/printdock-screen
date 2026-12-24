// Test der Moonraker-Anbindung gegen einen Schein-Server: tests/run-mr-test.sh
#include <stdio.h>
#include <string.h>
#include <unistd.h>
#include "moonraker.h"
#include "state.h"
state_t g_state;
#include <stdarg.h>
void pds_log(const char *fmt, ...) { va_list a; va_start(a, fmt); vprintf(fmt, a); va_end(a); putchar(10); }
void state_init(void) { memset(&g_state, 0, sizeof g_state); pthread_mutex_init(&g_state.lock, NULL); }
int main(int argc, char **argv) {
  state_init();
  mr_start(argc > 1 ? argv[1] : "http://127.0.0.1:17125", "tests/out-objekte.json");
  mr_gcode("G28");
  sleep(3);
  mr_stop();
  state_lock();
  printf("online=%d klippy=%d job=%d file=%s progress=%.2f layer=%d/%d total=%.0f\n", g_state.mr_online, g_state.klippy, g_state.job, g_state.filename, g_state.progress, g_state.layer, g_state.layer_total, g_state.total_duration);
  for (int i = 0; i < 4; i++) printf("T%d %s temp=%.1f/%.0f slot loaded=%d mat='%s' vendor='%s' color=%06X tag=%d w=%d\n", i, g_state.ext[i].present ? "da" : "--", g_state.ext[i].temp, g_state.ext[i].target, g_state.slot[i].loaded, g_state.slot[i].material, g_state.slot[i].vendor, g_state.slot[i].color, g_state.slot[i].from_tag, g_state.slot[i].weight_g);
  printf("bed %.1f/%.0f tool=%d homed=%d fan=%.2f\n", g_state.bed.temp, g_state.bed.target, g_state.active_tool, g_state.homed_xyz, g_state.fan);
  state_unlock();
  return 0;
}
