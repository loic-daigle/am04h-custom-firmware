/* PHASE B - high-resolution full-screen menus.
 *
 * Same hooks as phase A (menu call sites of blit / blit_named / text / text_raw, plus measure),
 * but known elements are redrawn at full resolution:
 *   - sprites (background, bars, chips, cards) are drawn as anti-aliased shapes in code
 *   - icons come from the asset pack (80x80, 4-bit coverage, white glyph + black tile layers)
 *   - text uses an anti-aliased font from the asset pack
 * Anything unknown falls back to phase A (original pixels, scaled 2.5x).
 *
 * Layout: the stock 320x240 window at (388,180) maps to an 800x600 area at (112,0):
 *   X = (x - 388) * 2.5 + 112      Y = (y - 180) * 2.5
 */
#include "../fw.h"

/* ------------------------------------------------------------------ firmware */
typedef struct {
    uint16_t color, font, x, y, stride, clip_h, lang, id;
    uint32_t row0;
} fw_text_t;
_Static_assert(sizeof(fw_text_t) == 20, "fw_text_t");
typedef struct {
    uint16_t color, font, x, y, stride, clip_h;
    const char *str;
} fw_text2_t;

#define fw_text        ((int (*)(uint16_t *, fw_text_t *, uint32_t))0x154e1)
#define fw_text2       ((int (*)(uint16_t *, fw_text2_t *, uint32_t))0x15565)
#define fw_measure     ((int (*)(fw_text_t *, uint16_t *))0x14b95)
#define fw_string_load ((uint8_t *(*)(uint32_t lang, uint32_t id))0x14a59)
#define fw_flash_read  ((void (*)(uint32_t addr, void *dst))0x458c9)   /* 256 bytes */
#define fw_inflate     ((int (*)(const void *after_magic, void *dst))0x5015d)

/* ------------------------------------------------------------------ theme (RGB565) */
#define RGB(r, g, b) (uint16_t)((((r) & 0xF8) << 8) | (((g) & 0xFC) << 3) | ((b) >> 3))
#define C_BG     RGB(11, 14, 19)
#define C_CARD   RGB(21, 26, 34)
#define C_TRACK  RGB(38, 45, 58)
#define C_ACCENT RGB(90, 200, 250)
#define C_TINT   RGB(31, 58, 73)
#define C_TEXT   RGB(243, 245, 249)
#define C_SELTXT RGB(11, 14, 19)       /* text on the accent pill */
#define C_SELICO RGB(90, 200, 250)     /* selected row: glyph in accent on its dark tile */
#define C_TABICO RGB(140, 225, 255)

/* ------------------------------------------------------------------ transform */
#ifndef SC_NUM                      /* menu scale = SC_NUM / SC_DEN (build option) */
#define SC_NUM 5
#define SC_DEN 2
#endif
#define OX ((CANVAS_W - 320 * SC_NUM / SC_DEN) / 2)
#define OY ((CANVAS_H - 240 * SC_NUM / SC_DEN) / 2)
static inline int TX(int x) { return (x - UI_X0) * SC_NUM / SC_DEN + OX; }
static inline int TY(int y) { return (y - UI_Y0) * SC_NUM / SC_DEN + OY; }
static inline int TS(int v) { return (v * SC_NUM + SC_DEN - 1) / SC_DEN; }
#define R(v) ((v) * SC_NUM * 2 / (SC_DEN * 5) > 0 ? (v) * SC_NUM * 2 / (SC_DEN * 5) : 1)   /* radius designed at 2.5x */
static int in_window(int x, int y)
{
    return x >= UI_X0 - 8 && x < UI_X0 + 320 && y >= UI_Y0 - 8 && y < UI_Y0 + 240;
}

/* ------------------------------------------------------------------ pixels */
static uint16_t *cv;   /* canvas of the current call */

static inline void blend(int x, int y, uint16_t c, int a /* 0..16 */)
{
    if ((unsigned)x >= CANVAS_W || (unsigned)y >= CANVAS_H || a <= 0) return;
    uint16_t *p = &cv[y * CANVAS_W + x];
    if (a >= 16) { *p = c; return; }
    uint32_t d = *p;
    uint32_t r = ((c >> 11) * a + (d >> 11) * (16 - a)) >> 4;
    uint32_t g = (((c >> 5) & 63) * a + ((d >> 5) & 63) * (16 - a)) >> 4;
    uint32_t b = ((c & 31) * a + (d & 31) * (16 - a)) >> 4;
    *p = (uint16_t)(r << 11 | g << 5 | b);
}

