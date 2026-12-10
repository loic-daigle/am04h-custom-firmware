/* TEST 1: proves (a) our injected code runs, (b) the canvas is shown 1:1 on the 1024x600 panel.
 * Hooked in place of the last fw_blit() call of the footer (OK key). Draws the OK key as before,
 * then a 6 px frame on the four edges of the canvas and corner squares:
 *   top-left red, top-right green, bottom-left blue, bottom-right yellow. */
#include "../fw.h"

static void fill(uint16_t *cv, int x0, int y0, int w, int h, uint16_t c)
{
    for (int y = y0; y < y0 + h; y++)
        for (int x = x0; x < x0 + w; x++)
            if ((unsigned)x < CANVAS_W && (unsigned)y < CANVAS_H)
                cv[y * CANVAS_W + x] = c;
}

void hook_footer_ok(uint16_t *canvas, const uint16_t *px, fw_desc_t *d, uint32_t mode)
{
    fw_blit(canvas, px, d, mode);                       /* original call */
    const uint16_t W = 0xFFFF;
    fill(canvas, 0, 0, CANVAS_W, 6, W);                 /* frame */
    fill(canvas, 0, CANVAS_H - 6, CANVAS_W, 6, W);
    fill(canvas, 0, 0, 6, CANVAS_H, W);
    fill(canvas, CANVAS_W - 6, 0, 6, CANVAS_H, W);
    fill(canvas, 0, 0, 40, 40, 0xF800);                 /* red    top-left     */
    fill(canvas, CANVAS_W - 40, 0, 40, 40, 0x07E0);     /* green  top-right    */
    fill(canvas, 0, CANVAS_H - 40, 40, 40, 0x001F);     /* blue   bottom-left  */
    fill(canvas, CANVAS_W - 40, CANVAS_H - 40, 40, 40, 0xFFE0); /* yellow bottom-right */
}
