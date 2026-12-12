/* Digital zoom in the live view: UP zooms in, DOWN zooms out (short presses; hold DOWN still
 * freezes). Levels 1x, 1.9x, 2.5x. Real sensor zoom, through the preview scaler.
 *
 * What the device showed (2026-12-11):
 *  - The live picture is a 1024x600 job on scaler channel 0, set up once per mode by the display
 *    task (0x88C1: steps through 0x54ABD, callback through 0x54FC5). The scaler then runs it
 *    continuously; its interrupt (0x8569, "PS") only swaps the frame buffers.
 *  - Steps written into the running job are ignored.
 *  - Re-running the whole set-up (message 0x65000000) while the preview runs froze the device.
 * So the new steps are put in at a frame boundary, from inside the scaler's own interrupt:
 *   A: clear the run bit (+0x00 bit 0), write steps / starts, set it again (zoomed on the
 *      device, 2026-12-11, but after a few zooms left black lines, even back at 1x);
 *   B: the same with a reset pulse (bit 2) in between and every register written back, as
 *      the firmware itself always does (0x54F3C stop = run off + reset).
 * B is used. Safety: before the first change the setting is saved to flash as "B hung", and
 * set to "B works" once frames keep coming; if frames stop after a change, the key task puts
 * the firmware's values back and starts the channel, and A is used from then on (A hanging too:
 * "Zoom not available"). So a hard hang + restart never repeats the same way. (An automatic check
 * comparing the picture before / after gave false "no" on the device and was removed.)
 * Photos and videos use other jobs: never touched. Not while recording. CFG_ZOOM: 0 on, 1 off. */
#include "mod.h"

#define APP_STATE  (*(volatile uint16_t *)0x1941c0)
#define RECORDING  (*(volatile uint8_t *)0x16a3a8)
#define fw_steps   ((uint32_t (*)(uint32_t, uint32_t, uint32_t, uint32_t, uint32_t))0x54abd)
#define fw_setcb   ((uint32_t (*)(uint32_t, uint32_t))0x54fc5)
#define fw_cfg_save ((uint32_t (*)(uint32_t, uint32_t, uint32_t, uint32_t))0x12875)  /* config to flash */
#define SCR(ch)    ((volatile uint32_t *)((ch) ? 0xd1400000u : 0xd1300000u))

/* The scaler can enlarge at most 2x (step 0.5) on either axis (device, 2026-12-11):
 *  - 4x: x step 0.47 froze it;
 *  - 3x: y step 0.439 lagged a lot, and zooming back out from it broke the picture;
 *  - 1.9x and 2.5x (smallest step: y 0.527) worked, in and out.
 * So levels stop at 2.5x, and no step is ever set below 0.5 on either axis. */
static const uint16_t levels[] = {1000, 1875, 2500};
#define MIN_STEP   0x8000u                    /* x: 0.5 */
#define MIN_STEP_Y 0x8000u                    /* y: 0.5 (2.5x on this unit = 0.527) */
#define NLEV ((int)(sizeof levels / sizeof levels[0]))
static volatile int level;                    /* index in levels */
static uint32_t shown_until;

int way_ok(void);
int zoom_x1000(void) { return way_ok() ? levels[level] : 1000; }

/* ------------------------------------------------------------------ the preview job */
static volatile uint32_t job_ch = 0xff, b_fx, b_fy, b_ow, b_oh;
static volatile uint32_t b_34;                 /* the firmware's filter setting (+0x34) at 1x */
typedef void (*isr_t)(uint32_t);
static isr_t orig_cb[2];
static volatile uint32_t cur_z = 1000;        /* level the scaler runs */
static volatile uint32_t req_z = 1000;        /* level to put in at the next frame boundary */
static volatile uint8_t req_way;              /* 1 A, 2 B */
static volatile uint32_t applied_t, applied_isr, isr_count;  /* applied_t != 0: watching */
static uint32_t seen_isr, seen_t;             /* watchdog: last interrupt count it saw, and when */

static int preview_size(uint32_t w, uint32_t h) { return w == FB_W && (h == FB_H || h == 608); }

/* the set-up's step call (0x8A02 / 0x8B16): only learn the job, change nothing */
uint32_t hk_ps_steps(uint32_t ch, uint32_t fx, uint32_t out_w, uint32_t fy, uint32_t out_h)
{
    if (preview_size(out_w, out_h) && fx && fy && ch < 2) {
        job_ch = ch; b_fx = fx; b_fy = fy; b_ow = out_w; b_oh = out_h;
        cur_z = req_z = 1000;                    /* the firmware's own values */
    }
    return fw_steps(ch, fx, out_w, fy, out_h);
}

/* stop + reset with every register kept (the reset may clear them) */
static void stop_reset(volatile uint32_t *r)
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