static void fill(int x, int y, int w, int h, uint16_t c)
{
    for (int j = y; j < y + h; j++)
        for (int i = x; i < x + w; i++)
            blend(i, j, c, 16);
}

/* anti-aliased rounded rectangle, 4x4 supersampling in the corners */
static void rrect(int x, int y, int w, int h, int r, uint16_t c)
{
    if (r * 2 > h) r = h / 2;
    if (r * 2 > w) r = w / 2;
    fill(x + r, y, w - 2 * r, h, c);
    fill(x, y + r, r, h - 2 * r, c);
    fill(x + w - r, y + r, r, h - 2 * r, c);
    int r4 = r * 4, rr = r4 * r4;
    for (int j = 0; j < r; j++)
        for (int i = 0; i < r; i++) {
            int cov = 0;
            for (int sj = 0; sj < 4; sj++)
                for (int si = 0; si < 4; si++) {
                    int dx = r4 - (i * 4 + si) - 1, dy = r4 - (j * 4 + sj) - 1;   /* from corner centre */
                    if (dx * dx + dy * dy < rr) cov++;
                }
            if (!cov) continue;
            blend(x + i, y + j, c, cov);
            blend(x + w - 1 - i, y + j, c, cov);
            blend(x + i, y + h - 1 - j, c, cov);
            blend(x + w - 1 - i, y + h - 1 - j, c, cov);
        }
}

static void rrect_outline(int x, int y, int w, int h, int r, int t, uint16_t edge, uint16_t fillc)
{
    rrect(x, y, w, h, r, edge);
    rrect(x + t, y + t, w - 2 * t, h - 2 * t, r > t ? r - t : 1, fillc);
}

/* ------------------------------------------------------------------ asset pack */
#define PACK_FLASH 0x109000
#define T_ICON2 1
#define T_FONT 2
#define KEY_FONT 0x544E4F46u
typedef struct { uint32_t key; uint16_t type, w, h, extra; uint32_t off, csize, usize; } pent_t;
_Static_assert(sizeof(pent_t) == 24, "pent_t");

static uint8_t *pack;              /* whole pack, read from flash once */
static uint32_t pack_n;
static void *cache[64];
static int pack_state;             /* 0 = not tried, 1 = ok, -1 = unavailable */

static int pack_load(void)
{
    if (pack_state) return pack_state > 0;
    pack_state = -1;
    uint32_t hdr[64];
    fw_flash_read(PACK_FLASH, hdr);
    if (hdr[0] != 0x50444F4Du /* 'MODP' */ || hdr[1] == 0 || hdr[1] > 64 || hdr[2] > 0x37000) return 0;
    uint32_t total = (hdr[2] + 255) & ~255u;
    pack = fw_malloc(total);
    if (!pack) return 0;
    for (uint32_t o = 0; o < total; o += 256)
        fw_flash_read(PACK_FLASH + o, pack + o);
    pack_n = hdr[1];
    pack_state = 1;
    return 1;
}

static const pent_t *asset(uint32_t key, const uint8_t **data)
{
    if (!pack_load()) return 0;
    const pent_t *e = (const pent_t *)(pack + 16);
    for (uint32_t i = 0; i < pack_n; i++, e++) {
        if (e->key != key) continue;
        if (!cache[i]) {
            uint8_t *buf = fw_malloc(e->usize + 16);
            if (!buf) return 0;
            if (fw_inflate(pack + e->off + 4, buf) != (int)e->usize) { fw_free(buf); return 0; }
            cache[i] = buf;
        }
        *data = cache[i];
        return e;
    }
    return 0;
}

/* ------------------------------------------------------------------ icons */
static void draw_icon2(const pent_t *e, const uint8_t *d, int x, int y, uint16_t white, uint16_t black)
{
    for (int j = 0; j < e->h; j++)
        for (int i = 0; i < e->w; i++) {
            uint8_t v = d[j * e->w + i];
            if (v & 15) blend(x + i, y + j, black, (v & 15) + ((v & 15) > 7));
            if (v >> 4) blend(x + i, y + j, white, (v >> 4) + ((v >> 4) > 7));
        }
}

/* ------------------------------------------------------------------ text */
typedef struct { uint8_t w, h; int8_t xo, yo; uint8_t adv, _p; uint16_t _q; uint32_t off; } glyph_t;
static const uint8_t *font;

static int font_ok(void)
{
    if (font) return 1;
    const uint8_t *d;
    if (!asset(KEY_FONT, &d)) return 0;
    font = d;
    return 1;
}
#define F_LINE  (*(const uint16_t *)(font + 0))
#define F_ASC   (*(const uint16_t *)(font + 2))
#define F_FIRST (*(const uint16_t *)(font + 4))
#define F_COUNT (*(const uint16_t *)(font + 6))

