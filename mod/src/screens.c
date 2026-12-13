/* Stock screens outside the menus, redrawn in our style:
 *   - playback: the file name (0x16119, text at 0x1615E) and the file date/time (stamp mode 3)
 *   - the firmware update screen (0x129E1)
 * Each hook falls back to the stock call when our font is not available. */
#include "features/mod.h"
#include "fwui.h"


/* ------------------------------------------------------------------ playback file name
 * 0x16119(1, frame) writes the name of the file being shown ([0x194228]) into the decoded frame
 * at (130,10) in white, after every decode. We put it on a dark pill next to the mode and lock
 * icons instead (top-left row, y centred on them). Setting "Status icons": stock / hidden too. */
int hk_pb_name(uint16_t *fb, fw_text2_t *d, uint32_t mode)
{
    int m = cfg_get(CFG_OSD);
    if (m == 1 || !font_ok() || !d->str) return fw_text2(fb, d, mode);   /* LCD (130,10) and HDMI (180,20) */
    if (m == 2) return 0;
    int asc = font_ascent(), h = asc * 2;
    int w = g_text_width(d->str) + asc * 2;
    int x = 196, y = 39 - h / 2;                   /* icons: mode 30..78, lock 138..186, centre y 39 */
    g_rrect(fb, x, y, w, h, h / 2, C_BG, 11);
    g_text(fb, d->str, x + asc, y + h / 2 + asc * 36 / 100, C_TEXT, 16);
    return 0;
}

/* ------------------------------------------------------------------ boot screen
 * 0x1C5E9 decodes POWER_ON_LOGO.JPG (640x480, stretched to the panel) into a frame and posts it
 * (0x8C88 at 0x1C74A). We draw our own screen into that frame first: the same artwork at the
 * panel's native 1024x600 (asset 'BOOT', tools/boot_screen.py) and the firmware version.
 * Without our assets the JPEG stays. */
#ifndef MOD_VERSION
#define MOD_VERSION "dev"
#endif
#define KEY_BOOT 0x544F4F42u
int hk_boot_post(uint32_t msg, void *buf)
{
    const uint8_t *d;
    const pent_t *e;
    if (buf && font_ok() && (e = asset_t(KEY_BOOT, T_ICONC, &d)) != 0) {
        uint16_t *fb = (uint16_t *)buf;
        g_fill(fb, 0, 0, FB_W, FB_H, C_BLACK, 16);
        g_iconc(fb, e, d, (FB_W - e->w) / 2, e->extra, 16);
        asset_drop(KEY_BOOT);                       /* drawn: give its 316 KB back to the heap */
        const char *v = "Custom firmware " MOD_VERSION;
        g_text(fb, v, (FB_W - g_text_width(v)) / 2, FB_H - 34, RGB(110, 114, 124), 16);
    }
    return ((int (*)(uint32_t, void *))0x8c89)(msg, buf);
}

/* Power off (0x14355) decodes POWER_OFF_LOGO.JPG into a frame and posts it for 1 s (0x8C88 at
 * 0x14466; 0x2000000 on the screen, 0xB000000 on HDMI). Ours: the boot artwork, dimmed, and
 * "Powering off". */
int hk_off_post(uint32_t msg, void *buf)
{
    const uint8_t *d;
    const pent_t *e;
    if (buf && font_ok() && (e = asset_t(KEY_BOOT, T_ICONC, &d)) != 0) {
        uint16_t *fb = (uint16_t *)buf;
        g_fill(fb, 0, 0, FB_W, FB_H, C_BLACK, 16);
        g_iconc(fb, e, d, (FB_W - e->w) / 2, e->extra, 7);
        const char *v = "Powering off";
        g_text(fb, v, (FB_W - g_text_width(v)) / 2, FB_H - 34, RGB(150, 154, 164), 16);
    }
    return ((int (*)(uint32_t, void *))0x8c89)(msg, buf);
}

/* ------------------------------------------------------------------ HDMI: playback "No File" / "No Card"
 * On HDMI, 0x167C5 paints a big blue panel into the frame (the LCD path clears it to black), shows
 * the message (ours: message card) and posts the frame (tail call at 0x168F8). We clear the frame
 * to black before posting, so HDMI looks like the LCD. HDMI frames are 1024 x 608. */
#define fw_post ((int (*)(uint32_t msg, void *buf))0x8c89)
void *memset(void *d, int c, uint32_t n);
int hk_hdmi_nofile_post(uint32_t msg, void *buf)
{
    if (buf && cfg_get(CFG_OSD) != 1) memset(buf, 0, 1024 * 608 * 2);
    return fw_post(msg, buf);
}

