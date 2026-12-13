/* The IR remote. Its receiver gives a 3-bit code on GPIO 0x27/0x2E/0x38 and 0x1C439 (a GPIO
 * callback) runs one action per code, by calling the firmware functions directly (not through
 * the key table): 1 camera button = OK (0x1035C(5)), 3 MODE (0x10484), 4 record (0xF300, the
 * handler of key 1), 5 DOWN (0xF148), 6 play (0x103BC), 7 UP (0xF0A4).
 *
 *  - A remote key counts as activity, like a front button (idle time 0, screen on): we hook the
 *    log call at 0x1C45C, made for every code.
 *  - Every remote key goes through the same key map as the front buttons (features/keymap.c),
 *    as a short press of the matching button, before its stock action: zoom, measuring,
 *    calibration... work the same from the remote. We hook the tail calls of 0x1C439.
 *  - Play acts as OK in the menus and in the USB menu (the camera button still does too). */
#include "mod.h"

#define APP_STATE  (*(volatile uint16_t *)0x1941c0)
#define fw_log     ((int (*)(const char *, uint32_t))0x266dd)
#define fw_play    ((uint32_t (*)(uint32_t))0x103bd)
#define fw_ok      ((uint32_t (*)(uint32_t))0x1035d)
#define fw_mode    ((uint32_t (*)(uint32_t))0x10485)
#define fw_up      ((uint32_t (*)(uint32_t))0xf0a5)
#define fw_down    ((uint32_t (*)(uint32_t))0xf149)
#define fw_rec     ((uint32_t (*)(uint32_t))0xf301)

int hk_remote_log(const char *fmt, uint32_t code)
{
    idle_activity(IDLE_WAKE_NOW);                 /* like a front button (0xF7BC) */
    return fw_log(fmt, code);
}

/* a remote key = a short press of `key` for the key map, then the stock action */
#define REMOTE(name, key, stock) \
    uint32_t name(uint32_t a) { if (keymap_run(key, 3)) return 0; return stock(a); }

REMOTE(hk_remote_ok,   KEY_OK,   fw_ok)
REMOTE(hk_remote_mode, KEY_MENU, fw_mode)
REMOTE(hk_remote_up,   KEY_UP,   fw_up)
REMOTE(hk_remote_down, KEY_DOWN, fw_down)
/* record: a second record code within 3 s is ignored (a stop can take up to 2 s: the audio task
 * finishes its 2 s buffer) (a held or repeated IR code started a new
 * recording right after a stop, device 2026-12-13) */
static uint32_t rec_at;
static uint8_t rec_seen;
uint32_t hk_remote_rec(uint32_t a)
{
    uint32_t now = sys_ticks();
    if (rec_seen && now - rec_at < 3000) { rec_note(31); return 0; }   /* record log: ignored repeat */
    rec_seen = 1;
    rec_at = now;
    rec_note(30);                                 /* record log: remote record key */
    if (keymap_run(1, 3)) return 0;
    return fw_rec(a);
}

uint32_t hk_remote_play(uint32_t a)
{
    if (APP_STATE == 0x103 || sys_usb_menu()) return hk_remote_ok(5);   /* menus: OK */
    return fw_play(a);
}
