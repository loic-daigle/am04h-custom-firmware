/* Digital zoom in the live view: UP zooms in, DOWN zooms out (short presses; hold DOWN still
 * freezes). Levels 1x, 1.9x, 2.5x, 3x, 4x.
 *
 * The sensor gives 1920x1080 and the preview scaler (registers 0xD1300000, set up by 0x88C1)
 * shrinks all of it to the 1024x600 screen. Zooming = asking the same scaler for the centre of
 * the sensor image only: smaller step factors and a start offset. Up to 1.9x every screen pixel is
 * a real sensor pixel (sharper than 1x, not just bigger); beyond, it is enlarged.
 *
 * Scaler registers (driver 0x54A99 / 0x54ABD / 0x54AF9 / 0x54B15):
 *   +0x10 x step, +0x14 y step (16.16 source pixels per output pixel),
 *   +0x08 output width - 1 (low 13 bits), +0x0C output height - 1,
 *   +0x18 x start, +0x1C y start (16.16), +0x20 input width - 1, +0x24 input height - 1.
 * Whatever the firmware last wrote (mode start) is the 1x base; we only change steps and starts.
 * Only the screen (and HDMI, which copies it) is zoomed: photos and videos keep the full frame.
 * Setting CFG_ZOOM: 0 on (UP/DOWN zoom), 1 off. */
#include "mod.h"

#define SC(off) (*(volatile uint32_t *)(0xd1300000u + (off)))

static const uint16_t levels[] = {1000, 1875, 2500, 3000, 4000};
#define NLEV ((int)(sizeof levels / sizeof levels[0]))
static volatile int level;                    /* index in levels */
static uint32_t base_fx, base_fy, base_sx, base_sy;
static uint32_t ours_fx, ours_fy, ours_sx, ours_sy;
static int have_base, applied;
static uint32_t shown_until;

int zoom_x1000(void) { return levels[level]; }

/* the firmware set the scaler up again (mode start, resolution change): new 1x base */
static void take_base(void)
{
    if (applied && SC(0x10) == ours_fx && SC(0x14) == ours_fy && SC(0x18) == ours_sx && SC(0x1c) == ours_sy) return;
    base_fx = SC(0x10); base_fy = SC(0x14); base_sx = SC(0x18); base_sy = SC(0x1c);
    have_base = base_fx && base_fy;
    applied = 0;
}

static void apply(void)
{
    if (!have_base) return;
    int z = levels[level];
    if (z == 1000) {
        if (applied) { SC(0x10) = base_fx; SC(0x14) = base_fy; SC(0x18) = base_sx; SC(0x1c) = base_sy; }
        applied = 0;
        return;
    }
    uint32_t in_w = (SC(0x20) & 0x1fff) + 1, in_h = (SC(0x24) & 0x1fff) + 1;
    uint32_t out_w = (SC(0x08) & 0x1fff) + 1, out_h = (SC(0x0c) & 0x1fff) + 1;
    /* all fits 32 bits: steps <= ~0x1E000, sizes <= 2048 */
    uint32_t fx = base_fx * 1000 / (uint32_t)z, fy = base_fy * 1000 / (uint32_t)z;
    uint32_t span_x = fx * out_w, span_y = fy * out_h;                      /* 16.16 */
    uint32_t full_x = in_w << 16, full_y = in_h << 16;
    uint32_t sx = span_x < full_x ? ((full_x - span_x) / 2) & ~0xffffu : 0;
    uint32_t sy = span_y < full_y ? ((full_y - span_y) / 2) & ~0xffffu : 0;
    if (SC(0x10) != fx) SC(0x10) = fx;
    if (SC(0x14) != fy) SC(0x14) = fy;
    if (SC(0x18) != sx) SC(0x18) = sx;
    if (SC(0x1c) != sy) SC(0x1c) = sy;
    ours_fx = fx; ours_fy = fy; ours_sx = sx; ours_sy = sy;
    applied = 1;
}

static int key(int k, int ev, int dur)
{
    (void)ev;
    if (!sys_live() || cfg_get(CFG_ZOOM) == 1 || dur >= HOLD) return 0;   /* hold DOWN: freeze */
    if (k != KEY_UP && k != KEY_DOWN) return 0;
    int l = level + (k == KEY_UP ? 1 : -1);
    level = l < 0 ? 0 : l >= NLEV ? NLEV - 1 : l;
    shown_until = sys_ticks() + 1500;
    return 1;
}

static void frame(uint16_t *fb, int state)
{
    int live = state == ST_VIDEO || state == ST_PHOTO;
    take_base();
    if (!live || cfg_get(CFG_ZOOM) == 1) {        /* playback, menus elsewhere: the 1x picture */
        if (applied) { int keep = level; level = 0; apply(); level = keep; }
        if (cfg_get(CFG_ZOOM) == 1) level = 0;
        return;
    }
    apply();
    /* level: always while zoomed (small), bigger for 1.5 s after a change */
    int z = levels[level];
    if ((z == 1000 && (int32_t)(shown_until - sys_ticks()) <= 0) || !font_ok()) return;
    char s[12], *q = fmt_u(s, (uint32_t)z / 1000);
    *q++ = '.';
    q = fmt_u(q, (uint32_t)(z % 1000 + 50) / 100 % 10);
    *q++ = 'x'; *q = 0;
    int asc = font_ascent(), h = asc * 2, w = g_text_width(s) + asc * 2;
    int x = (FB_W - w) / 2, y = 66;
    g_rrect(fb, x, y, w, h, h / 2, C_BG, 11);
    g_text(fb, s, x + asc, y + h / 2 + asc * 36 / 100, C_TEXT, 16);
}

const feature_t feat_zoom = { "zoom", 0, frame, key };
