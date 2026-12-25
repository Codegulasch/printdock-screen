// Nur für den Simulator auf dem Mac: so viel von linux/input.h, dass es übersetzt. Touch gibt es dort nicht.
#pragma once
#include <sys/time.h>
#include <sys/ioctl.h>
#include <stdint.h>
struct input_event { struct timeval time; uint16_t type, code; int32_t value; };
struct input_absinfo { int32_t value, minimum, maximum, fuzz, flat, resolution; };
struct input_id { uint16_t bustype, vendor, product, version; };
#define input_event_sec time.tv_sec
#define input_event_usec time.tv_usec
#define EVIOCGID _IOR('E', 0x02, struct input_id)
#define EVIOCGNAME(len) _IOC(IOC_OUT, 'E', 0x06, len)
#define EVIOCGBIT(ev, len) _IOC(IOC_OUT, 'E', 0x20 + (ev), len)
#define EVIOCGABS(abs) _IOR('E', 0x40 + (abs), struct input_absinfo)
#define EV_SYN 0
#define EV_KEY 1
#define EV_REL 2
#define EV_ABS 3
#define SYN_REPORT 0
#define SYN_DROPPED 3
#define REL_X 0
#define REL_Y 1
#define ABS_X 0
#define ABS_Y 1
#define ABS_MT_SLOT 0x2f
#define ABS_MT_POSITION_X 0x35
#define ABS_MT_POSITION_Y 0x36
#define ABS_MT_TRACKING_ID 0x39
#define ABS_CNT 0x40
#define KEY_UP 103
#define KEY_DOWN 108
#define KEY_LEFT 105
#define KEY_RIGHT 106
#define KEY_ESC 1
#define KEY_BACKSPACE 14
#define KEY_TAB 15
#define KEY_ENTER 28
#define KEY_DELETE 111
#define KEY_HOME 102
#define KEY_END 107
#define KEY_NEXT 0x197
#define KEY_PREVIOUS 0x19c
#define BTN_MOUSE 0x110
#define BTN_LEFT 0x110
#define BTN_TOUCH 0x14a
#define KEY_CNT 0x300