/* ------------------------------------------------------------------ firmware update screen
 * 0x129E1 clears a 1024x600 canvas to black and writes, with the stock font at x=10:
 *   start  "Upgrading firmware..." / "Do not power off now" / "00%"      (0x12AE6/0x12B00/0x12B16)
 *   during two digits from the number font, tens then units (0x15135 at 0x12C9A / 0x12CBA),
 *          after blacking out a 22-px box at (10,140)
 *   end    "Remove SD card and" / "restart now" / "100%", or "Upgrade fail" (canvas cleared again)
 * We draw a centred screen: title, hint, progress bar and percentage, on black (so the stock
 * clear of its digit box stays invisible).
 * Safety: the asset pack is read from flash once, then lives in RAM. The update rewrites that
 * flash area, so everything we need (font, corner cache) is loaded on the first, "Upgrading"
 * call, which happens before anything is erased. If that fails, every call stays stock. */
#define fw_digit ((int (*)(uint32_t ch, uint16_t *buf, void *desc, uint32_t mode, uint32_t a4))0x15135)
#define C_OK  RGB(52, 211, 153)
#define C_BAD RGB(255, 92, 108)

static int upg_ok = -1;          /* -1 not decided, 0 stock, 1 ours */
static int upg_tens;

static int streq(const char *a, const char *b)
{
    while (*a && *a == *b) a++, b++;
    return *a == *b;
}

static void centred(uint16_t *fb, const char *s, int base, uint16_t c)
{
    g_text(fb, s, (FB_W - g_text_width(s)) / 2, base, c, 16);
}

#define BAR_W 520
#define BAR_H 14
#define BAR_Y 330
static void upg_bar(uint16_t *fb, int pct, uint16_t c)
{
    int asc = font_ascent(), x = (FB_W - BAR_W) / 2;
    g_fill(fb, x - 4, BAR_Y - 4, BAR_W + 8, BAR_H + 8 + asc * 4, C_BLACK, 16);
    g_rrect(fb, x, BAR_Y, BAR_W, BAR_H, BAR_H / 2, C_TRACK, 16);
    int w = BAR_W * pct / 100;
    if (w > 0) g_rrect(fb, x, BAR_Y, w < BAR_H ? BAR_H : w, BAR_H, BAR_H / 2, c, 16);
    char s[8], *p = fmt_u(s, (uint32_t)pct);
    *p++ = '%'; *p = 0;
    centred(fb, s, BAR_Y + BAR_H + asc * 3, C_TEXT);
}

static void upg_screen(uint16_t *fb, const char *title, uint16_t tc, const char *hint, int pct, uint16_t bc)
{
    int asc = font_ascent();
    g_fill(fb, 0, 0, FB_W, FB_H, C_BLACK, 16);
    centred(fb, title, BAR_Y - asc * 6, tc);
    centred(fb, hint, BAR_Y - asc * 3, C_DIM);
    if (pct >= 0) upg_bar(fb, pct, bc);
}

int hk_upg_text(uint16_t *fb, fw_text2_t *d, uint32_t mode)
{
    const char *s = d->str;
    if (upg_ok < 0) upg_ok = s && streq(s, "Upgrading firmware...") && font_ok();
    if (!upg_ok || !s) return fw_text2(fb, d, mode);
    if (streq(s, "Upgrading firmware..."))
        upg_screen(fb, "Updating firmware", C_TEXT, "Do not turn off the microscope", 0, C_ACCENT);
    else if (streq(s, "Remove SD card and"))
        upg_screen(fb, "Update complete", C_OK, "Remove the SD card and restart", 100, C_OK);
    else if (streq(s, "Upgrade fail"))
        upg_screen(fb, "Update failed", C_BAD, "The SD card update did not finish", -1, 0);
    else if (!streq(s, "Do not power off now") && !streq(s, "00%") && !streq(s, "restart now") &&
             !streq(s, "100%"))
        return fw_text2(fb, d, mode);              /* anything unexpected: stock */
    return 0;
}

int hk_upg_tens(uint32_t ch, uint16_t *buf, void *desc, uint32_t mode, uint32_t a4)
{
    if (upg_ok != 1) return fw_digit(ch, buf, desc, mode, a4);
    upg_tens = (int)ch - '0';
    return 0;
}

int hk_upg_units(uint32_t ch, uint16_t *buf, void *desc, uint32_t mode, uint32_t a4)
{
    if (upg_ok != 1) return fw_digit(ch, buf, desc, mode, a4);
    int pct = upg_tens * 10 + (int)ch - '0';
    if (pct < 0) pct = 0;
    if (pct > 100) pct = 100;
    upg_bar(buf, pct, C_ACCENT);
    return 0;
}

/* Video mode start (0x17DEC): stock resets the white balance to auto when byte 0x3E is set
 * (0x17E12: 0x36878(1)), so the setting only worked for photos. We apply the chosen one. */
void hk_video_wb(uint32_t mode)
{
    (void)mode;
    ((void (*)(uint32_t))0x36af1)(*(volatile uint8_t *)(0x193b6c + 0x3e));
}
