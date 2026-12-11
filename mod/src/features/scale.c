/* Scale bar, measuring calipers and their calibration, on the live view.
 *
 * The microscope has no zoom in its firmware: the picture's magnification only changes with the
 * height of the lens and the focus. So the scale comes from a calibration: Tools > Calibrate
 * scale > 1/2/5/10 mm, then in the live view put a ruler under the lens, move the two lines onto
 * two marks that far apart (UP/DOWN, faster when pressed quickly), OK saves, MODE cancels.
 * It stays right as long as the height and focus stay the same.
 *
 * Setting CFG_SCALE: 0 scale bar (bottom centre, a round length that fits), 1 off,
 * 2 measure: two calipers around the centre, UP/DOWN move them, the distance is shown.
 * Display only: not burned into photos or videos. Hold DOWN still freezes in every mode. */
#include "mod.h"

/* calibration, stored for zoom 1x: screen pixels per mm x16 */
#define PXMM16_1X ((uint32_t)cfg_get(CFG_PXMM_LO) | (uint32_t)cfg_get(CFG_PXMM_HI) << 8)
/* at the current digital zoom (zoom.c) */
#define PXMM16 (PXMM16_1X * (uint32_t)zoom_x1000() / 1000)
#define MIN_GAP 8
#define MAX_GAP (FB_W - 40)

static const uint8_t refs[] = {1, 2, 5, 10};
static volatile int cal;            /* 1: calibrating (requested from the menu) */
static volatile int gap = 200;      /* calibration / measure distance in screen pixels */
static int cal_ref = 1;
static uint32_t last_t;
static int speed;

void scale_calibrate(int r)
{
    cal_ref = refs[(unsigned)r < 4 ? r : 0];
    uint32_t p = PXMM16;
    gap = p ? (int)(p * (uint32_t)cal_ref / 16) : 200;
    if (gap < MIN_GAP || gap > MAX_GAP) gap = 200;
    speed = 0;
    cal = 1;
}

/* UP/DOWN step: 1 px (calibration) or 2 px (measuring), doubling while pressed quickly */
static void step(int dir)
{
    uint32_t now = sys_ticks();
    speed = now - last_t < 450 ? (speed < 4 ? speed + 1 : 4) : 0;
    last_t = now;
    int g = gap + dir * ((cal ? 1 : 2) << speed);
    gap = g < MIN_GAP ? MIN_GAP : g > MAX_GAP ? MAX_GAP : g;
}

static int key(int k, int ev, int dur)
{
    (void)ev;
    if (!sys_live()) return 0;
    int measuring = !cal && cfg_get(CFG_SCALE) == 2;
    if (!cal && !measuring) return 0;
    if (k == KEY_DOWN && dur >= HOLD) return 0;            /* hold DOWN: freeze, as always */
    if (k == KEY_UP || k == KEY_DOWN) {
        if (dur < HOLD) step(k == KEY_UP ? 1 : -1);
        return 1;
    }
    if (!cal || dur >= HOLD) return 0;
    if (k == KEY_OK) {                                    /* save */
        uint32_t p = (uint32_t)gap * 16 * 1000 / ((uint32_t)cal_ref * (uint32_t)zoom_x1000());  /* back to 1x */
        cfg_set(CFG_PXMM_LO, (uint8_t)p);
        cfg_set(CFG_PXMM_HI, (uint8_t)(p >> 8));
        cal = 0;
        return 1;
    }
    if (k == KEY_MENU) { cal = 0; return 1; }             /* cancel */
    return 0;
}

/* "12.34 mm" from a length in µm */
static char *fmt_mm(char *p, uint32_t um)
{
    if (um >= 10000) { p = fmt_u(p, (um + 50) / 1000); *p++ = '.'; p = fmt_u(p, (um + 50) / 100 % 10); }
    else {
        p = fmt_u(p, um / 1000); *p++ = '.';
        uint32_t f = (um % 1000 + 5) / 10;
        if (f >= 100) f = 99;
        *p++ = (char)('0' + f / 10); *p++ = (char)('0' + f % 10);
    }
    return fmt_s(p, " mm");
}

