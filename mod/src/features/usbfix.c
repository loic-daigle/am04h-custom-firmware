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
 *    glitch at worst) instead of 0.
 *
 *  - Either mode, then replug: the whole device froze (still did with the two fixes above). On
 *    cable in, the USB set-up (0x22360) starts the controller with 0x57D70, which sets its reset
 *    bit (0xD1100080 bit 18) and waits for the hardware to clear it, with no time limit. A session's
 *    stop never resets the controller (0x3EAB4 only clears a structure), and after the unplug
 *    the bus is suspended; the reset then does not finish and the USB task spins forever,
 *    starving the rest. The firmware has a recovery for a failed connection ("total reinit",
 *    0x2247C: PHY reset 0xFFEC, 10 ms, PHY on 0x22B44, 10 ms) but it only runs after that wait.
 *    So the reset is tried here first with a time limit, and the recovery run when it does not
 *    finish; after 3 tries the set-up is told the start failed ("drv_l1_usbd_init failed!",
 *    which it handles: no USB this time, no freeze). */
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
#define POOL_FRAME0 0x1800000u                /* the pool's first frame (fixed at boot) */
uint32_t hk_usb_frame(uint32_t pool)
{
    for (int i = 0; i < 2000; i++) {
        uint32_t f = fw_take_frame(pool);
        if (f) return f;
        fw_sleep(1);
    }
    return POOL_FRAME0;                          /* never 0 */
}

/* 0x223DC: start the USB controller, never waiting forever */
#define USBC (*(volatile uint32_t *)0xd1100080)
#define USBC_RESET 0x40000u
#define fw_l1_start ((uint32_t (*)(void))0x57d71)
#define fw_phy_reset ((void (*)(void))0xffed)
#define fw_phy_on ((void (*)(void))0x22b45)
#define fw_msleep ((void (*)(uint32_t))0x46455)
static int reset_finishes(void)
{
    USBC |= USBC_RESET;
    for (int i = 0; i < 100; i++) {
        if (!(USBC & USBC_RESET)) return 1;
        fw_msleep(1);
    }
    return 0;
}
uint32_t hk_usb_start(void)
{
    PROBE(1);
    for (int tries = 0; tries < 3; tries++) {
        if (reset_finishes()) {
            uint32_t r = fw_l1_start();
            PROBE(2);
            return r;
        }
        fw_phy_reset(); fw_msleep(10); fw_phy_on(); fw_msleep(10);   /* the firmware's own recovery */
    }
    PROBE(3);
    return 0xffffffffu;                                              /* start failed */
}
