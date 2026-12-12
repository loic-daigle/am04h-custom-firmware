/* Shared definitions of the bundled features: setting slots and button names. */
#pragma once
#include "../theme.h"

/* setting slots (cfg_get/cfg_set); 0 is always the default value */
enum {
    CFG_CROSS = 0,      /* 0 small, 1 off, 2 large, 3 full lines */
    CFG_GRID = 1,       /* 0 off, 1 thirds, 2 fine */
    /* 2: free (was the key display) */
    CFG_OSD = 3,        /* live-view status icons: 0 hi-res, 1 stock, 2 hidden */
    CFG_MENUVAL = 4,    /* stock menus show each item's current value: 0 on, 1 off */
    CFG_FREEZE = 5,     /* hold DOWN freezes the live picture: 0 on, 1 off */
    CFG_SCALE = 6,      /* live view: 0 scale bar, 1 off, 2 measure (calipers on UP/DOWN) */
    CFG_CALREF = 7,     /* last calibration reference: 0 1 mm, 1 2 mm, 2 5 mm, 3 10 mm */
    CFG_PXMM_LO = 8,    /* calibration: screen pixels per mm x16 (u16, 0 = not calibrated) */
    CFG_PXMM_HI = 9,
    CFG_MOTION = 10,    /* motion in the picture counts as activity: 0 on, 1 off, 2 on + readout */
    CFG_ZOOM = 11,      /* UP/DOWN in the live view zoom: 0 on, 1 off */
    CFG_UVCQ = 12,      /* PC camera JPEG quality: 0 high (85), 1 stock, 2 max (95) */
    CFG_ZWAY_OLD = 13,  /* (zoom way, first version: picture check) unused */
    CFG_ZWAY_OLD2 = 14, /* (zoom way, second version: froze at 4x) unused */
    CFG_ZWAY_OLD3 = 15, /* (zoom way, third version: the zoom-out freeze marked way A) unused */
    CFG_ZWAY_OLD4 = 16, /* (zoom way, fourth version: 3x zoom-out may have marked way A) unused */
    CFG_ZWAY_OLD5 = 17, /* (zoom way, fifth version: filter left on, may have marked way A) unused */
    CFG_ZWAY_OLD6 = 18, /* (zoom way, sixth version: A first) unused */
    CFG_ZWAY = 19,      /* zoom: which way the scaler takes new steps (features/zoom.c) */
    CFG_LASTOFF = 20,   /* why the device last powered off (features/offlog.c), +0x80: right after USB */
};

/* ADC key index -> button (measured on the device with the key HUD) */
#define KEY_CAMERA 0
#define KEY_MENU   2     /* MODE button */
#define KEY_OK     3
#define KEY_DOWN   4
#define KEY_UP     5
/* open the mod menu by holding this key. Not MENU: the stock firmware switches mode on a held
 * MENU (0xF1BD: count > 0x18 -> message 0x7000). A held UP only repeats one step. */
#define HOLD 40          /* scan ticks: the key scanner calls the handler once at 40 while held */

int freeze_active(void);
/* activity that counts like a button press (features/idle.c) */
enum { IDLE_WAKE_NONE = 0, IDLE_WAKE_TASK = 1, IDLE_WAKE_NOW = 2 };
void idle_activity(int how);
/* key actions, bound in features/keymap.c: return 1 when they took the key */
int zoom_step(int arg);
int freeze_toggle(int arg);
int scale_step(int arg);
int scale_save(int arg);
int scale_cancel(int arg);
void scale_calibrate(int ref);
int  zoom_x1000(void);
char *uvc_info(char *p);          /* last PC camera session, for Setup > Version */
char *off_info(char *p);          /* why it last powered off, for Setup > Version */
