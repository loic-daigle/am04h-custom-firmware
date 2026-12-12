/* Starting USB a second time without restarting. The stock firmware never did: it powered off
 * after a PC camera / SD card session ended by unplugging (features/idle.c now keeps it on), so
 * leftovers of the first session broke the next connection (device, 2026-12-12):
 *
 *  - PC camera, then replug: the device went dark at once, no power-off screen. The PC camera
 *    driver installs its handler for USB bus events (callback #4, 0x41EB6 -> 0x41991) and its stop
 *    (0x41EE8) is empty, so the handler stays. On "suspend" it arms the watchdog for an immediate
 *    reset (0x419AE "OPEN WATCHDOG!!!": 0x8003 -> 0xD0000028), so the chip reset and let go of
 *    the power. Its handler is wrapped: suspend is not passed on (a dashcam reboot), every other
 *    event is. And when the session ends (features/idle.c hk_usb_end) the default handler
 *    (0x3E545, what the cable-in set-up 0x223CC installs) is put back.
 *
 *  - SD card mode, then replug: the screen froze. On "connected to PC" the screen code (0x133E0)
 *    waits 50 x 1 ms for a free frame (pool 0x169DEC, 4 frames, 0x6C90) and, if none came, goes on
 *    with address 0 and clears 0x12C000 bytes from there: the firmware's own code. The wait is
 *    made 2 s here; if still none, it gets the first frame of the pool (drawn over, a moment's
 *    glitch at worst) instead of 0. */
#include "mod.h"

#define fw_set_cb ((uint32_t (*)(uint32_t, uint32_t, uint32_t, uint32_t))0x3e941)
#define UVC_EVENTS ((uint32_t (*)(uint32_t, uint32_t, uint32_t, uint32_t))0x41991)
#define DEFAULT_EVENTS 0x3e545
#define EV_SUSPEND 5

static uint32_t uvc_events(uint32_t ev, uint32_t a1, uint32_t a2, uint32_t a3)
{
    if (ev == EV_SUSPEND) return 0;
    return UVC_EVENTS(ev, a1, a2, a3);
}

/* 0x41EB6: the PC camera driver installs its bus-event handler */
uint32_t hk_uvc_set_events(uint32_t idx, uint32_t fn, uint32_t a2, uint32_t a3)
{
    if (idx == 4 && fn == 0x41991) fn = (uint32_t)uvc_events;
    return fw_set_cb(idx, fn, a2, a3);
}

/* the USB session is over: the default bus-event handler again */
void usb_default_events(void) { fw_set_cb(4, DEFAULT_EVENTS, 0, 0); }

/* 0x133F8: a free frame for the USB screen */
#define fw_take_frame ((uint32_t (*)(uint32_t))0x6c91)
#define fw_sleep ((uint32_t (*)(uint32_t))0x48291)
#define POOL ((volatile uint32_t *)0x169dec)
static uint32_t pool0;
uint32_t hk_usb_frame(uint32_t pool)
{
    if (!pool0 && POOL[0]) pool0 = POOL[0];
    for (int i = 0; i < 2000; i++) {
        uint32_t f = fw_take_frame(pool);
        if (f) return f;
        fw_sleep(1);
    }
    return pool0 ? pool0 : 0x1800000;            /* never 0 */
}
