/* Digital zoom in the live view: UP zooms in, DOWN zooms out (short presses; hold DOWN still
 * freezes). Levels 1x, 1.9x, 2.5x: real sensor zoom, through the preview scaler.
 *
 * How (each point found on the device, 2026-12-11 / 12):
 *  - The live picture is a 1024x600 job on scaler channel 0, set up once per mode by the display
 *    task (0x88C1: steps through 0x54ABD, callback through 0x54FC5), then run continuously; its
 *    interrupt (0x8569) only swaps the frame buffers. Steps written into the running job are
 *    ignored, and re-running the set-up (message 0x65000000) mid-stream froze the device.
 *  - So the change is made at a frame boundary, inside the scaler's own interrupt: stop, reset,
 *    write the registers back with the new steps / starts, run. The reset is what the firmware
 *    itself always does (0x54F3C); without it the scaler sometimes restarted partway into a
 *    frame and froze on black lines. With it: about 100 zooms in and out, no problem.
 *  - The scaler enlarges at most 2x per axis (4x, x step 0.47, froze it; 3x, y step 0.439,
 *    lagged and broke): levels stop at 2.5x and no step goes below 0.5.
 *  - The window must stay inside the sensor picture after every single write (zooming out
 *    with the steps written first froze it).
 *  - The horizontal downscale filter (+0x34) follows the firmware's rule: on only for an x step
 *    above 1.0.
 * Safety: before the first zoom ever, the setting is saved to flash as "hung", then marked
 * "works" once frames keep coming, so a hard hang and restart never repeats. After every
 * change (1x included) the key task watches the scaler's interrupts; if they stop, it puts the
 * firmware's values back, restarts the channel, and zoom is then shown as not available.
 * Photos and videos use other jobs: never touched. Not while recording. CFG_ZOOM: 0 on, 1 off. */
#include "mod.h"

#ifdef USB_PROBE
/* the USB diagnostics build has no room for zoom: the hooks pass straight through */
#define fw_steps ((uint32_t (*)(uint32_t, uint32_t, uint32_t, uint32_t, uint32_t))0x54abd)
#define fw_setcb ((uint32_t (*)(uint32_t, uint32_t))0x54fc5)
uint32_t hk_ps_steps(uint32_t ch, uint32_t fx, uint32_t ow, uint32_t fy, uint32_t oh) { return fw_steps(ch, fx, ow, fy, oh); }
uint32_t hk_ps_cb(uint32_t ch, uint32_t fn) { return fw_setcb(ch, fn); }
int zoom_x1000(void) { return 1000; }
int zoom_step(int arg) { (void)arg; return 0; }
void zoom_watchdog(void) {}
const feature_t feat_zoom = { "zoom", 0, 0, 0 };
#else

#define APP_STATE  (*(volatile uint16_t *)0x1941c0)
#define RECORDING  (*(volatile uint8_t *)0x16a3a8)
#define fw_steps   ((uint32_t (*)(uint32_t, uint32_t, uint32_t, uint32_t, uint32_t))0x54abd)
#define fw_setcb   ((uint32_t (*)(uint32_t, uint32_t))0x54fc5)
#define fw_cfg_save ((uint32_t (*)(uint32_t, uint32_t, uint32_t, uint32_t))0x12875)  /* config to flash */
#define SCR(ch)    ((volatile uint32_t *)((ch) ? 0xd1400000u : 0xd1300000u))

static const uint16_t levels[] = {1000, 1875, 2500};
#define MIN_STEP 0x8000u                      /* 0.5: at most 2x enlargement (2.5x here: y 0.527) */
#define NLEV ((int)(sizeof levels / sizeof levels[0]))
static volatile int level;                    /* index in levels */
static uint32_t shown_until;

/* CFG_ZWAY: 0 never zoomed, 2 works, 3 hung (not available). (4 and 1 were the earlier method,
 * without the reset: 4 counts as hung.) */
enum { ZW_NEW = 0, ZW_WORKS = 2, ZW_HUNG = 3 };
int way_ok(void);
int zoom_x1000(void) { return way_ok() ? levels[level] : 1000; }

