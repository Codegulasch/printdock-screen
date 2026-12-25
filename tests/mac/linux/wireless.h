// Nur für den Simulator auf dem Mac, dort wird kein WLAN ausgelesen
#pragma once
#include <net/if.h>
#define IW_ESSID_MAX_SIZE 32
#define SIOCGIWESSID 0x8B1B
struct iwreq { char ifr_name[16]; union { struct { void *pointer; unsigned short length, flags; } essid; } u; };
