/* AM04H mod SDK - everything a feature needs, on top of the stock firmware.
 *
 *   gfx      anti-aliased drawing into any 1024x600 RGB565 frame (explicit target, thread safe)
 *   assets   icons and the font from the asset pack in flash (0x109000)
 *   system   app state, frame hook, key hook, persistent settings
 *   features each feature is a feature_t in features.c: a per-frame draw and a key handler
 *
 * Threads: frame callbacks run in the display task, key callbacks in the peripheral task, the
 * menu skin in the UI state task. Keep key callbacks short: set flags, draw in the frame callback.
 * No floating point (the RTOS context switch is not known to save FPU registers).
 */
#pragma once
#include <stdint.h>
#include "../../fw.h"

/* ------------------------------------------------------------------ firmware (more) */
#define fw_flash_read  ((void (*)(uint32_t addr, void *dst))0x458c9)   /* 256 bytes, mutex inside */
#define fw_inflate     ((int (*)(const void *after_magic, void *dst))0x5015d)
#define fw_qpush       ((int (*)(void *queue, void *item))0x6cf9)       /* display frame queue push */
#define fw_keymode     ((void (*)(uint32_t mode))0xfa51)                /* rewrites the key table */
#define fw_ticks       ((uint32_t (*)(void))0x47fb9)                    /* RTOS tick counter */
#define fw_cfg_store   ((void (*)(void))0x1274d)                        /* write user config if dirty */

#define FW_STATE       (*(volatile uint16_t *)0x1941c0)  /* 0x100 video, 0x101 photo, 0x102 playback, 0x103 menu */
#define ST_VIDEO 0x100
#define ST_PHOTO 0x101
#define ST_PLAYBACK 0x102
#define ST_MENU 0x103

/* user config sector (512 B, saved by the firmware when dirty): we own bytes 0x180..0x1BF */
#define FW_CFG         ((volatile uint8_t *)0x193b6c)
#define FW_CFG_DIRTY   (FW_CFG[0x44])

/* ------------------------------------------------------------------ colours */
#define RGB(r, g, b) (uint16_t)((((r) & 0xF8) << 8) | (((g) & 0xFC) << 3) | ((b) >> 3))
#define C_WHITE  RGB(255, 255, 255)
#define C_BLACK  RGB(0, 0, 0)

/* ------------------------------------------------------------------ gfx (fb = 1024x600, stride 1024) */
#define FB_W 1024
#define FB_H 600
void g_blend(uint16_t *fb, int x, int y, uint16_t c, int a);          /* a = 0..16 */
void g_blend8(uint16_t *fb, int x, int y, uint16_t c, int a);         /* a = 0..256 */
void g_fill(uint16_t *fb, int x, int y, int w, int h, uint16_t c, int a);
void g_rrect(uint16_t *fb, int x, int y, int w, int h, int r, uint16_t c, int a);
void g_rrect_outline(uint16_t *fb, int x, int y, int w, int h, int r, int t, uint16_t edge, uint16_t fill);
/* horizontal / vertical line, position and thickness in 1/16 px (sub-pixel, anti-aliased) */
void g_hline16(uint16_t *fb, int x0, int x1, int y16, int t16, uint16_t c, int a);
void g_vline16(uint16_t *fb, int x16, int y0, int y1, int t16, uint16_t c, int a);
/* any line, end points and thickness in 1/16 px, round caps, anti-aliased */
void g_line16(uint16_t *fb, int x0, int y0, int x1, int y1, int t16, uint16_t c, int a);
/* ring (t16 > 0) or disc (t16 = 0), centre and radius in 1/16 px */
void g_circle16(uint16_t *fb, int cx, int cy, int r16, int t16, uint16_t c, int a);

/* ------------------------------------------------------------------ assets */
#define T_ICON2 1
#define T_FONT 2
#define T_ICONC 3
#define KEY_FONT 0x544E4F46u
typedef struct { uint32_t key; uint16_t type, w, h, extra; uint32_t off, csize, usize; } pent_t;
const pent_t *asset(uint32_t key, const uint8_t **data);   /* 0 if missing or busy (other task loading) */
/* same, only an entry of this type (the same stock image can have a menu and an OSD version) */
const pent_t *asset_t(uint32_t key, uint32_t type, const uint8_t **data);
void asset_drop(uint32_t key);
void g_icon2(uint16_t *fb, const pent_t *e, const uint8_t *d, int x, int y, uint16_t white, uint16_t black);
void g_icon2w(uint16_t *fb, const pent_t *e, const uint8_t *d, int x, int y, uint16_t white);
void g_iconc(uint16_t *fb, const pent_t *e, const uint8_t *d, int x, int y, int a);   /* colour icon */
int  font_ok(void);
int  font_ascent(void);
int  g_text_width(const char *s);
void g_text(uint16_t *fb, const char *s, int x, int baseline, uint16_t c, int a);
/* digits on a fixed pitch; returns the end x; draw = 0 only measures */
int  g_text_tab(uint16_t *fb, const char *s, int x, int baseline, uint16_t c, int draw);
int  g_text_tab_n(uint16_t *fb, const char *s, int n, int x, int baseline, uint16_t c, int draw);
/* small helpers */
char *fmt_u(char *p, uint32_t v);          /* decimal, returns end */
char *fmt_s(char *p, const char *s);

/* ------------------------------------------------------------------ system */
void sdlog_flush(void);
void off_note(uint32_t caller);             /* features/offlog.c: power off starting */
uint32_t sys_usb_left(void);
/* USB replug diagnostics (build with MOD_DEFINES=USB_PROBE, features/debug.c): step markers */
#ifdef USB_PROBE
extern volatile uint32_t probe_stage;
#define PROBE(s) (probe_stage = (uint32_t)(s))
void probe_frame(uint16_t *frame);
void probe_scan(void);
#else
#define PROBE(s) ((void)0)
#endif               /* tick when the USB loop last ended, 0 = never */
uint32_t sys_frames(void);                 /* frames presented since boot */
int  sys_live(void);
int  sys_usb_menu(void);                   /* the USB menu / USB mode screens are up */                       /* live camera view (video or photo, not in a menu) */
int  sys_key_repeat(void);                /* in a key callback: this hold repeats one already reported */
uint32_t sys_ticks(void);                  /* firmware tick, 1 ms */
int  sys_menu_repeat(void);                /* UP/DOWN held in a menu: 0 no, 1 repeating, 2 fast (>2.5 s) */
void sys_menu_moved(void);                 /* the menu handled a step (paces the repeat) */
void sys_keep_awake(void);                 /* hold off the screen saver and auto power off for 2 s */
void sys_press(int key);                 /* a short press, as the user would do it */
int  keymap_run(int key, int dur);         /* features/keymap.c: 1 if a row took the key */

/* settings: 48 bytes that survive power off (saved with the firmware's config) */
#define CFG_SIZE 48
uint8_t cfg_get(int i);
void cfg_set(int i, uint8_t v);            /* marks the firmware config dirty: saved at power off */

/* keys: index 0..6 of the ADC key table (names still to be confirmed on the device) */
#define KEY_N 7
enum { KEV_RELEASE = 0, KEV_LONG = 1 };

/* ------------------------------------------------------------------ features */
typedef struct {
    const char *name;
    void (*init)(void);
    void (*frame)(uint16_t *fb, int state);            /* draw on a frame about to be shown */
    int  (*key)(int key, int ev, int dur);             /* return 1 to swallow the key */
} feature_t;
extern const feature_t *const features[];
