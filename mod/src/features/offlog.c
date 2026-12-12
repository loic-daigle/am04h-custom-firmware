/* Why the device last powered off, shown on Setup > Version, so a power-off nobody asked for
 * can be traced on the device.
 *
 * Every power-off goes through 0x14355; its hook (sdk/system.c) reads who called it:
 *  - four places call it when the power-off message (0x7006) arrives; the message itself is
 *    posted from four places, each hooked here to note why (power key, auto power off,
 *    G-sensor timer, low battery);
 *  - others call it directly: HDMI unplugged (0x107F8, stock), power key held (0x1C6D0),
 *    after a firmware update (0x12FB2), and two more kept as their address.
 * The firmware writes the settings to flash while powering off (0x14562).
 * +0x80: in a USB session (0x16A698), or within 5 s of leaving the USB menu. */
#include "mod.h"

#define fw_post ((uint32_t (*)(uint32_t, uint32_t, uint32_t, uint32_t, uint32_t))0x1d9)
enum { OFF_KEY = 1, OFF_IDLE, OFF_GSENSOR, OFF_BATTERY, OFF_HDMI, OFF_KEYHOLD, OFF_UPDATE, OFF_OTHER = 15 };

static uint8_t posted;                         /* reason of a power-off message just sent */
static uint32_t posted_t;

static uint32_t off_post(int why, uint32_t q, uint32_t msg, uint32_t a, uint32_t b, uint32_t c)
{
    posted = (uint8_t)why;
    posted_t = sys_ticks();
    return fw_post(q, msg, a, b, c);
}
uint32_t hk_off_key(uint32_t q, uint32_t m, uint32_t a, uint32_t b, uint32_t c)     { return off_post(OFF_KEY, q, m, a, b, c); }
uint32_t hk_off_idle(uint32_t q, uint32_t m, uint32_t a, uint32_t b, uint32_t c)    { return off_post(OFF_IDLE, q, m, a, b, c); }
uint32_t hk_off_gsensor(uint32_t q, uint32_t m, uint32_t a, uint32_t b, uint32_t c) { return off_post(OFF_GSENSOR, q, m, a, b, c); }
uint32_t hk_off_battery(uint32_t q, uint32_t m, uint32_t a, uint32_t b, uint32_t c) { return off_post(OFF_BATTERY, q, m, a, b, c); }

static const uint32_t on_message[] = {0x1777a, 0x185c8, 0x1be8c, 0x1f558};   /* call sites */
static const struct { uint32_t site; uint8_t why; } direct[] = {
    {0x107f8, OFF_HDMI}, {0x1c6d0, OFF_KEYHOLD}, {0x12fb2, OFF_UPDATE},
};

void off_note(uint32_t ret)
{
    uint32_t site = (ret & ~1u) - 4, now = sys_ticks();
    uint8_t why = OFF_OTHER;
    for (unsigned i = 0; i < sizeof on_message / sizeof *on_message; i++)
        if (site == on_message[i] && posted && now - posted_t < 3000) why = posted;
    for (unsigned i = 0; i < sizeof direct / sizeof *direct; i++)
        if (site == direct[i].site) why = direct[i].why;
    uint32_t left = sys_usb_left();
    int usb = *(volatile uint8_t *)0x16a698 || (left && now - left < 5000);   /* USB session on */
    cfg_set(CFG_LASTOFF, (uint8_t)(why | (usb ? 0x80 : 0)));
    cfg_set(CFG_LASTOFF_AT, (uint8_t)(site >> 1));
    cfg_set(CFG_LASTOFF_AT + 1, (uint8_t)(site >> 9));
}

static char *hex(char *p, uint32_t v)
{
    p = fmt_s(p, "0x");
    for (int sh = 16; sh >= 0; sh -= 4) {
        unsigned d = (v >> sh) & 15;
        if (sh == 16 && !d) continue;
        *p++ = (char)(d < 10 ? '0' + d : 'A' + d - 10);
    }
    *p = 0;
    return p;
}

/* "Last power off: low battery, after USB", or 0 when nothing is recorded */
char *off_info(char *p)
{
    static const char *const names[] = {"", "power key", "auto power off", "G-sensor timer", "low battery",
                                        "HDMI unplugged", "power key", "firmware update"};
    uint8_t v = cfg_get(CFG_LASTOFF), w = v & 0x7f;
    if (w == 0 || (w > OFF_UPDATE && w != OFF_OTHER)) return 0;
    p = fmt_s(p, "Last power off: ");
    if (w == OFF_OTHER)
        p = hex(fmt_s(p, "from "), ((uint32_t)cfg_get(CFG_LASTOFF_AT) << 1) | ((uint32_t)cfg_get(CFG_LASTOFF_AT + 1) << 9));
    else
        p = fmt_s(p, names[w]);
    if (v & 0x80) p = fmt_s(p, ", after USB");
    *p = 0;
    return p;
}
