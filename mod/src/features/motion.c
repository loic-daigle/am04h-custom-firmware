/* Motion = activity. In the live view, the camera picture is watched like a motion-detecting
 * camera: when something moves, it counts as using the microscope, exactly like a button press.
 * So the Screen saver and Auto power off settings now mean "this long with nothing moving and no
 * button pressed", and moving the board (or a hand) wakes a dark screen.
 *
 * How: every 250 ms, the picture (inner area, away from the icons and the clock) is reduced to
 * a 16 x 10 grid of block brightnesses. Each block is kept relative to the average of the
 * grid, so a light getting brighter or dimmer, or the auto exposure, scales every block together
 * and does not count. Each block is compared with a reference that slowly follows the picture (about 4 s),
 * so very slow changes (a shadow creeping) are absorbed too. Sensor grain averages out inside
 * a block. Motion = at least MIN_BLOCKS blocks changed by more than THRESH.
 *
 * Setting CFG_MOTION: 0 on, 1 off, 2 on + show the detector (changed blocks, for tuning). */
#include "mod.h"

#define GX 16
#define GY 10
#define X0 80                     /* inner area: no icons, timer, clock or badges */
#define X1 944
#define Y0 80
#define Y1 520
#define THRESH 10                 /* block brightness change (0..255) that counts */
#define MIN_BLOCKS 2              /* blocks that must change at once */

#define IDLE       (*(volatile uint32_t *)0x1936dc)   /* screen saver / auto off time */
#define KEYS_SEEN  (*(volatile uint16_t *)0x16a426)   /* > 2: the idle task wakes a dark screen */
#define RECORDING  (*(volatile uint8_t *)0x16a3a8)

static int16_t ref[GX * GY];      /* reference: block / grid average, x1024 */
static int cur_mean;
static uint8_t have_ref, changed, moving_shown;
static uint32_t last_t, last_motion_t;

static int luma(uint16_t p)
{
    int r = p >> 11, g = (p >> 5) & 63, b = p & 31;
    return (r * 8 * 77 + g * 4 * 150 + b * 8 * 29) >> 8;
}

static void sample(const uint16_t *fb, int16_t *cur)
{
    const int bw = (X1 - X0) / GX, bh = (Y1 - Y0) / GY;
    int sum = 0;
    for (int by = 0; by < GY; by++)
        for (int bx = 0; bx < GX; bx++) {
            int s = 0;
            for (int j = 0; j < 4; j++) {
                const uint16_t *row = fb + (Y0 + by * bh + bh * j / 4 + bh / 8) * FB_W + X0 + bx * bw + bw / 8;
                for (int i = 0; i < 4; i++) s += luma(row[bw * i / 4]);
            }
            cur[by * GX + bx] = (int16_t)(s / 16);
            sum += s / 16;
        }
    cur_mean = sum / (GX * GY) + 1;
}

static void frame(uint16_t *fb, int state)
{
    if (state != ST_VIDEO && state != ST_PHOTO) { have_ref = 0; return; }
    int mode = cfg_get(CFG_MOTION);
    if (mode == 1 || RECORDING || freeze_active()) { have_ref = 0; return; }
    uint32_t now = sys_ticks();
    if (now - last_t >= 250) {
        last_t = now;
        static int16_t cur[GX * GY];               /* not on the display task stack */
        sample(fb, cur);
        /* each block against the reference scaled to today's overall brightness */
        int n = 0;
        for (int k = 0; k < GX * GY; k++) {
            int d = cur[k] - ref[k] * cur_mean / 1024;
            if (have_ref && (d > THRESH || d < -THRESH)) n++;
            cur[k] = (int16_t)(cur[k] * 1024 / cur_mean > 32000 ? 32000 : cur[k] * 1024 / cur_mean);
        }
        changed = (uint8_t)(n > 255 ? 255 : n);
        if (n >= MIN_BLOCKS) {                      /* motion: activity, like a button */
            IDLE = 0;
            KEYS_SEEN = 3;
            last_motion_t = now;
            for (int k = 0; k < GX * GY; k++) ref[k] = cur[k];
        } else if (!have_ref) {
            for (int k = 0; k < GX * GY; k++) ref[k] = cur[k];
        } else {
            for (int k = 0; k < GX * GY; k++) ref[k] = (int16_t)(ref[k] + (cur[k] - ref[k]) / 16);   /* ~4 s */
        }
        have_ref = 1;
    }
    if (mode == 2 && font_ok()) {                   /* detector readout, left edge under the mode icon */
        char s[24], *q = fmt_s(s, "motion ");
        fmt_u(q, changed);
        int moving = now - last_motion_t < 1000;
        int asc = font_ascent(), h = asc * 2, w = g_text_width(s) + asc * 3;
        g_rrect(fb, 18, 76, w, h, h / 2, C_BG, 11);
        g_rrect(fb, 18 + asc / 2, 76 + h / 2 - asc / 3, asc * 2 / 3, asc * 2 / 3, asc / 3,
                moving ? RGB(80, 220, 120) : RGB(110, 114, 124), 16);
        g_text(fb, s, 18 + asc * 3 / 2 + asc / 3, 76 + h / 2 + asc * 36 / 100, C_TEXT, 16);
        moving_shown = (uint8_t)moving;
    }
}

const feature_t feat_motion = { "motion", 0, frame, 0 };
