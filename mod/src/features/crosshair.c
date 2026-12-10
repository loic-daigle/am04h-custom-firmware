/* Crosshair at the centre of the live view: thin anti-aliased lines with a dark halo so it
 * reads on bright and dark subjects. Setting 0: 0 = on (default), 1 = off. */
#include "../sdk/sdk.h"

#define CFG_CROSS 0
#define CX (FB_W / 2 * 16 + 8)   /* pixel centre: crisp 1-px core */
#define CY (FB_H / 2 * 16 + 8)
#define GAP 14        /* px from the centre to where the arms start */
#define ARM 60        /* arm length, px */

static void arms(uint16_t *fb, int t16, uint16_t c, int a)
{
    int x = CX >> 4, y = CY >> 4;
    g_hline16(fb, x - GAP - ARM, x - GAP, CY, t16, c, a);
    g_hline16(fb, x + GAP, x + GAP + ARM, CY, t16, c, a);
    g_vline16(fb, CX, y - GAP - ARM, y - GAP, t16, c, a);
    g_vline16(fb, CX, y + GAP, y + GAP + ARM, t16, c, a);
}

static void frame(uint16_t *fb, int state)
{
    if (state != ST_VIDEO && state != ST_PHOTO) return;
    if (cfg_get(CFG_CROSS) == 1) return;
    arms(fb, 64, C_BLACK, 6);                    /* halo: 4 px, faint */
    g_circle16(fb, CX, CY, 3 * 16, 0, C_BLACK, 6);
    arms(fb, 28, C_WHITE, 15);                   /* line: 1.75 px */
    g_circle16(fb, CX, CY, 3 * 16 / 2, 0, C_WHITE, 15);
}

const feature_t feat_crosshair = { "crosshair", 0, frame, 0 };
