/* Why the device last powered off (shown on Setup > Version). */
#include "mod.h"

/* ------------------------------------------------------------------ why it powered off
 * The firmware posts its power-off message (0x7006) from four places; each is hooked to save
 * the reason first (the firmware writes the settings to flash while powering off). Shown on
 * Setup > Version, so a power-off nobody asked for can be traced on the device.
 * Reason +0x80: within 5 s of leaving the USB menu / PC camera. */
#define fw_post ((uint32_t (*)(uint32_t, uint32_t, uint32_t, uint32_t, uint32_t))0x1d9)
enum { OFF_KEY = 1, OFF_IDLE, OFF_GSENSOR, OFF_BATTERY };

static uint32_t off_post(int why, uint32_t q, uint32_t msg, uint32_t a, uint32_t b, uint32_t c)
{
    uint32_t left = sys_usb_left();
    int after_usb = left && sys_ticks() - left < 5000;
    cfg_set(CFG_LASTOFF, (uint8_t)(why | (after_usb ? 0x80 : 0)));
    return fw_post(q, msg, a, b, c);
}
uint32_t hk_off_key(uint32_t q, uint32_t m, uint32_t a, uint32_t b, uint32_t c)     { return off_post(OFF_KEY, q, m, a, b, c); }
uint32_t hk_off_idle(uint32_t q, uint32_t m, uint32_t a, uint32_t b, uint32_t c)    { return off_post(OFF_IDLE, q, m, a, b, c); }
uint32_t hk_off_gsensor(uint32_t q, uint32_t m, uint32_t a, uint32_t b, uint32_t c) { return off_post(OFF_GSENSOR, q, m, a, b, c); }
uint32_t hk_off_battery(uint32_t q, uint32_t m, uint32_t a, uint32_t b, uint32_t c) { return off_post(OFF_BATTERY, q, m, a, b, c); }

/* "Last power off: low battery, after USB", or 0 when nothing is recorded */
char *off_info(char *p)
{
    static const char *const names[] = {"", "power key", "auto power off", "G-sensor timer", "low battery"};
    uint8_t v = cfg_get(CFG_LASTOFF);
    if ((v & 0x7f) == 0 || (v & 0x7f) > 4) return 0;
    p = fmt_s(p, "Last power off: ");
    p = fmt_s(p, names[v & 0x7f]);
    if (v & 0x80) p = fmt_s(p, ", after USB");
    *p = 0;
    return p;
}
