/* Digital zoom in the live view: UP zooms in, DOWN zooms out (short presses; hold DOWN still
 * freezes). Levels 1x, 1.9x, 2.5x, 3x, 4x.
 *
 * The sensor gives 1920x1080 and the preview scaler (registers 0xD1300000 / 0xD1400000) shrinks
 * all of it to the 1024x600 screen. Zooming = asking the scaler for the centre of the sensor
 * image only: smaller steps and a start offset. Up to 1.9x every screen pixel is a real sensor
 * pixel (sharper than 1x, not just bigger); beyond, it is enlarged.
 *
 * The scaler is set up again for every frame: 0x54A20 resets the channel (steps and starts to
 * 0), 0x54A98 sets the input size, 0x54ABD(ch, x step, out w, y step, out h) the steps and
 * output size, then the job starts. (v1.0 wrote the registers once per displayed frame, after
 * the job: the next reset wiped it, so only the level pill changed.) We hook the calls of
 * 0x54ABD: for a job that makes a screen-sized picture (1024 x 600/608) in the live view, the
 * steps are divided by the zoom and the starts (+0x18 / +0x1C, 16.16) centre the window.
 * On the device the preview job is 864x480 (seen with the level pill diagnostic). The
 * reset clears them for the next job, so photos, videos and anything else are never affected.
 * Registers: +0x08 out w-1, +0x0C out h-1, +0x10 / +0x14 steps, +0x18 / +0x1C starts,
 * +0x20 / +0x24 in w-1 / h-1. Setting CFG_ZOOM: 0 on (UP/DOWN zoom), 1 off. */
#include "mod.h"

#define APP_STATE (*(volatile uint16_t *)0x1941c0)
#define fw_steps  ((uint32_t (*)(uint32_t, uint32_t, uint32_t, uint32_t, uint32_t))0x54abd)

static const uint16_t levels[] = {1000, 1875, 2500, 3000, 4000};
#define NLEV ((int)(sizeof levels / sizeof levels[0]))
static volatile int level;                    /* index in levels */
static uint32_t shown_until;
int zoom_x1000(void) { return levels[level]; }

/* the preview job, seen when the firmware sets it up (the scaler then runs it on every sensor
 * frame by itself, so it is not set up again per frame) */
static volatile int have_job;
static volatile uint32_t job_ch, job_fx, job_fy, job_ow, job_oh;
static int applied;
static uint32_t last_prog_z;                  /* level last made effective (restart) */
static uint32_t base_sx, base_sy;
#define fw_sx ((uint32_t (*)(uint32_t, uint32_t))0x54af9)   /* x start, whole pixels */
#define fw_sy ((uint32_t (*)(uint32_t, uint32_t))0x54b15)

static int preview_size(uint32_t w, uint32_t h)
{
    /* 864x480 on this unit (the display then shows it full screen); 1024x600/608 kept in case
     * another mode scales straight to the panel. Exact sizes only: video modes (848x480 WVGA,
     * 720p, 1080p) and the PC camera never match. */
    return (w == 864 && h == 480) || (w == FB_W && (h == FB_H || h == 608));
}

uint32_t hk_scale_steps(uint32_t ch, uint32_t fx, uint32_t out_w, uint32_t fy, uint32_t out_h)
{
    uint32_t r = fw_steps(ch, fx, out_w, fy, out_h);
    if (preview_size(out_w, out_h) && fx && fy) {
        job_ch = ch; job_fx = fx; job_fy = fy; job_ow = out_w; job_oh = out_h;
        have_job = 1;
        applied = 0;                             /* the firmware wrote its own values */
        last_prog_z = 1000;
    }
    return r;
}

/* The preview job runs in the scaler's continuous mode (bits 30-31 of +0x00 = 2, 0x550A5), fed
 * by the sensor. Its parameters may only be taken when that mode is switched on, so after a
 * change of level we switch it off and on again (experiment: a one-frame glitch at most). */
static void restart(uint32_t z)
{
    if (z == last_prog_z) return;
    last_prog_z = z;
    volatile uint32_t *r = (volatile uint32_t *)(job_ch ? 0xd1400000u : 0xd1300000u);
    uint32_t v = r[0], mode = v & 0xc0000000u;
    if (!mode) return;
    r[0] = v & ~0xc0000000u;
    r[0] = v;
}