static void label(uint16_t *fb, const char *s, int cx, int y, int accent)
{
    int asc = font_ascent(), h = asc * 2, w = g_text_width(s) + asc * 2;
    int x = cx - w / 2;
    if (x < 8) x = 8;
    if (x + w > FB_W - 8) x = FB_W - 8 - w;
    g_rrect(fb, x, y, w, h, h / 2, accent ? C_ACCENT : C_BG, accent ? 15 : 11);
    g_text(fb, s, x + asc, y + h / 2 + asc * 36 / 100, accent ? C_SELTXT : C_TEXT, 16);
}

/* two vertical lines gap px apart around the centre, with end ticks and a joining line */
static void calipers(uint16_t *fb, int g, uint16_t c)
{
    int x0 = FB_W / 2 - g / 2, x1 = x0 + g, y0 = FB_H / 2 - 150, y1 = FB_H / 2 + 150;
    for (int pass = 0; pass < 2; pass++) {
        int t = pass ? 24 : 64, a = pass ? 16 : A_HALO;
        uint16_t col = pass ? c : C_HALO;
        g_vline16(fb, x0 * 16 + 8, y0, y1, t, col, a);
        g_vline16(fb, x1 * 16 + 8, y0, y1, t, col, a);
        g_hline16(fb, x0, x1, y0 * 16 + 8, t, col, pass ? 10 : A_HALO);
    }
}

static void bar(uint16_t *fb, uint32_t p16)
{
    /* the longest round length (µm) whose bar fits in 240 px */
    static const uint32_t nice[] = {10, 20, 50, 100, 200, 500, 1000, 2000, 5000, 10000, 20000, 50000};
    uint32_t um = 0, px = 0;
    for (unsigned i = 0; i < sizeof nice / sizeof nice[0]; i++) {
        uint32_t w = p16 * nice[i] / 16000;
        if (w > 240) break;
        um = nice[i], px = w;
    }
    if (px < 24) return;
    int x0 = FB_W / 2 - (int)px / 2, x1 = x0 + (int)px, y = FB_H - 26;
    g_rrect(fb, x0 - 6, y - 6, (int)px + 12, 12, 6, C_HALO, 7);
    g_fill(fb, x0, y - 2, (int)px, 4, C_LINE, 16);
    g_fill(fb, x0, y - 8, 3, 12, C_LINE, 16);
    g_fill(fb, x1 - 3, y - 8, 3, 12, C_LINE, 16);
    char s[16], *q = s;
    if (um < 1000) { q = fmt_u(q, um); fmt_s(q, " um"); }
    else { q = fmt_u(q, um / 1000); fmt_s(q, " mm"); }
    label(fb, s, FB_W / 2, y - 14 - font_ascent() * 2, 0);
}

static void frame(uint16_t *fb, int state)
{
    if (state != ST_VIDEO && state != ST_PHOTO) { if (!state) cal = 0; return; }
    if (!font_ok() || ((volatile uint8_t *)0x169D48)[0x28] == 3) return;   /* message card up */
    char s[48], *q = s;
    if (cal) {
        sys_keep_awake();                        /* lining up a ruler: stay on */
        calipers(fb, gap, C_ACCENT);
        q = fmt_s(q, "Lines on ");
        q = fmt_u(q, (uint32_t)cal_ref);
        fmt_s(q, " mm of a ruler");
        label(fb, s, FB_W / 2, 70, 1);
        label(fb, "UP / DOWN move    OK save    MODE cancel", FB_W / 2, FB_H - 70, 0);
        return;
    }
    int m = cfg_get(CFG_SCALE);
    uint32_t p16 = PXMM16;
    if (m == 0 && p16) bar(fb, p16);
    if (m == 2) {
        calipers(fb, gap, C_LINE);
        if (p16) fmt_mm(q, (uint32_t)gap * 16000 / p16);
        else { q = fmt_u(q, (uint32_t)gap); fmt_s(q, " px - calibrate in Tools"); }
        label(fb, s, FB_W / 2, FB_H / 2 - 150 - 12 - font_ascent() * 2, 0);
    }
}

const feature_t feat_scale = { "scale", 0, frame, key };
