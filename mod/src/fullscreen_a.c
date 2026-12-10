/* PHASE A - full-screen menus by upscaling every menu primitive.
 *
 * The stock firmware draws its menus 1:1 into the 1024x600 canvas, inside a 320x240 window at
 * (388,180). We hook the drawing primitives at their menu call sites: each element is rendered by
 * the ORIGINAL code into an off-screen scratch buffer, then copied 2.5x larger to its transformed
 * position. Result: the same menus, 800x600, centred on the panel (pixel-art look; phase B replaces
 * known elements with high-resolution artwork).
 *
 *   X = (x - 388) * 2.5 + 112        Y = (y - 180) * 2.5
 */
#include "../fw.h"

#define S_NUM 5
#define S_DEN 2
#define OUT_X0 112
#define OUT_Y0 0

typedef struct {               /* text descriptor, 20 bytes (stack struct built by every menu function) */
    uint16_t color, font;      /* colour; font selector (0) */
    uint16_t x, y;             /* x is advanced by the char renderer as it draws */
    uint16_t stride, clip_h;   /* 0x400, 600 */
    uint16_t lang, id;         /* string table and string id */
    uint32_t row0;             /* first glyph row to draw (0) */
} fw_text_t;
_Static_assert(sizeof(fw_text_t) == 20, "fw_text_t layout");

typedef struct {               /* raw-string text descriptor used by the date/time screen */
    uint16_t color, font;
    uint16_t x, y;
    uint16_t stride, clip_h;
    const char *str;
} fw_text2_t;

#define fw_text     ((int (*)(uint16_t *canvas, fw_text_t *t, uint32_t mode))0x154e1)
#define fw_text2    ((int (*)(uint16_t *canvas, fw_text2_t *t, uint32_t mode))0x15565)
#define fw_measure  ((int (*)(fw_text_t *t, uint16_t *wh))0x14b95)

#define SCR_ROWS 248
static uint16_t *scratch;      /* 1024 x SCR_ROWS, stride 1024 like the canvas */

static int ensure_scratch(void)
{
    if (!scratch)
        scratch = fw_malloc(CANVAS_W * SCR_ROWS * 2);
    return scratch != 0;
}

static void clear_scratch(int w, int h)
{
    for (int y = 0; y < h && y < SCR_ROWS; y++)
        for (int x = 0; x < w && x < CANVAS_W; x++)
            scratch[y * CANVAS_W + x] = KEY565;
}

/* copy scratch (0,0,w,h) to the canvas, scaled 2.5x, at the transformed position of (x,y) */
static void present(uint16_t *canvas, int x, int y, int w, int h)
{
    int X = (x - UI_X0) * S_NUM / S_DEN + OUT_X0;
    int Y = (y - UI_Y0) * S_NUM / S_DEN + OUT_Y0;
    int W = (w * S_NUM + S_DEN - 1) / S_DEN, H = (h * S_NUM + S_DEN - 1) / S_DEN;
    if (h > SCR_ROWS) h = SCR_ROWS;
    for (int dy = 0; dy < H; dy++) {
        int cy = Y + dy;
        if ((unsigned)cy >= CANVAS_H) continue;
        int sy = dy * S_DEN / S_NUM;
        if (sy >= h) break;
        const uint16_t *src = scratch + sy * CANVAS_W;
        uint16_t *dst = canvas + cy * CANVAS_W;
        for (int dx = 0; dx < W; dx++) {
            int cx = X + dx;
            if ((unsigned)cx >= CANVAS_W) continue;
            int sx = dx * S_DEN / S_NUM;
            if (sx >= w) break;
            uint16_t v = src[sx];
            if (v != KEY565) dst[cx] = v;
        }
    }
}

/* window-relative drawing only: anything outside the 320x240 menu window is drawn as before */
static int in_window(int x, int y)
{
    return x >= UI_X0 - 8 && x < UI_X0 + 320 && y >= UI_Y0 - 8 && y < UI_Y0 + 240;
}

void hk_blit(uint16_t *canvas, const uint16_t *px, fw_desc_t *d, uint32_t mode)
{
    if (!in_window(d->x, d->y) || !ensure_scratch() || d->h > SCR_ROWS) {
        fw_blit(canvas, px, d, mode);
        return;
    }
    fw_desc_t t = *d;
    t.x = 0; t.y = 0;
    clear_scratch(d->w, d->h);
    fw_blit(scratch, px, &t, mode);
    present(canvas, d->x, d->y, d->w, d->h);
}

int hk_blit_named(const char *name, uint16_t *canvas, fw_desc_t *d, uint32_t mode)
{
    if (!in_window(d->x, d->y) || !ensure_scratch() || d->h > SCR_ROWS)
        return fw_blit_named(name, canvas, d, mode);
    fw_desc_t t = *d;
    t.x = 0; t.y = 0;
    clear_scratch(d->w, d->h);
    int r = fw_blit_named(name, scratch, &t, mode);
    present(canvas, d->x, d->y, d->w, d->h);
    return r;
}

int hk_text(uint16_t *canvas, fw_text_t *td, uint32_t mode)
{
    if (!in_window(td->x, td->y) || !ensure_scratch())
        return fw_text(canvas, td, mode);
    uint16_t wh[2] = {0, 0};
    fw_measure(td, wh);
    int w = wh[0] + 2, h = wh[1] + 2;
    if (w > CANVAS_W) w = CANVAS_W;
    if (h > SCR_ROWS) h = SCR_ROWS;
    fw_text_t t = *td;
    t.x = 0; t.y = 0;
    clear_scratch(w, h);
    int r = fw_text(scratch, &t, mode);
    present(canvas, td->x, td->y, w, h);
    return r;
}

/* raw string: width unknown -> render into a full-width strip, then find the inked extent */
int hk_text2(uint16_t *canvas, fw_text2_t *td, uint32_t mode)
{
    if (!in_window(td->x, td->y) || !ensure_scratch())
        return fw_text2(canvas, td, mode);
    const int h = 24;
    clear_scratch(CANVAS_W, h);
    fw_text2_t t = *td;
    t.x = 0; t.y = 0;
    int r = fw_text2(scratch, &t, mode);
    int w = 0;
    for (int y = 0; y < h; y++)
        for (int x = CANVAS_W - 1; x >= w; x--)
            if (scratch[y * CANVAS_W + x] != KEY565) { w = x + 1; break; }
    present(canvas, td->x, td->y, w, h);
    return r;
}
