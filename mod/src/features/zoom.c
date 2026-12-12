/* Digital zoom in the live view: UP zooms in, DOWN zooms out (short presses; hold DOWN still
 * freezes). Levels 1x, 1.9x, 2.5x, 3x, 4x. Real sensor zoom, through the preview scaler.
 *
 * What the device showed (2026-12-11):
 *  - The live picture is a 1024x600 job on scaler channel 0, set up once per mode by the display
 *    task (0x88C1: steps through 0x54ABD, callback through 0x54FC5). The scaler then runs it
 *    continuously; its interrupt (0x8569, "PS") only swaps the frame buffers.
 *  - Steps written into the running job are ignored.
 *  - Re-running the whole set-up (message 0x65000000) while the preview runs froze the device.
 * So the new steps are put in at a frame boundary, from inside the scaler's own interrupt, by
 * stopping the channel, writing, and starting it again. Two ways are known to be used by the
 * firmware's drivers and are tried in turn, A then B:
 *   A: clear the run bit (+0x00 bit 0), write steps / starts, set it again;
 *   B: the same with a reset pulse (bit 2) in between and every register written back.
 * Whether a way works is checked on the picture itself: before and after, a grid of the screen
 * is compared with the zoom that was asked for. The first way that works is remembered
 * (CFG_ZWAY); if none does, zoom says so and stays off, nothing else changes. If frames stop
 * coming after a change, the key task puts the firmware's values back and starts the channel.
 * Before each try the setting is saved to flash as "this way failed", so after a hard hang
 * and a restart the next way is tried, never the same one twice.
 * Photos and videos use other jobs: never touched. Not while recording. CFG_ZOOM: 0 on, 1 off. */
#include "mod.h"

#define APP_STATE  (*(volatile uint16_t *)0x1941c0)
#define RECORDING  (*(volatile uint8_t *)0x16a3a8)
#define fw_steps   ((uint32_t (*)(uint32_t, uint32_t, uint32_t, uint32_t, uint32_t))0x54abd)
#define fw_setcb   ((uint32_t (*)(uint32_t, uint32_t))0x54fc5)
#define fw_cfg_save ((uint32_t (*)(uint32_t, uint32_t, uint32_t, uint32_t))0x12875)  /* config to flash */
#define SCR(ch)    ((volatile uint32_t *)((ch) ? 0xd1400000u : 0xd1300000u))

static const uint16_t levels[] = {1000, 1875, 2500, 3000, 4000};
#define NLEV ((int)(sizeof levels / sizeof levels[0]))
static volatile int level;                    /* index in levels */
static uint32_t shown_until;

int way_ok(void);
int zoom_x1000(void) { return way_ok() ? levels[level] : 1000; }

/* ------------------------------------------------------------------ the preview job */
static volatile uint32_t job_ch = 0xff, b_fx, b_fy, b_ow, b_oh;
typedef void (*isr_t)(uint32_t);
static isr_t orig_cb[2];
static volatile uint32_t cur_z = 1000;        /* level the scaler runs */
static volatile uint32_t req_z = 1000;        /* level to put in at the next frame boundary */
static volatile uint8_t req_way;              /* 1 A, 2 B */
static volatile uint32_t applied_t, applied_frames, isr_count;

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

