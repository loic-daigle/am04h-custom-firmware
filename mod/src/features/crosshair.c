/* Crosshair and grid on the live view: thin anti-aliased lines with a dark halo so they read
 * on bright and dark subjects. Settings: CFG_CROSS (small/off/large/full), CFG_GRID (off/thirds/fine). */
#include "mod.h"
#define CX (FB_W / 2 * 16 + 8)   /* pixel centre: crisp 1-px core */
#define CY (FB_H / 2 * 16 + 8)

static void arms(uint16_t *fb, int gap, int arm, int t16, uint16_t c, int a)
{
    int x = CX >> 4, y = CY >> 4;
    g_hline16(fb, x - gap - arm, x - gap, CY, t16, c, a);
    g_hline16(fb, x + gap, x + gap + arm, CY, t16, c, a);
    g_vline16(fb, CX, y - gap - arm, y - gap, t16, c, a);
    g_vline16(fb, CX, y + gap, y + gap + arm, t16, c, a);
}

static void grid(uint16_t *fb, int n, int t16, uint16_t c, int a)
{
    for (int i = 1; i < n; i++) {
        g_vline16(fb, FB_W * 16 * i / n + 8, 0, FB_H - 1, t16, c, a);
        g_hline16(fb, 0, FB_W - 1, FB_H * 16 * i / n + 8, t16, c, a);
    }
}

static void frame(uint16_t *fb, int state)
{
    if (state != ST_VIDEO && state != ST_PHOTO) return;
    if (((volatile uint8_t *)0x169D48)[0x28] == 3) return;   /* a message card is up */
    int g = cfg_get(CFG_GRID);
    if (g) {
        int n = g == 1 ? 3 : 8;
        grid(fb, n, 48, C_HALO, A_HALO - 2);
        grid(fb, n, 20, C_LINE, g == 1 ? 9 : 6);
    }
    int m = cfg_get(CFG_CROSS);
    if (m == 1) return;
    int gap = m == 2 ? 24 : 14, arm = m == 2 ? 120 : 60;
    if (m == 3) gap = 14, arm = FB_W;              /* full lines to the screen edges */
    arms(fb, gap, arm, 64, C_HALO, A_HALO);            /* halo: 4 px, faint */
    g_circle16(fb, CX, CY, 3 * 16, 0, C_HALO, A_HALO);
    arms(fb, gap, arm, 28, C_LINE, A_LINE);           /* line: 1.75 px */
    g_circle16(fb, CX, CY, 3 * 16 / 2, 0, C_LINE, A_LINE);
    if (m == 2) {
        g_circle16(fb, CX, CY, 60 * 16, 64, C_HALO, A_HALO);
        g_circle16(fb, CX, CY, 60 * 16, 24, C_LINE, A_LINE - 2);
    }
}

const feature_t feat_crosshair = { "crosshair", 0, frame, 0 };
