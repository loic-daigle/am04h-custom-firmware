/* Shared definitions of the bundled features: setting slots and button names. */
#pragma once
#include "../theme.h"

/* setting slots (cfg_get/cfg_set); 0 is always the default value */
enum {
    CFG_CROSS = 0,      /* 0 small, 1 off, 2 large, 3 full lines */
    CFG_GRID = 1,       /* 0 off, 1 thirds, 2 fine */
    CFG_KEYHUD = 2,     /* 0 on, 1 off */
    CFG_OSD = 3,        /* live-view status icons: 0 hi-res, 1 stock, 2 hidden */
    CFG_MENUVAL = 4,    /* stock menus show each item's current value: 0 on, 1 off */
    CFG_FREEZE = 5,     /* hold DOWN freezes the live picture: 0 on, 1 off */
};

/* ADC key index -> button (measured on the device with the key HUD) */
#define KEY_CAMERA 0
#define KEY_MENU   2     /* MODE button */
#define KEY_OK     3
#define KEY_DOWN   4
#define KEY_UP     5
/* open the mod menu by holding this key. Not MENU: the stock firmware switches mode on a held
 * MENU (0xF1BD: count > 0x18 -> message 0x7000). A held UP only repeats one step. */
#define KEY_OPEN KEY_UP
#define HOLD 40          /* scan ticks: the key scanner calls the handler once at 40 while held */

int modmenu_open(void);
int freeze_active(void);