static void apply(uint32_t z, uint32_t way)
{
    volatile uint32_t *r = SCR(job_ch);
    uint32_t zx = b_fx * 1000 / z, zy = b_fy * 1000 / z;       /* steps < 0x40000: fits */
    uint32_t sx = (b_fx * b_ow - zx * b_ow) / 2 & ~0xffffu;    /* keep the 1x centre */
    uint32_t sy = (b_fy * b_oh - zy * b_oh) / 2 & ~0xffffu;
    if (way == 2) {
        uint32_t keep[0x64 / 4];
        for (int i = 1; i < 0x64 / 4; i++) keep[i] = r[i];
        uint32_t c = r[0] & ~1u;
        r[0] = c | 4;                            /* reset pulse */
        r[0] = c;
        for (int i = 1; i < 0x64 / 4; i++) r[i] = keep[i];
    } else {
        r[0] &= ~1u;                             /* stop */
    }
    r[0x10 / 4] = zx; r[0x14 / 4] = zy; r[0x18 / 4] = sx; r[0x1c / 4] = sy;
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
        apply(req_z, req_way);
        cur_z = req_z;
        applied_t = sys_ticks();
        applied_frames = sys_frames();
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

enum { T_IDLE, T_WAIT, T_BACK };
static uint8_t tstate, tway;
static uint32_t tz, tt;

/* key task, every scan: if frames stop after a change, put the firmware's values back */
void zoom_watchdog(void)
{
    if (cur_z == 1000 || job_ch > 1 || !applied_t) return;
    if (sys_frames() == applied_frames && sys_ticks() - applied_t > 600) {
        volatile uint32_t *r = SCR(job_ch);
        r[0] &= ~1u;
        r[0x10 / 4] = b_fx; r[0x14 / 4] = b_fy; r[0x18 / 4] = 0; r[0x1c / 4] = 0;
        r[0] |= 1;
        cur_z = req_z = 1000;
        applied_t = 0;
        cfg_set(CFG_ZWAY, (uint8_t)(tstate != T_IDLE && tway == 1 ? 4 : 3));   /* A hung: B next; else none */
    }
}

/* ------------------------------------------------------------------ is it working? */
/* CFG_ZWAY: 0 not tested, 1 A works, 2 B works, 3 none works, 4 A hung (try B) */
int way_ok(void) { uint8_t w = cfg_get(CFG_ZWAY); return w == 1 || w == 2; }

/* the check: before the change, the screen at a grid of points p and at the points the zoom
 * would bring to p (centre + (p - centre) / zoom); after, the screen at p again */
#define GX 44
#define GY 24
#define NP (GX * GY)
static uint8_t *a0, *b0, *a1;

static inline int px(const uint16_t *fb, int x, int y) { return (fb[y * FB_W + x] >> 5) & 63; }
static inline int gx(int i) { return 512 + (i % GX - GX / 2) * 16; }
static inline int gy(int i) { return 300 + (i / GX - GY / 2) * 16; }

static void grab_before(const uint16_t *fb, uint32_t z)
{
    for (int i = 0; i < NP; i++) {
        int x = gx(i), y = gy(i);
        a0[i] = (uint8_t)px(fb, x, y);
        b0[i] = (uint8_t)px(fb, 512 + (x - 512) * 1000 / (int)z, 300 + (y - 300) * 1000 / (int)z);
    }
}

static void grab_after(const uint16_t *fb) { for (int i = 0; i < NP; i++) a1[i] = (uint8_t)px(fb, gx(i), gy(i)); }

/* 1: the picture became the zoomed one, 0: it did not, -1: too flat to tell */
static int looks_zoomed(void)
{
    int tex = 0, same = 0, zoomed = 0;
    for (int i = 0; i < NP; i++) {
        int d = a0[i] - a0[i + 1 < NP ? i + 1 : 0], e = a1[i] - a0[i], f = a1[i] - b0[i];
        tex += d < 0 ? -d : d; same += e < 0 ? -e : e; zoomed += f < 0 ? -f : f;
    }
    if (tex < NP * 2) return -1;
    return zoomed * 10 < same * 7;
}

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
    if (cfg_get(CFG_ZOOM) == 1 || RECORDING || w == 3 || job_ch > 1 || tstate != T_IDLE) return 0;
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
    if (job_ch <= 1 && !RECORDING) {
        if (way_ok()) {                          /* known way: just ask for the level */
            if (want != req_z) { req_way = w; req_z = want; }
        } else if ((w != 3 || tstate != T_IDLE) && live) {   /* find the way, on the picture */
            if (!a0) { a0 = fw_malloc(NP * 3); b0 = a0 ? a0 + NP : 0; a1 = a0 ? a0 + 2 * NP : 0; }
            if (a0) switch (tstate) {
            case T_IDLE:
                if (want != 1000 && cur_z == 1000) {
                    tway = w == 4 ? 2 : 1; tz = want;
                    grab_before(fb, tz);
                    /* saved first, as if this way failed: if the device hangs and is restarted,
                     * the next try uses the next way instead of the same one */
                    cfg_set(CFG_ZWAY, tway == 1 ? 4 : 3);
                    fw_cfg_save(0, 0, 0, 0);
                    req_way = tway; req_z = tz;
                    tstate = T_WAIT; tt = sys_ticks();
                }
                break;
            case T_WAIT:
                if (cur_z == tz && sys_frames() - applied_frames > 4) {
                    grab_after(fb);
                    int ok = looks_zoomed();
                    if (ok == 1) { cfg_set(CFG_ZWAY, tway); tstate = T_IDLE; break; }
                    if (ok < 0) { req_z = 1000; tstate = T_BACK; break; }   /* flat: try later */
                    req_z = 1000;                /* no effect: back to 1x, next way */
                    cfg_set(CFG_ZWAY, tway == 1 ? 4 : 3);
                    tstate = T_BACK;
                } else if (sys_ticks() - tt > 2000) { req_z = 1000; tstate = T_BACK; }
                break;
            case T_BACK:
                if (cur_z == 1000) { tstate = T_IDLE; if (cfg_get(CFG_ZWAY) == 3) level = 0; }
                break;
            }
        }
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
        if (!way_ok() && z != 1000) q = fmt_s(q, " ...");     /* finding the way */
    }
    *q = 0;
    int asc = font_ascent(), h = asc * 2, wd = g_text_width(s) + asc * 2;
    int x = (FB_W - wd) / 2, y = 66;
    g_rrect(fb, x, y, wd, h, h / 2, C_BG, 11);
    g_text(fb, s, x + asc, y + h / 2 + asc * 36 / 100, C_TEXT, 16);
}

const feature_t feat_zoom = { "zoom", 0, frame, 0 };