static void apply(uint32_t z, uint32_t way)
{
    volatile uint32_t *r = SCR(job_ch);
    uint32_t zx = b_fx * 1000 / z, zy = b_fy * 1000 / z;       /* steps < 0x40000: fits */
    if (zx < MIN_STEP || zy < MIN_STEP_Y) return;              /* beyond what the scaler can do */
    uint32_t sx = (b_fx * b_ow - zx * b_ow) / 2 & ~0xffffu;    /* keep the 1x centre */
    uint32_t sy = (b_fy * b_oh - zy * b_oh) / 2 & ~0xffffu;
    if (way == 2) {
        /* the firmware's own way: it never restarts a stopped channel without a reset
         * (0x54F3C: stop = clear run + reset; every start goes through the set-up, which resets
         * first, 0x54A20). Without it the scaler could restart partway into a frame: black
         * lines that stayed even at 1x, after a few zooms (device, 2026-12-12). */
        stop_reset(r);
    } else {
        r[0] &= ~1u;                             /* stop */
    }
    /* the window must stay inside the sensor picture after every single write (the device froze
     * with black lines when zooming out: larger steps were written while the start was still the
     * zoomed one): zooming out, move the start first; zooming in, shrink the steps first */
    if (zx > r[0x10 / 4]) { r[0x18 / 4] = sx; r[0x10 / 4] = zx; }
    else                  { r[0x10 / 4] = zx; r[0x18 / 4] = sx; }
    if (zy > r[0x14 / 4]) { r[0x1c / 4] = sy; r[0x14 / 4] = zy; }
    else                  { r[0x14 / 4] = zy; r[0x1c / 4] = sy; }
    /* the horizontal downscale filter: the firmware's set-up (0x8A06 / 0x8B1A) turns it on only
     * for an x step above 1.0 (0x5500C); at 1.0 or below the register stays 0 from the reset.
     * Do the same (with the filter left on while enlarging, the picture broke into black lines
     * after a few zooms on the device) */
    r[0x34 / 4] = zx > 0x10000 ? b_34 : 0;
    r[0] |= 1;                                   /* run */
}

/* the scaler's interrupt: the firmware's handler first, then our change at this boundary.
 * The dispatcher 0x548E9(ch) calls the callback with the status flags only (r0); r1 holds
 * nothing useful, so there is one entry per channel. (The first version read the channel from
 * r1: the firmware's handler was never called and the device stayed on the boot logo.) */
static void boundary(uint32_t ch)
{
    isr_count++;
    if (ch == job_ch && req_z != cur_z && req_way) {
        if (cur_z == 1000) b_34 = SCR(ch)[0x34 / 4];   /* still the firmware's own values */
        apply(req_z, req_way);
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
    if (ch == 0) { orig_cb[0] = (isr_t)fn; return fw_setcb(0, fn ? (uint32_t)ps_isr0 : 0); }
    if (ch == 1) { orig_cb[1] = (isr_t)fn; return fw_setcb(1, fn ? (uint32_t)ps_isr1 : 0); }
    return fw_setcb(ch, fn);
}

static volatile uint8_t trying;               /* way being used for the first time (1 A, 2 B) */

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
        uint8_t w = cfg_get(CFG_ZWAY);
        cfg_set(CFG_ZWAY, (uint8_t)((trying == 2 || w == 2 || w == 0) ? 4 : 3));  /* B hung: A; A hung: none */
        trying = 0;
    }
}

/* ------------------------------------------------------------------ is it working? */
/* CFG_ZWAY: 0 not used yet (B), 2 B works, 4 B hung (use A), 1 A works, 3 A hung too (none).
 * B (with the reset) first: A alone zoomed on the device but sometimes left black lines. */
static uint32_t way(void) { uint8_t w = cfg_get(CFG_ZWAY); return w == 3 ? 0 : (w == 0 || w == 2) ? 2 : 1; }
int way_ok(void) { return cfg_get(CFG_ZWAY) != 3; }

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
    uint8_t w = cfg_get(CFG_ZWAY);
    if (cfg_get(CFG_ZOOM) == 1 || RECORDING || w == 3 || job_ch > 1) return 0;
    int l = level + arg;
    level = l < 0 ? 0 : l >= NLEV ? NLEV - 1 : l;
    shown_until = sys_ticks() + 1500;
    return 1;
}

static void frame(uint16_t *fb, int state)
{
    int live = state == ST_VIDEO || state == ST_PHOTO;
    if (cfg_get(CFG_ZOOM) == 1) level = 0;
    uint8_t w = cfg_get(CFG_ZWAY);
    uint32_t want = wanted();
    if (job_ch <= 1 && !RECORDING && w != 3 && want != req_z) {
        if (want != 1000 && (w == 0 || w == 4) && !trying) {
            /* first change with this way: saved as "hung" first, so a hard hang + restart
             * moves on to the next way */
            cfg_set(CFG_ZWAY, w == 0 ? 4 : 3);
            fw_cfg_save(0, 0, 0, 0);
            trying = w == 0 ? 2 : 1;
        }
        req_way = (uint8_t)(trying ? trying : way());
        req_z = want;
    }
    /* frames keep coming after the change: this way works */
    if (trying && cur_z != 1000 && isr_count - applied_isr > 30) {
        cfg_set(CFG_ZWAY, trying);
        trying = 0;
    }
    if (!live) return;
    /* level: always while zoomed (small), bigger for 1.5 s after a change */
    int z = levels[level];
    if ((z == 1000 && (int32_t)(shown_until - sys_ticks()) <= 0) || !font_ok()) return;
    char s[32], *q;
    if (cfg_get(CFG_ZWAY) == 3) q = fmt_s(s, "Zoom not available");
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