static const glyph_t *glyph(int c)
{
    if (c < F_FIRST || c >= F_FIRST + F_COUNT) c = '?';
    return (const glyph_t *)(font + 8) + (c - F_FIRST);
}

static int text_width(const uint8_t *s)
{
    int w = 0;
    for (; *s; s++) w += glyph(*s)->adv;
    return w;
}

/* draws with the top of the old 19-row cell at y_old (canvas coords): caps centred like before */
static void draw_text(const uint8_t *s, int X, int Ycell, uint16_t col)
{
    const uint8_t *data = font + 8 + F_COUNT * sizeof(glyph_t);
    int cap = F_ASC * 72 / 100;                    /* cap height ~ 0.72 ascent */
    int base = Ycell + 11 * SC_NUM / (2 * SC_DEN) + cap / 2;   /* old caps centre: cell row ~5.5 */
    for (; *s; s++) {
        const glyph_t *g = glyph(*s);
        const uint8_t *p = data + g->off;
        int stride = (g->w + 1) / 2;
        for (int j = 0; j < g->h; j++)
            for (int i = 0; i < g->w; i++) {
                int a = (p[j * stride + i / 2] >> ((i & 1) ? 0 : 4)) & 15;
                if (a) blend(X + g->xo + i, base - F_ASC + g->yo + j, col, a + (a > 7));
            }
        X += g->adv;
    }
}

static uint16_t map_color(uint16_t c)
{
    if (c == 0xFFFF) return C_TEXT;
    if (c == 0x001F) return C_SELTXT;
    return c;
}

/* ------------------------------------------------------------------ phase A fallback */
#define SCR_ROWS 248
static uint16_t *scratch;
static int scratch_ok(void)
{
    if (!scratch) scratch = fw_malloc(CANVAS_W * SCR_ROWS * 2);
    return scratch != 0;
}
static void scratch_clear(int w, int h)
{
    for (int y = 0; y < h && y < SCR_ROWS; y++)
        for (int x = 0; x < w && x < CANVAS_W; x++)
            scratch[y * CANVAS_W + x] = KEY565;
}
static void scratch_present(int x, int y, int w, int h)
{
    int X = TX(x), Y = TY(y), W = TS(w), H = TS(h);
    if (h > SCR_ROWS) h = SCR_ROWS;
    for (int dy = 0; dy < H; dy++) {
        int sy = dy * SC_DEN / SC_NUM;
        if (sy >= h || (unsigned)(Y + dy) >= CANVAS_H) continue;
        for (int dx = 0; dx < W; dx++) {
            int sx = dx * SC_DEN / SC_NUM;
            if (sx >= w || (unsigned)(X + dx) >= CANVAS_W) continue;
            uint16_t v = scratch[sy * CANVAS_W + sx];
            if (v != KEY565) cv[(Y + dy) * CANVAS_W + X + dx] = v;
        }
    }
}

/* ------------------------------------------------------------------ sprites in code */
static int streq(const char *a, const char *b)
{
    while (*a && *a == *b) a++, b++;
    return *a == *b;
}

static int draw_sprite(const char *name, fw_desc_t *d)
{
    int X = TX(d->x), Y = TY(d->y), W = TS(d->w), H = TS(d->h);
    if (streq(name, "BACKGROUND.GPZP")) {
        /* v7e layout x2.5: panel, header card 4 px from the top/sides, flat-top footer band */
        rrect(OX, TY(186), TS(320), TY(415) - TY(186), R(30), C_BG);
        rrect(TX(392), TY(190), TS(312), TS(39), R(25), C_CARD);
        fill(OX, TY(381), TS(320), TY(400) - TY(381), C_CARD);
        rrect(OX, TY(381), TS(320), TY(415) - TY(381), R(30), C_CARD);
        fill(OX, TY(381), TS(320), TS(16), C_CARD);
        return 1;
    }
    if (streq(name, "SELECTBAR_LONG.GPZP")) { rrect(X, Y, W, TS(31), R(20), C_ACCENT); return 1; }
    if (streq(name, "SELECTBAR_MIDD.GPZP")) { rrect(X, Y, W, TS(22), R(20), C_ACCENT); return 1; }
    if (streq(name, "TOPBAR.GPZP")) {
        rrect_outline(X + TS(3), Y + TS(7), TS(45), TS(25), R(20), R(5), C_ACCENT, C_TINT);
        return 1;
    }
    if (streq(name, "SELECTBOX_SUB.GPZP")) { rrect_outline(X, Y, W, H, R(30), R(3), C_TRACK, C_CARD); return 1; }
    if (streq(name, "INSERTSDC.GPZP")) { rrect(X, Y, W, H, R(25), C_CARD); return 1; }
    if (streq(name, "YEAR_SELECTBAR.GPZP") || streq(name, "DAY_SELECTBAR.GPZP")) {
        rrect(X, Y, W, H, R(20), C_ACCENT);
        return 1;
    }
    return 0;
}

