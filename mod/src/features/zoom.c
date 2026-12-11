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

/* Preview jobs, one per scaler channel, seen when the firmware sets them up: the device showed a
 * 1024x600 job on channel 0 that only runs once (mode 0) and an 864x480 one; the live picture
 * comes from the job the scaler runs by itself, in continuous mode (bits 30-31 of +0x00 != 0,
 * set by 0x550A5 after the setup). So only a channel in continuous mode is zoomed. */
typedef struct {
    uint8_t have, applied;
    uint32_t fx, fy, ow, oh, base_sx, base_sy, last_z;
} job_t;
static job_t jobs[2];
#define fw_sx ((uint32_t (*)(uint32_t, uint32_t))0x54af9)   /* x start, whole pixels */
#define fw_sy ((uint32_t (*)(uint32_t, uint32_t))0x54b15)
#define SCR(ch) ((volatile uint32_t *)((ch) ? 0xd1400000u : 0xd1300000u))

static int preview_size(uint32_t w, uint32_t h)
{
    /* exact sizes only: video modes (848x480 WVGA, 720p, 1080p) and the PC camera never match */
    return (w == 864 && h == 480) || (w == FB_W && (h == FB_H || h == 608));
}

uint32_t hk_scale_steps(uint32_t ch, uint32_t fx, uint32_t out_w, uint32_t fy, uint32_t out_h)
{
    uint32_t r = fw_steps(ch, fx, out_w, fy, out_h);
    if (preview_size(out_w, out_h) && fx && fy && ch < 2) {
        job_t *j = &jobs[ch];
        j->fx = fx; j->fy = fy; j->ow = out_w; j->oh = out_h;
        j->have = 1;
        j->applied = 0;                          /* the firmware wrote its own values */
        j->last_z = 1000;
    }
    return r;
}

/* a continuous job may only take new parameters when its mode is switched on: after a change of
 * level, switch it off and on again (a one-frame glitch at most) */
static void restart(job_t *j, volatile uint32_t *r, uint32_t z)
{
    if (z == j->last_z) return;
    j->last_z = z;
    uint32_t v = r[0];
    if (!(v & 0xc0000000u)) return;
    r[0] = v & ~0xc0000000u;
    r[0] = v;
}

/* program channel ch's preview job for level z (1000 = the firmware's values) */
static void program(uint32_t ch, uint32_t z)
{
    job_t *j = &jobs[ch];
    volatile uint32_t *r = SCR(ch);
    if (!j->have) return;
    /* only while the channel still holds that job (a photo / video job set up on it in between
     * is never touched), and only a job the scaler runs by itself */
    if ((r[0x08 / 4] & 0x1fff) + 1 != j->ow || (r[0x0c / 4] & 0x1fff) + 1 != j->oh) return;
    if (!(r[0] & 0xc0000000u) && !j->applied) return;
    if (!j->applied) { j->base_sx = r[0x18 / 4] >> 16; j->base_sy = r[0x1c / 4] >> 16; }
    if (z == 1000) {
        if (!j->applied) return;
        fw_steps(ch, j->fx, j->ow, j->fy, j->oh);
        fw_sx(ch, j->base_sx);
        fw_sy(ch, j->base_sy);
        j->applied = 0;
        restart(j, r, z);
        return;
    }
    uint32_t zx = j->fx * 1000 / z, zy = j->fy * 1000 / z;     /* steps < 0x40000: fits */
    uint32_t in_w = (r[0x20 / 4] & 0x1fff) + 1, in_h = (r[0x24 / 4] & 0x1fff) + 1;
    uint32_t span_x = zx * j->ow, span_y = zy * j->oh, full_x = in_w << 16, full_y = in_h << 16;
    fw_steps(ch, zx, j->ow, zy, j->oh);
    fw_sx(ch, span_x < full_x ? (full_x - span_x) / 2 >> 16 : 0);
    fw_sy(ch, span_y < full_y ? (full_y - span_y) / 2 >> 16 : 0);
    j->applied = 1;
    restart(j, r, z);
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
    uint32_t want = live ? levels[level] : 1000;
    program(0, want);
    program(1, want);
    if (!live) return;
    /* level: always while zoomed (small), bigger for 1.5 s after a change */
    int z = levels[level];
    if ((z == 1000 && (int32_t)(shown_until - sys_ticks()) <= 0) || !font_ok()) return;
    char s[80], *q = fmt_u(s, (uint32_t)z / 1000);
    *q++ = '.';
    q = fmt_u(q, (uint32_t)(z % 1000 + 50) / 100 % 10);
    *q++ = 'x';
    if (z != 1000 && !jobs[0].have && !jobs[1].have) q = fmt_s(q, " ?");   /* no preview job seen */
    for (uint32_t c = 0; c < 2 && z != 1000; c++) {   /* test builds: what each scaler holds */
        volatile uint32_t *r = SCR(c);
        if (!jobs[c].have) continue;
        q = fmt_s(q, " c"); q = fmt_u(q, c);
        q = fmt_s(q, " m"); q = fmt_u(q, r[0] >> 30);
        q = fmt_s(q, " s"); q = fmt_u(q, r[0x10 / 4] * 1000 >> 16);
        q = fmt_s(q, " o"); q = fmt_u(q, (r[0x08 / 4] & 0x1fff) + 1);
    }
    *q = 0;
    int asc = font_ascent(), h = asc * 2, w = g_text_width(s) + asc * 2;
    int x = (FB_W - w) / 2, y = 66;
    g_rrect(fb, x, y, w, h, h / 2, C_BG, 11);
    g_text(fb, s, x + asc, y + h / 2 + asc * 36 / 100, C_TEXT, 16);
}

const feature_t feat_zoom = { "zoom", 0, frame, 0 };