/* ------------------------------------------------------------------ the preview job */
static volatile uint32_t job_ch = 0xff, b_fx, b_fy, b_ow, b_oh;
static volatile uint32_t b_34;                 /* the firmware's filter setting (+0x34) at 1x */
typedef void (*isr_t)(uint32_t);
static isr_t orig_cb[2];
static volatile uint32_t cur_z = 1000;        /* level the scaler runs */
static volatile uint32_t req_z = 1000;        /* level to put in at the next frame boundary */
static volatile uint32_t applied_t, applied_isr, isr_count;  /* applied_t != 0: watching */
static uint32_t seen_isr, seen_t;             /* watchdog: last interrupt count it saw, and when */

static int preview_size(uint32_t w, uint32_t h) { return w == FB_W && (h == FB_H || h == 608); }

/* the set-up's step call (0x8A02 / 0x8B16): only learn the job, change nothing */
uint32_t hk_ps_steps(uint32_t ch, uint32_t fx, uint32_t out_w, uint32_t fy, uint32_t out_h)
{
    if (cfg_get(CFG_ZOOM) != 1 && preview_size(out_w, out_h) && fx && fy && ch < 2) {
        job_ch = ch; b_fx = fx; b_fy = fy; b_ow = out_w; b_oh = out_h;
        cur_z = req_z = 1000;                    /* the firmware's own values */
    }
    return fw_steps(ch, fx, out_w, fy, out_h);
}

static void stop_reset(volatile uint32_t *r)                   /* as 0x54F3C, registers kept */
{
    uint32_t keep[0x78 / 4], ie = r[0x80 / 4];
    for (int i = 1; i < 0x78 / 4; i++) keep[i] = r[i];
    uint32_t c = r[0] & ~1u;
    r[0] = c;                                    /* stop */
    r[0] = c | 4;                                /* reset */
    r[0] = c;
    for (int i = 1; i < 0x78 / 4; i++) r[i] = keep[i];
    r[0x80 / 4] = ie;
}

static void apply(uint32_t z)
{
    volatile uint32_t *r = SCR(job_ch);
    uint32_t zx = b_fx * 1000 / z, zy = b_fy * 1000 / z;       /* steps < 0x40000: fits */
    if (zx < MIN_STEP || zy < MIN_STEP) return;                /* beyond what the scaler can do */
    uint32_t sx = (b_fx * b_ow - zx * b_ow) / 2 & ~0xffffu;    /* keep the 1x centre */
    uint32_t sy = (b_fy * b_oh - zy * b_oh) / 2 & ~0xffffu;
    stop_reset(r);
    /* inside the picture after every write: zooming out, the start first; in, the steps first */
    if (zx > r[0x10 / 4]) { r[0x18 / 4] = sx; r[0x10 / 4] = zx; }
    else                  { r[0x10 / 4] = zx; r[0x18 / 4] = sx; }
    if (zy > r[0x14 / 4]) { r[0x1c / 4] = sy; r[0x14 / 4] = zy; }
    else                  { r[0x14 / 4] = zy; r[0x1c / 4] = sy; }
    r[0x34 / 4] = zx > 0x10000 ? b_34 : 0;      /* downscale filter: the firmware's rule (0x5500C) */
    r[0] |= 1;                                   /* run */
}

/* the scaler's interrupt: the firmware's handler first, then our change at this boundary.
 * The dispatcher 0x548E9(ch) calls the callback with the status flags only (r0); r1 holds
 * nothing useful, so there is one entry per channel. (The first version read the channel from
 * r1: the firmware's handler was never called and the device stayed on the boot logo.) */
static void boundary(uint32_t ch)
{
    isr_count++;
    if (ch == job_ch && req_z != cur_z) {
        if (cur_z == 1000) b_34 = SCR(ch)[0x34 / 4];   /* still the firmware's own values */
        apply(req_z);
        cur_z = req_z;
        applied_isr = isr_count;
        applied_t = sys_ticks() | 1;
    }
}
static void ps_isr0(uint32_t st) { if (orig_cb[0]) orig_cb[0](st); boundary(0); }
static void ps_isr1(uint32_t st) { if (orig_cb[1]) orig_cb[1](st); boundary(1); }

