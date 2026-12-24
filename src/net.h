// WLAN-Zustand lesen (ohne Zusatzprogramme: /proc, /sys und ioctl)
#pragma once
#include "state.h"

void wifi_read(wifi_t *w);
