/* The IR remote. Its receiver gives a 3-bit code on GPIO 0x27/0x2E/0x38 and 0x1C439 (a GPIO
 * callback) runs one action per code: 1 OK (the camera button), 3 MODE, 4 record, 5 DOWN,
 * 6 play (playback), 7 UP.
 *  - Its key presses did not count as activity: the screen saver and auto power off kept
 *    counting, and a press did not wake a dark screen. We do what a front button does
 *    (0xF7BC: idle time 0, backlight on) when the remote's code is logged (0x1C45C).
 *  - In the menus, Play acts as OK (the camera button still does too). */
#include "mod.h"

#define IDLE       (*(volatile uint32_t *)0x1936dc)
#define APP_STATE  (*(volatile uint16_t *)0x1941c0)
#define fw_log     ((int (*)(const char *, uint32_t))0x266dd)
#define fw_lcd     ((void (*)(uint32_t))0xf719)
#define fw_play    ((uint32_t (*)(uint32_t))0x103bd)
#define fw_ok      ((uint32_t (*)(uint32_t))0x1035d)

int hk_remote_log(const char *fmt, uint32_t code)
{
    IDLE = 0;                   /* like a front button (0xF7BC) */
    fw_lcd(1);
    return fw_log(fmt, code);
}

uint32_t hk_remote_play(uint32_t a)
{
    if (APP_STATE == 0x103) return fw_ok(5);       /* menu: OK, as the remote's camera button */
    return fw_play(a);
}
