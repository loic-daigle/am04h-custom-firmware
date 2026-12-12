/* Why the device last powered off, shown on Setup > Version, so a power-off nobody asked for
 * can be traced on the device.
 *
 * Every power-off goes through 0x14355; its hook (sdk/system.c) reads who called it:
 *  - four places call it when the power-off message (0x7006) arrives; the message itself is
 *    posted from four places, each hooked here to note why (power key, auto power off,
 *    G-sensor timer, low battery);
 *  - others call it directly: HDMI unplugged (0x107F8, stock), power key held (0x1C6D0),
 *    after a firmware update (0x12FB2), and two more shown as "other" (issue #3).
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
}

/* "Last power off: low battery, after USB", or 0 when nothing is recorded */
char *off_info(char *p)
{
    static const char *const names[] = {"", "power key", "auto power off", "G-sensor timer", "low battery",
                                        "HDMI unplugged", "power key", "firmware update"};
    uint8_t v = cfg_get(CFG_LASTOFF), w = v & 0x7f;
    if (w == 0 || (w > OFF_UPDATE && w != OFF_OTHER)) return 0;
    p = fmt_s(p, "Last power off: ");
    p = fmt_s(p, w == OFF_OTHER ? "other" : names[w]);
    if (v & 0x80) p = fmt_s(p, ", after USB");
    *p = 0;
    return p;
}

/* ------------------------------------------------------------------ why a recording stopped
 * Recordings stopped after 2-3 frames on the device (2026-12-12) with plenty of free space. The
 * recorder prints a message at each stop / failure point; each print is hooked here to keep the
 * last four reasons (settings 23..26, saved at power off), shown on Setup > Version as numbers:
 *   1 stop  2 stop failed  3 file open failed  4 autodel unlock ack failed  5 record fail 1
 *   6 autodel unlock failed  7 record fail  8 no free space  9 encoder ack failed
 *   10 autodel lock ack failed  11 REC_STOP message  12 REC_RESTART message  13 too short
 *   14 autodel lock failed  15 avi packer stop failed  16 cyclic request failed
 *   17 encoder mailbox ack failed  18 encoder queue post failed  19 encoder start returned fail
 * "Record fail" (7) is stored as 70 + the step of video_encode_start (0x9C54) that failed:
 *   71 packer setup (main)  72 packer setup (rear)  73 packer send (main)  74 packer send (rear)
 *   75 encoder start  76 audio start   (70 = none of these: the failure came from elsewhere) */
#define fw_log ((uint32_t (*)(uint32_t, uint32_t, uint32_t, uint32_t))0x266dd)
static const uint32_t rec_msgs[] = {
    0xa4e0c, 0xa4df0, 0xa4dac, 0xa4e74, 0xa4e20, 0xa4e38, 0xa4ea4, 0xa4f18,
    0xa4f60, 0xa5138, 0xa5234, 0xa5214, 0xa5034, 0xa5100, 0xa5190, 0xa5164,
    0x82e80, 0x82e6c, 0x82e9c,
};
extern uint8_t enc_step;                             /* features/encstep.c */
uint32_t hk_reclog(uint32_t fmt, uint32_t a1, uint32_t a2, uint32_t a3)
{
    for (unsigned i = 0; i < sizeof rec_msgs / sizeof *rec_msgs; i++)
        if (fmt == rec_msgs[i]) {
            for (int k = CFG_RECLOG + 3; k > CFG_RECLOG; k--) cfg_set(k, cfg_get(k - 1));
            cfg_set(CFG_RECLOG, (uint8_t)(i == 6 ? 70u + enc_step : i + 1u));
            break;
        }
    return fw_log(fmt, a1, a2, a3);
}

/* "Record log: 11 1 ..." (newest first), or 0 when empty */
char *rec_info(char *p)
{
    if (!cfg_get(CFG_RECLOG)) return 0;
    p = fmt_s(p, "Record log:");
    for (int k = CFG_RECLOG; k < CFG_RECLOG + 4 && cfg_get(k); k++) { *p++ = ' '; p = fmt_u(p, cfg_get(k)); }
    *p = 0;
    return p;
}
