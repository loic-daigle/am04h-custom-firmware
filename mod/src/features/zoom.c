/* Digital zoom in the live view: UP zooms in, DOWN zooms out (short presses; hold DOWN still
 * freezes). Levels 1x, 1.9x, 2.5x, 3x, 4x.
 *
 * The live picture comes from the preview scaler job that the display task sets up in 0x88C1
 * (on message 0x65000000, "switch to preview", with the preview mode byte [0x16A5B1]): reset the
 * channel (0x54A20), input size, steps 0x54ABD(ch, x step, 1024, y step, 600), starts
 * 0x54AF9 / 0x54B15 (always 0), addresses; then every frame only the addresses change and the
 * job is started again. The device showed that steps written into the running job are not
 * used (the scaler takes them at its set-up), so the zoom is applied in that set-up: we hook its
 * step call (0x8A02 / 0x8B16) and its two start calls (0x8A24 / 0x8A2C, 0x8B24 / 0x8B2C), and
 * on a change of level we ask the display task to set the preview up again, exactly as the
 * firmware does when it returns to the live view. Photos and videos have their own jobs and are
 * never zoomed. Not while recording (no set-up then). Setting CFG_ZOOM: 0 on, 1 off. */
#include "mod.h"

#define APP_STATE  (*(volatile uint16_t *)0x1941c0)
#define RECORDING  (*(volatile uint8_t *)0x16a3a8)
#define PV_MODE    (*(volatile uint8_t *)0x16a5b1)          /* preview mode byte of the app */
#define fw_steps   ((uint32_t (*)(uint32_t, uint32_t, uint32_t, uint32_t, uint32_t))0x54abd)
#define fw_sx      ((uint32_t (*)(uint32_t, uint32_t))0x54af9)
#define fw_sy      ((uint32_t (*)(uint32_t, uint32_t))0x54b15)
#define fw_display ((void (*)(uint32_t, uint32_t))0x8c89)   /* post to the display task */

#define ZOOM_SUSPENDED 1
static const uint16_t levels[] = {1000, 1875, 2500, 3000, 4000};
#define NLEV ((int)(sizeof levels / sizeof levels[0]))
static volatile int level;                    /* index in levels */
static uint32_t shown_until;
static volatile uint32_t set_level = 1000;    /* level the last preview set-up used */
static volatile int pending;                  /* starts to give in this set-up */
static volatile uint32_t p_sx, p_sy;

int zoom_x1000(void) { return levels[level]; }

static uint32_t wanted(void)
{
    uint16_t st = APP_STATE;
    if (cfg_get(CFG_ZOOM) == 1 || RECORDING || (st != ST_VIDEO && st != ST_PHOTO)) return 1000;
    return levels[level];
}

/* the preview set-up's step call */
uint32_t hk_ps_steps(uint32_t ch, uint32_t fx, uint32_t out_w, uint32_t fy, uint32_t out_h)
{
    uint32_t z = wanted();
    pending = 0;
    set_level = z;
    if (z == 1000 || !fx || !fy) return fw_steps(ch, fx, out_w, fy, out_h);
    uint32_t zx = fx * 1000 / z, zy = fy * 1000 / z;           /* steps < 0x40000: fits */
    /* keep the centre of what 1x shows: move the start by half of what the window shrinks */
    p_sx = (fx * out_w - zx * out_w) / 2 >> 16;
    p_sy = (fy * out_h - zy * out_h) / 2 >> 16;
    pending = 1;
    return fw_steps(ch, zx, out_w, zy, out_h);
}

/* its start calls (the firmware passes 0) */
uint32_t hk_ps_sx(uint32_t ch, uint32_t x) { return fw_sx(ch, pending ? x + p_sx : x); }
uint32_t hk_ps_sy(uint32_t ch, uint32_t y)
{
    uint32_t v = pending ? y + p_sy : y;
    pending = 0;
    return fw_sy(ch, v);
}

/* the zoom wanted differs from the one the preview was set up with: set it up again */
static void resetup(void)
{
    if (wanted() != set_level && !RECORDING) fw_display(0x65000000u, PV_MODE);
}

/* key action (features/keymap.c: short UP / DOWN in the live view): arg +1 in, -1 out */
int zoom_step(int arg)
{
    /* SUSPENDED: re-running the preview set-up while the preview runs froze the device (v1.0
     * test, 2026-12-11). Until the safe way is found, UP / DOWN keep their stock actions. */
    if (ZOOM_SUSPENDED || cfg_get(CFG_ZOOM) == 1 || RECORDING) return 0;
    int l = level + arg;
    level = l < 0 ? 0 : l >= NLEV ? NLEV - 1 : l;
    shown_until = sys_ticks() + 1500;
    resetup();
    return 1;
}

static void frame(uint16_t *fb, int state)
{
    int live = state == ST_VIDEO || state == ST_PHOTO;
    if (cfg_get(CFG_ZOOM) == 1) level = 0;
    if (!live) return;
    /* setting turned Off, recording stopped...: bring the preview to the level wanted */
    static uint32_t last_t;
    if (!ZOOM_SUSPENDED && wanted() != set_level && sys_ticks() - last_t > 1000) { last_t = sys_ticks(); resetup(); }
    /* level: always while zoomed (small), bigger for 1.5 s after a change */
    int z = levels[level];
    if ((z == 1000 && (int32_t)(shown_until - sys_ticks()) <= 0) || !font_ok()) return;
    char s[80], *q = fmt_u(s, (uint32_t)z / 1000);
    *q++ = '.';
    q = fmt_u(q, (uint32_t)(z % 1000 + 50) / 100 % 10);
    *q++ = 'x';
    *q = 0;
    int asc = font_ascent(), h = asc * 2, w = g_text_width(s) + asc * 2;
    int x = (FB_W - w) / 2, y = 66;
    g_rrect(fb, x, y, w, h, h / 2, C_BG, 11);
    g_text(fb, s, x + asc, y + h / 2 + asc * 36 / 100, C_TEXT, 16);
}

const feature_t feat_zoom = { "zoom", 0, frame, 0 };