/* the set-up's callback registration (0x8A70 / 0x8B60): put ours in front */
uint32_t hk_ps_cb(uint32_t ch, uint32_t fn)
{
    if (cfg_get(CFG_ZOOM) == 1) return fw_setcb(ch, fn);   /* zoom off: the stock scaler path, untouched */
    if (ch == 0) { orig_cb[0] = (isr_t)fn; return fw_setcb(0, fn ? (uint32_t)ps_isr0 : 0); }
    if (ch == 1) { orig_cb[1] = (isr_t)fn; return fw_setcb(1, fn ? (uint32_t)ps_isr1 : 0); }
    return fw_setcb(ch, fn);
}

static volatile uint8_t trying;               /* first zoom ever, not yet proven */

/* key task, every scan: after every change (back to 1x too: the device froze there with
 * black lines), if the scaler's interrupts stop, put the firmware's values back */
void zoom_watchdog(void)
{
    if (!applied_t || job_ch > 1) return;
    uint32_t now = sys_ticks(), n = isr_count;
    if (n != seen_isr || seen_t == 0) {
        seen_isr = n; seen_t = now | 1;
        if (n - applied_isr > 30) applied_t = seen_t = 0;    /* frames kept coming: done */
        return;
    }
    if (now - seen_t > 600) {
        volatile uint32_t *r = SCR(job_ch);
        stop_reset(r);
        r[0x10 / 4] = b_fx; r[0x14 / 4] = b_fy; r[0x18 / 4] = 0; r[0x1c / 4] = 0;
        r[0x34 / 4] = b_34;
        r[0] |= 1;
        level = 0;
        cur_z = req_z = 1000;
        applied_t = seen_t = 0;
        cfg_set(CFG_ZWAY, ZW_HUNG);
        trying = 0;
    }
}

/* ------------------------------------------------------------------ is it working? */
int way_ok(void) { uint8_t w = cfg_get(CFG_ZWAY); return w != ZW_HUNG && w != 4; }

static uint32_t wanted(void)
{
    uint16_t st = APP_STATE;
    if (cfg_get(CFG_ZOOM) == 1 || (st != ST_VIDEO && st != ST_PHOTO)) return 1000;
    return levels[level];
}

/* ------------------------------------------------------------------ keys and drawing */
/* key action (features/keymap.c: short UP / DOWN in the live view): arg +1 in, -1 out */
int zoom_step(int arg)
{
    if (cfg_get(CFG_ZOOM) == 1 || RECORDING || !way_ok() || job_ch > 1) return 0;
    int l = level + arg;
    level = l < 0 ? 0 : l >= NLEV ? NLEV - 1 : l;
    shown_until = sys_ticks() + 1500;
    return 1;
}

static void frame(uint16_t *fb, int state)
{
    int live = state == ST_VIDEO || state == ST_PHOTO;
    if (cfg_get(CFG_ZOOM) == 1) level = 0;
    uint32_t want = wanted();
    if (job_ch <= 1 && !RECORDING && way_ok() && want != req_z) {
        if (want != 1000 && cfg_get(CFG_ZWAY) == ZW_NEW && !trying) {
            cfg_set(CFG_ZWAY, ZW_HUNG);          /* saved as "hung" first: a hard hang + restart */
            fw_cfg_save(0, 0, 0, 0);             /* does not try again */
            trying = 1;
        }
        req_z = want;
    }
    if (trying && cur_z != 1000 && isr_count - applied_isr > 30) {   /* frames keep coming */
        cfg_set(CFG_ZWAY, ZW_WORKS);
        trying = 0;
    }
    if (!live) return;
    /* level: always while zoomed (small), bigger for 1.5 s after a change */
    int z = levels[level];
    if ((z == 1000 && (int32_t)(shown_until - sys_ticks()) <= 0) || !font_ok()) return;
    char s[32], *q;
    if (!way_ok()) q = fmt_s(s, "Zoom not available");
    else {
        q = fmt_u(s, (uint32_t)z / 1000);
        *q++ = '.';
        q = fmt_u(q, (uint32_t)(z % 1000 + 50) / 100 % 10);
        *q++ = 'x';
    }
    *q = 0;
    int asc = font_ascent(), h = asc * 2, wd = g_text_width(s) + asc * 2;
    int x = (FB_W - wd) / 2, y = 66;
    g_rrect(fb, x, y, wd, h, h / 2, C_BG, 11);
    g_text(fb, s, x + asc, y + h / 2 + asc * 36 / 100, C_TEXT, 16);
}

const feature_t feat_zoom = { "zoom", 0, frame, 0 };
#endif