/* ------------------------------------------------------------------ hooks */
void hk_blit(uint16_t *canvas, const uint16_t *px, fw_desc_t *d, uint32_t mode)
{
    if (!in_window(d->x, d->y)) { fw_blit(canvas, px, d, mode); return; }
    cv = canvas;
    const uint8_t *data;
    const pent_t *e = asset((uint32_t)px, &data);
    if (e && e->type == T_ICON2) {
        uint16_t white = mode == 2 ? C_SELICO : mode == 3 ? C_TABICO : C_TEXT;
        /* icons keep their old position; the hi-res art is centred on the scaled 32x32 box */
        int X = TX(d->x) + (TS(d->w) - e->w) / 2, Y = TY(d->y) + (TS(d->h) - e->h) / 2;
        draw_icon2(e, data, X, Y, white, 0x0000);
        return;
    }
    if (!scratch_ok() || d->h > SCR_ROWS) { fw_blit(canvas, px, d, mode); return; }
    fw_desc_t t = *d; t.x = 0; t.y = 0;
    scratch_clear(d->w, d->h);
    fw_blit(scratch, px, &t, mode);
    scratch_present(d->x, d->y, d->w, d->h);
}

int hk_blit_named(const char *name, uint16_t *canvas, fw_desc_t *d, uint32_t mode)
{
    if (!in_window(d->x, d->y)) return fw_blit_named(name, canvas, d, mode);
    cv = canvas;
    if (draw_sprite(name, d)) return 0;
    if (!scratch_ok() || d->h > SCR_ROWS) return fw_blit_named(name, canvas, d, mode);
    fw_desc_t t = *d; t.x = 0; t.y = 0;
    scratch_clear(d->w, d->h);
    int r = fw_blit_named(name, scratch, &t, mode);
    scratch_present(d->x, d->y, d->w, d->h);
    return r;
}

static int fallback_text(uint16_t *canvas, fw_text_t *td, uint32_t mode)
{
    if (!scratch_ok()) return fw_text(canvas, td, mode);
    uint16_t wh[2] = {0, 0};
    fw_measure(td, wh);
    int w = wh[0] + 2, h = wh[1] + 2;
    if (w > CANVAS_W) w = CANVAS_W;
    if (h > SCR_ROWS) h = SCR_ROWS;
    fw_text_t t = *td; t.x = 0; t.y = 0;
    scratch_clear(w, h);
    int r = fw_text(scratch, &t, mode);
    scratch_present(td->x, td->y, w, h);
    return r;
}

int hk_text(uint16_t *canvas, fw_text_t *td, uint32_t mode)
{
    if (!in_window(td->x, td->y)) return fw_text(canvas, td, mode);
    cv = canvas;
    if (td->lang != 0 || !font_ok()) return fallback_text(canvas, td, mode);
    uint8_t *s = fw_string_load(td->lang, td->id);
    if (!s) return -1;
    draw_text(s, TX(td->x), TY(td->y), map_color(td->color));
    fw_free(s);
    return 0;
}

int hk_text2(uint16_t *canvas, fw_text2_t *td, uint32_t mode)
{
    if (!in_window(td->x, td->y) || !font_ok()) return fw_text2(canvas, td, mode);
    cv = canvas;
    /* footer page number: the firmware puts it ~5 px above the footer icons' centre */
    int dy = td->y >= UI_Y0 + 190 ? TS(5) : 0;
    draw_text((const uint8_t *)td->str, TX(td->x), TY(td->y) + dy, map_color(td->color));
    return 0;
}

/* layout callers (right-aligned titles, centred options) use measure: answer in old units */
int hk_measure(fw_text_t *td, uint16_t *wh)
{
    if (td->lang != 0 || !font_ok()) return fw_measure(td, wh);
    uint8_t *s = fw_string_load(td->lang, td->id);
    if (!s) return -1;
    int w = text_width(s);
    fw_free(s);
    wh[0] = (uint16_t)((w * SC_DEN + SC_NUM - 1) / SC_NUM + 2);
    wh[1] = 21;
    return 0;
}