/* program the preview job's steps and window for level z (1000 = the firmware's values) */
static void program(uint32_t z)
{
    volatile uint32_t *r = (volatile uint32_t *)(job_ch ? 0xd1400000u : 0xd1300000u);
    /* only while the channel still holds the preview job (a photo / video job set up on it in
     * between is never touched) */
    if ((r[0x08 / 4] & 0x1fff) + 1 != job_ow || (r[0x0c / 4] & 0x1fff) + 1 != job_oh) return;
    if (!applied) { base_sx = r[0x18 / 4] >> 16; base_sy = r[0x1c / 4] >> 16; }
    if (z == 1000) {
        fw_steps(job_ch, job_fx, job_ow, job_fy, job_oh);
        fw_sx(job_ch, base_sx);
        fw_sy(job_ch, base_sy);
        applied = 0;
        restart(z);
        return;
    }
    uint32_t zx = job_fx * 1000 / z, zy = job_fy * 1000 / z;   /* steps < 0x40000: fits */
    uint32_t in_w = (r[0x20 / 4] & 0x1fff) + 1, in_h = (r[0x24 / 4] & 0x1fff) + 1;
    uint32_t span_x = zx * job_ow, span_y = zy * job_oh, full_x = in_w << 16, full_y = in_h << 16;
    fw_steps(job_ch, zx, job_ow, zy, job_oh);
    fw_sx(job_ch, span_x < full_x ? (full_x - span_x) / 2 >> 16 : 0);
    fw_sy(job_ch, span_y < full_y ? (full_y - span_y) / 2 >> 16 : 0);
    applied = 1;
    restart(z);
}

/* key action (features/keymap.c: short UP / DOWN in the live view): arg +1 in, -1 out */
int zoom_step(int arg)
{
    if (cfg_get(CFG_ZOOM) == 1) return 0;
    int l = level + arg;
    level = l < 0 ? 0 : l >= NLEV ? NLEV - 1 : l;
    shown_until = sys_ticks() + 1500;
    return 1;
}

static void frame(uint16_t *fb, int state)
{
    int live = state == ST_VIDEO || state == ST_PHOTO;
    if (cfg_get(CFG_ZOOM) == 1) level = 0;
    if (have_job) {
        uint32_t want = live ? levels[level] : 1000;
        if (want != 1000 || applied) program(want);
    }
    if (!live) return;
    /* level: always while zoomed (small), bigger for 1.5 s after a change */
    int z = levels[level];
    if ((z == 1000 && (int32_t)(shown_until - sys_ticks()) <= 0) || !font_ok()) return;
    char s[64], *q = fmt_u(s, (uint32_t)z / 1000);
    *q++ = '.';
    q = fmt_u(q, (uint32_t)(z % 1000 + 50) / 100 % 10);
    *q++ = 'x';
    if (z != 1000 && !have_job) q = fmt_s(q, " ?");   /* the preview job was not seen */
    if (z != 1000 && have_job) {                      /* test builds: what the scaler holds */
        volatile uint32_t *r = (volatile uint32_t *)(job_ch ? 0xd1400000u : 0xd1300000u);
        q = fmt_s(q, " c"); q = fmt_u(q, job_ch);
        q = fmt_s(q, " m"); q = fmt_u(q, r[0] >> 30);
        q = fmt_s(q, " s"); q = fmt_u(q, r[0x10 / 4] * 1000 >> 16);
        q = fmt_s(q, " x"); q = fmt_u(q, r[0x18 / 4] >> 16);
        q = fmt_s(q, " o"); q = fmt_u(q, (r[0x08 / 4] & 0x1fff) + 1);
    }
    *q = 0;
    int asc = font_ascent(), h = asc * 2, w = g_text_width(s) + asc * 2;
    int x = (FB_W - w) / 2, y = 66;
    g_rrect(fb, x, y, w, h, h / 2, C_BG, 11);
    g_text(fb, s, x + asc, y + h / 2 + asc * 36 / 100, C_TEXT, 16);
}

const feature_t feat_zoom = { "zoom", 0, frame, 0 };
