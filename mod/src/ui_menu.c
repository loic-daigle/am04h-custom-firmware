/* Menu skin - the stock menus redrawn at full resolution (UI_SCALE, theme.h).
 *
 * Hooks on the menu module's call sites of blit / blit_named / text / text_raw / measure:
 *   - sprites (background, bars, chips, cards) are drawn as anti-aliased shapes in code
 *   - icons come from the asset pack (white glyph + dark tile layers, 8-bit coverage)
 *   - text uses the anti-aliased font from the asset pack
 *   - rows, sub-menus, footer, header tabs and the date editor are laid out by role (below)
 * Anything unknown falls back to the original pixels, scaled (audit rule R6 reports it).
 *
 * Coordinates: the stock 320x240 window at (388,180) is scaled around the screen centre:
 *   X = (x - 388) * SC + OX      Y = (y - 180) * SC + OY
 */
#ifndef MOD_VERSION
#define MOD_VERSION "dev"
#endif
#include "theme.h"
#include "fwui.h"
#include "features/mod.h"
static int cfg_get_menu_values(void) { return cfg_get(CFG_MENUVAL) == 0; }

/* ------------------------------------------------------------------ transform */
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

/* ------------------------------------------------------------------ strings (with our overrides) */
const char *str_override(uint32_t lang, uint32_t id);
static uint8_t *str_load(uint32_t lang, uint32_t id)      /* malloc'd, free with fw_free like stock */
{
    const char *o = str_override(lang, id);
    if (!o) return fw_string_load(lang, id);
    int n = 0;
    while (o[n]) n++;
    uint8_t *p = fw_malloc((uint32_t)n + 1);
    if (p) for (int i = 0; i <= n; i++) p[i] = (uint8_t)o[i];
    return p;
}

/* ------------------------------------------------------------------ drawing (SDK, canvas of the call) */
static uint16_t *cv;   /* only touched by the UI task */
#define blend(x, y, c, a) g_blend(cv, x, y, c, a)
#define fill(x, y, w, h, c) g_fill(cv, x, y, w, h, c, 16)
#define rrect(x, y, w, h, r, c) g_rrect(cv, x, y, w, h, r, c, 16)
#define rrect_outline(x, y, w, h, r, t, e, f) g_rrect_outline(cv, x, y, w, h, r, t, e, f)

static int text_width(const uint8_t *s) { return g_text_width((const char *)s); }

/* draws with the top of the old 19-row cell at y_old (canvas coords): caps centred like before */
static void draw_text(const uint8_t *s, int X, int Ycell, uint16_t col)
{
    int cap = font_ascent() * 72 / 100;            /* cap height ~ 0.72 ascent */
    int base = Ycell + 11 * SC_NUM / (2 * SC_DEN) + cap / 2;   /* old caps centre: cell row ~5.5 */
    g_text(cv, (const char *)s, X, base, col, 16);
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
__attribute__((noinline)) static void scratch_present(int x, int y, int w, int h)   /* noinline: audit.py watches it */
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

/* ------------------------------------------------------------------ our layout of the pages
 * The firmware gives old (320x240) coordinates; rows and the footer are placed by role instead:
 *  - the 4 rows are spread evenly between the header card and the footer, with the same gap
 *    above the first pill, between pills and below the last one;
 *  - row icons and labels are centred on their pill, footer icons and text on the footer band. */
#define HDR_BOTTOM (TY(190) + TS(39))        /* header card: y 190, 39 high */
#define HDR_MID    (TY(190) + TS(39) / 2)
#define FTR_TOP    TY(381)                   /* footer band: 381 .. 415 */
#define FTR_MID    ((TY(381) + TY(415)) / 2)
#define PILL_H     TS(31)
static int row_k(int y) { return (y >= 230 && y < 390) ? (y - 230) / 40 : -1; }   /* stock: pitch 40 from 230 */
static int row_top(int k)
{
    int g = (FTR_TOP - HDR_BOTTOM - 4 * PILL_H) / 5;
    return HDR_BOTTOM + g + k * (PILL_H + g);
}
/* sub-menu (0x1A209): options in a card (old 439,226 256x160), stock pitch 40 from 230, no
 * margin; ours: 4 slots spread evenly in the card, option text centred on its slot */
#define SUB_Y0 226
#define SUB_H  160
#define SUB_PH TS(26)
/* nearest slot: the stock bar is 4 px above its text, and Format / Reset start 76 px lower
 * (bar 306, text ~315) under their two warning lines */
static int sub_k(int y) { return (y >= 226 && y < 390) ? (y - 210) / 40 : -1; }
static int sub_top(int k)
{
    int g = (TS(SUB_H) - 4 * SUB_PH) / 5;
    return TY(SUB_Y0) + g + k * (SUB_PH + g);
}

/* draw_text puts the caps' centre at Ycell + 11*SC/2: the Ycell that centres them on mid */
static int ycell_for(int mid) { return mid - 11 * SC_NUM / (2 * SC_DEN); }

/* ------------------------------------------------------------------ sprites in code */
static int streq(const char *a, const char *b)
{
    while (*a && *a == *b) a++, b++;
    return *a == *b;
}

static int tab_cx = -1, tab_cy = -1;

/* header tabs: stock slots every 58 from x 397; ours: chip-wide slots with a TAB_GAP between */
static int tab_x(int x)
{
    int k = (x - 397 + 29) / 58;
    return TX(397) + TS(3) + TS(45) / 2 + k * (TS(45) + TS(TAB_GAP));
}

/* footer: MODE+back on the left, page number on the right, the arrows and OK in between,
 * all with the same gap. Stock x: MODE 397, up 527, down 547, OK 599 (old units). */
#define FT_L  (TX(397) + TS(5))
#define FT_R  (TX(397 + 296) - TS(9))
static int ft_has_mode;      /* this page's footer has MODE (main pages); the USB page has not */
static int ft_ink_left(int x, int w_mode, int w_pair, int w_ok)
{
    if (x == 397) ft_has_mode = 1;
    if (!ft_has_mode) {                                 /* arrows + OK only: centred as a group */
        int gap = TS(16), ax = (FT_L + FT_R - (w_pair + gap + w_ok)) / 2;
        if (x == 527) return ax;
        if (x == 547) return ax + w_pair - w_pair * 22 / 52;
        if (x == 599) return ax + w_pair + gap;
        return -1;
    }
    char pg[4] = {'0', '/', '0', 0};
    int page = g_text_width(pg);
    int gap = (FT_R - page - FT_L - w_mode - w_pair - w_ok) / 3;
    int ax = FT_L + w_mode + gap, ox = ax + w_pair + gap;
    if (x == 397) return FT_L;
    if (x == 527) return ax;
    if (x == 547) return ax + w_pair - w_pair * 22 / 52;   /* second arrow: right part of the pair */
    if (x == 599) return ox;
    return -1;
}

/* bounds of the visible glyph of an ICON2 (its art is not always centred in its box) */
static void icon_ink(const pent_t *e, const uint8_t *d, int *x0, int *y0, int *x1, int *y1)
{
    *x0 = e->w; *y0 = e->h; *x1 = 0; *y1 = 0;
    for (int j = 0; j < e->h; j++)
        for (int i = 0; i < e->w; i++)
            if (d[(j * e->w + i) * 2] > 40) {
                if (i < *x0) *x0 = i;
                if (i >= *x1) *x1 = i + 1;
                if (j < *y0) *y0 = j;
                if (j >= *y1) *y1 = j + 1;
            }
    if (*x1 <= *x0) *x0 = 0, *y0 = 0, *x1 = e->w, *y1 = e->h;
}   /* centre of the active tab chip (TOPBAR) of this page */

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
    if (streq(name, "SELECTBAR_LONG.GPZP")) {
        if (row_k(d->y) >= 0) Y = row_top(row_k(d->y));
        rrect(X, Y, W, PILL_H, R(20), C_ACCENT);
        return 1;
    }
    if (streq(name, "SELECTBAR_MIDD.GPZP")) {
        if (sub_k(d->y) >= 0) Y = sub_top(sub_k(d->y));
        rrect(X, Y, W, SUB_PH, SUB_PH / 2, C_ACCENT);
        return 1;
    }
    if (streq(name, "TOPBAR.GPZP")) {
        /* active tab chip: centred in the header card, tall enough that the icon has room above
         * and below too (TAB_CHIP_H in theme.h) */
        int ch = TS(TAB_CHIP_H), cy = HDR_MID, cx = tab_x(d->x);
        rrect_outline(cx - TS(45) / 2, cy - ch / 2, TS(45), ch, R(20), R(5), C_ACCENT, C_TINT);
        tab_cx = cx;                                /* the active tab icon is centred on this chip */
        ft_has_mode = 0;                            /* a new page starts: footer not seen yet */
        tab_cy = cy;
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
/* preloaded sprites (0x18D34 reads them once, then blits the buffers): draw ours instead */
#define PRE_BACKGROUND (*(const uint16_t *const *)0x194238)   /* BACKGROUND.GPZP */
#define PRE_SELECTBOX  (*(const uint16_t *const *)0x194230)   /* SELECTBOX_SUB.GPZP */

void hk_blit(uint16_t *canvas, const uint16_t *px, fw_desc_t *d, uint32_t mode)
{
    if (!in_window(d->x, d->y)) { fw_blit(canvas, px, d, mode); return; }
    cv = canvas;
    if (px && px == PRE_BACKGROUND && draw_sprite("BACKGROUND.GPZP", d)) return;
    if (px && px == PRE_SELECTBOX && draw_sprite("SELECTBOX_SUB.GPZP", d)) return;
    const uint8_t *data;
    const pent_t *e = asset_t((uint32_t)px, T_ICON2, &data);
    if (e) {
        /* icons keep their old position; the hi-res art is centred on the scaled 32x32 box */
        int X = TX(d->x) + (TS(d->w) - e->w) / 2, Y = TY(d->y) + (TS(d->h) - e->h) / 2;
        int ix0, iy0, ix1, iy1;
        icon_ink(e, data, &ix0, &iy0, &ix1, &iy1);
        if (d->x == 402 && row_k(d->y) >= 0)                                                   /* row icon */
            Y = row_top(row_k(d->y)) + PILL_H / 2 - (iy0 + iy1) / 2;
        else if (d->y >= 381) {                                                                /* footer */
            Y = FTR_MID - (iy0 + iy1) / 2;
            int fx = ft_ink_left(d->x, FT_W_MODE, FT_W_PAIR, FT_W_OK);
            if (fx >= 0) X = fx - ix0;
        } else if (d->y == 190) {                                                               /* header tabs */
            X = tab_x(d->x) - (ix0 + ix1) / 2;
            Y = HDR_MID - (iy0 + iy1) / 2;
        }
        if (mode == 3) {                                                 /* active tab: centred on its chip */
            if (tab_cx >= 0) X = tab_cx - (ix0 + ix1) / 2, Y = tab_cy - (iy0 + iy1) / 2;
            g_icon2(cv, e, data, X, Y, C_TABICO, 0x0000);
        }
        else g_icon2w(cv, e, data, X, Y, mode == 2 ? C_SELTXT : C_TEXT); /* rows: glyph only, dark on the pill */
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

__attribute__((noinline)) static int fallback_text(uint16_t *canvas, fw_text_t *td, uint32_t mode)   /* noinline: audit.py watches it */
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

/* value capture: while set, the item handler's "draw the current value" is recorded, not drawn */
static int cap_on;
static uint16_t cap_id, cap_lang;
static int ycell_ovr = -1;            /* set by hk_row_text: where the label goes */

int hk_text(uint16_t *canvas, fw_text_t *td, uint32_t mode)
{
    if (cap_on) { cap_id = td->id; cap_lang = td->lang; return 0; }
    if (!in_window(td->x, td->y)) return fw_text(canvas, td, mode);
    cv = canvas;
    if (td->lang != 0 || !font_ok()) return fallback_text(canvas, td, mode);
    uint8_t *s = str_load(td->lang, td->id);
    if (!s) return -1;
    draw_text(s, TX(td->x), ycell_ovr >= 0 ? ycell_ovr : TY(td->y), map_color(td->color));
    fw_free(s);
    return 0;
}

/* USB page rows (0x1945D, text at 0x195F8, ids 138 Mass Storage, 139 PC Camera, 140 Charging):
 * stock has no icons there; we add ours (pack keys 'USB0'..'USB2') like the main pages' rows */
#define USB_ICON(id) (0x55534230u + (uint32_t)((id) - 138))
int hk_usb_text(uint16_t *canvas, fw_text_t *td, uint32_t mode)
{
    int k = row_k(td->y);
    if (k < 0 || !in_window(td->x, td->y) || cap_on) return hk_text(canvas, td, mode);
    cv = canvas;
    if (td->id >= 138 && td->id <= 140) {
        const uint8_t *data;
        const pent_t *e = asset_t(USB_ICON(td->id), T_ICON2, &data);
        if (e) {
            int ix0, iy0, ix1, iy1;
            icon_ink(e, data, &ix0, &iy0, &ix1, &iy1);
            int X = TX(402) + (TS(32) - e->w) / 2, Y = row_top(k) + PILL_H / 2 - (iy0 + iy1) / 2;
            g_icon2w(cv, e, data, X, Y, td->color == 0x001F ? C_SELTXT : C_TEXT);
        }
    }
    ycell_ovr = ycell_for(row_top(k) + PILL_H / 2);
    int r = hk_text(canvas, td, mode);
    ycell_ovr = -1;
    return r;
}

/* sub-menu option texts (0x1A390): centred on their slot */
int hk_sub_text(uint16_t *canvas, fw_text_t *td, uint32_t mode)
{
    int k = sub_k(td->y);
    if (k >= 0 && !cap_on) ycell_ovr = ycell_for(sub_top(k) + SUB_PH / 2);
    int r = hk_text(canvas, td, mode);
    ycell_ovr = -1;
    return r;
}

/* Row labels of the main pages (0x19945 at 0x199FE). Draws the label, then asks the firmware's
 * own settings handler 0x1B169(td, action 0) for the item's current value (it would draw the
 * value string over the label: we capture its string id instead) and shows it right-aligned. */
#define fw_item ((int (*)(void *td, uint32_t action, void *st))0x1b169)
int hk_row_text(uint16_t *canvas, fw_text_t *td, uint32_t mode)
{
    int k = row_k(td->y), yc = k >= 0 ? ycell_for(row_top(k) + PILL_H / 2) : TY(td->y);
    if (k >= 0 && !cap_on) ycell_ovr = yc;
    int r = hk_text(canvas, td, mode);
    ycell_ovr = -1;
    if (cap_on || !in_window(td->x, td->y) || td->lang != 0 || !font_ok() || !cfg_get_menu_values()) return r;
    fw_text_t t = *td;
    uint8_t st[16] = {0};
    cap_on = 1; cap_id = td->id;
    fw_item(&t, 0, st);
    cap_on = 0;
    if (cap_id == td->id || cap_lang != 0) return r;  /* no value (or one in another script: Language) */
    uint8_t *label = str_load(td->lang, td->id), *val = str_load(td->lang, cap_id);
    if (label && val) {
        cv = canvas;
        if (text_width(val) > TS(100))             /* "1080FHD 1920X1080" -> "1080FHD" */
            for (uint8_t *q = val; *q; q++)
                if (*q == ' ') { *q = 0; break; }
        int xr = TX(397 + 296) - TS(9), w = text_width(val);   /* inside the selection pill (x 397, w 296) */
        int lx = TX(td->x) + text_width(label);
        if (xr - w > lx + TS(8))                    /* only if it does not touch the label */
            draw_text(val, xr - w, yc, td->color == 0x001F ? C_SELTXT : C_DIM);
    }
    if (label) fw_free(label);
    if (val) fw_free(val);
    return r;
}

int hk_text2(uint16_t *canvas, fw_text2_t *td, uint32_t mode)
{
    if (!in_window(td->x, td->y) || !font_ok()) return fw_text2(canvas, td, mode);
    cv = canvas;
    if (*(volatile uint16_t *)0x16a668 == 115) {     /* Version page (0x1B089): ours, then the stock one */
        const uint8_t *ours = (const uint8_t *)"Custom firmware " MOD_VERSION;
        char vb[48];
        fmt_s(fmt_s(vb, "Stock "), (const char *)td->str);
        const uint8_t *v = (const uint8_t *)vb;
        char ub[64], ob[48], rb[40], mb[48];
        int nx = 0;
        const uint8_t *ex[4];
        if (uvc_info(ub)) ex[nx++] = (const uint8_t *)ub;   /* facts from the last PC camera session */
        if (off_info(ob)) ex[nx++] = (const uint8_t *)ob;   /* why it last powered off */
        if (rec_info(rb)) ex[nx++] = (const uint8_t *)rb;   /* why the last recordings stopped */
        mem_info(mb); ex[nx++] = (const uint8_t *)mb;       /* free memory (features/memstat.c) */
        int pitch = TS(136) / (nx + 1);               /* lines spread over the card, closer when there are many */
        if (pitch > TS(36)) pitch = TS(36);
        int top = TY(226) + TS(160) / 2 - pitch * (nx + 1) / 2;
        draw_text(ours, TX(439) + (TS(256) - text_width(ours)) / 2, ycell_for(top), C_TEXT);
        draw_text(v, TX(439) + (TS(256) - text_width(v)) / 2, ycell_for(top + pitch), C_DIM);
        for (int i = 0; i < nx; i++)
            draw_text(ex[i], TX(439) + (TS(256) - text_width(ex[i])) / 2, ycell_for(top + pitch * (2 + i)), C_DIM);
        return 0;
    }
    /* footer page number: centred on the footer band like the footer icons */
    int foot = td->y >= 370;
    int yc = foot ? ycell_for(FTR_MID) : TY(td->y);
    int x = foot ? FT_R - text_width((const uint8_t *)td->str) : TX(td->x);   /* page number: right edge */
    draw_text((const uint8_t *)td->str, x, yc, map_color(td->color));
    return 0;
}

/* ------------------------------------------------------------------ date / time editor (0x1A98D)
 * Stock draws 3 lines in a card (old 439,226 256x160): the date "2000 / 00 / 00" (0x1AB18),
 * the time "00 : 00 : 00" (0x1AB30) and the date format in 2 pieces "YY" + "/MM/DD"
 * (0x1AB4E, 0x1AB6E); then for the selected field a chip (YEAR/DAY_SELECTBAR), two arrow images
 * and the field again in blue (0x1AC42 / 0x1AD84), all at x positions computed for its 11-px
 * font. We lay the lines out ourselves (centred, digits on a fixed pitch), find the selected
 * field in its line by text and stock position, and draw chip + arrows at our position. */
#define DT_X0 439
#define DT_Y0 226
#define DT_W  256
#define DT_H  160
#define DT_CW 11                      /* stock character advance in these lines */
typedef struct { int sy; int sx[3]; int off[3]; int np; int px; char s[32]; } dtline_t;
static dtline_t dtl[3];

/* tabular text where spaces count double: the fields stand apart enough for the chip */
static int dt_text_n(const char *s, int n, int x, int base, uint16_t c, int draw)
{
    for (; *s && n != 0; s++, n--) {
        x = g_text_tab_n(cv, s, 1, x, base, c, draw);
        if (*s == ' ') x = g_text_tab_n(cv, s, 1, x, base, c, 0);
    }
    return x;
}

static int dt_line(int sy) { return sy < 280 ? 0 : sy < 320 ? 1 : 2; }       /* stock y 251 / 296 / 341 */
static int dt_mid(int k) { return TY(DT_Y0) + TS(DT_H) * (k + 1) / 4; }       /* our line centres */
static int dt_base(int k) { return dt_mid(k) + font_ascent() * 36 / 100; }

static void dt_draw_line(int k)
{
    dtline_t *l = &dtl[k];
    int w = dt_text_n(l->s, -1, 0, 0, 0, 0);
    l->px = TX(DT_X0) + (TS(DT_W) - w) / 2;
    dt_text_n(l->s, -1, l->px, dt_base(k), C_TEXT, 1);
}

int hk_dt_text(uint16_t *canvas, fw_text2_t *td, uint32_t mode)
{
    if (!font_ok()) return fw_text2(canvas, td, mode);
    cv = canvas;
    int k = dt_line(td->y);
    dtline_t *l = &dtl[k];
    int n = 0;
    while (td->str[n] && n < 30) n++;
    if (k < 2 || l->sy != td->y || l->np >= 3 || td->x <= l->sx[l->np ? l->np - 1 : 0]) {
        l->np = 0; l->s[0] = 0;                       /* new line (or the format line restarts) */
    } else {
        /* a further piece of the format line: erase the line drawn so far, redraw it whole */
        int w = dt_text_n(l->s, -1, 0, 0, 0, 0);
        g_fill(cv, l->px - 2, dt_mid(k) - font_ascent(), w + 4, font_ascent() * 2, C_CARD, 16);
    }
    int at = 0;
    while (l->s[at]) at++;
    l->sy = td->y;
    l->sx[l->np] = td->x;
    l->off[l->np] = at;
    l->np++;
    for (int i = 0; i < n && at < 31; i++) l->s[at++] = (char)td->str[i];
    l->s[at] = 0;
    dt_draw_line(k);
    return 0;
}

static void chevron(int cx, int cy, int dir, uint16_t c)      /* dir -1 up, +1 down */
{
    int a = TS(5) * 16, h = TS(3) * 16, t = 40;
    g_line16(cv, cx * 16 - a, cy * 16 - dir * h, cx * 16, cy * 16 + dir * h, t, c, 16);
    g_line16(cv, cx * 16, cy * 16 + dir * h, cx * 16 + a, cy * 16 - dir * h, t, c, 16);
}

int hk_dt_sel(uint16_t *canvas, fw_text2_t *td, uint32_t mode)
{
    if (!font_ok()) return fw_text2(canvas, td, mode);
    cv = canvas;
    int k = dt_line(td->y);
    dtline_t *l = &dtl[k];
    const char *f = (const char *)td->str;
    int n = 0;
    while (f[n]) n++;
    /* where is the field in the line: the matching position closest to the stock x */
    int best = -1, bd = 1 << 30;
    for (int p = 0; p < l->np; p++) {
        int lim = p + 1 < l->np ? l->off[p + 1] : (int)sizeof(l->s);
        for (int i = l->off[p]; l->s[i] && i < lim; i++) {
            int j = 0;
            while (j < n && l->s[i + j] == f[j]) j++;
            if (j < n) continue;
            int d = l->sx[p] + (i - l->off[p]) * DT_CW - td->x;
            if (d < 0) d = -d;
            if (d < bd) bd = d, best = i;
        }
    }
    if (k == 2 && l->s[0]) { best = 0; n = 0; while (l->s[n]) n++; }  /* format: the whole format is the choice */
    if (best < 0) return fw_text2(canvas, td, mode);
    int x0 = dt_text_n(l->s, best, l->px, 0, 0, 0);
    int x1 = dt_text_n(l->s + best, n, x0, 0, 0, 0);
    int asc = font_ascent(), pad = TS(3), ch = asc * 17 / 10;
    int top = dt_mid(k) - ch / 2;
    g_rrect(cv, x0 - pad, top, x1 - x0 + 2 * pad, ch, TS(5), C_ACCENT, 16);
    dt_text_n(l->s + best, n, x0, dt_base(k), C_SELTXT, 1);
    int cx = (x0 + x1) / 2;
    chevron(cx, top - TS(6), -1, C_ACCENT);
    chevron(cx, top + ch + TS(6), 1, C_ACCENT);
    return 0;
}

/* the stock chip and arrow images of the date editor: drawn by hk_dt_sel instead */
int hk_dt_chip(const char *name, uint16_t *canvas, fw_desc_t *d, uint32_t mode)
{
    (void)name; (void)canvas; (void)d; (void)mode;
    return 0;
}
void hk_dt_arrow(uint16_t *canvas, const uint16_t *px, fw_desc_t *d, uint32_t mode)
{
    (void)canvas; (void)px; (void)d; (void)mode;
}

/* layout callers (right-aligned titles, centred options) use measure: answer in old units */
int hk_measure(fw_text_t *td, uint16_t *wh)
{
    if (td->lang != 0 || !font_ok()) return fw_measure(td, wh);
    uint8_t *s = str_load(td->lang, td->id);
    if (!s) return -1;
    int w = text_width(s);
    fw_free(s);
    wh[0] = (uint16_t)((w * SC_DEN + SC_NUM - 1) / SC_NUM + 2);
    wh[1] = 21;
    return 0;
}

/* ------------------------------------------------------------------ USB mode screen
 * After picking Mass Storage / PC Camera, 0x18F25 fills the whole frame with 0x1F1F (blue), then
 * draws the mode name centred (text at 0x18FD0, ids 138/139) and posts it as a plain frame
 * (type 4: no OSD). We repaint the frame and draw a card: icon, mode name, hint. */
int hk_usbmode(uint16_t *canvas, fw_text_t *td, uint32_t mode)
{
    if (td->lang != 0 || !font_ok() || td->id < 138 || td->id > 140) return fw_text(canvas, td, mode);
    uint8_t *s = str_load(td->lang, td->id);
    if (!s) return fw_text(canvas, td, mode);
    cv = canvas;
    fill(0, 0, FB_W, FB_H, C_BG);
    int asc = font_ascent();
    const char *hint = td->id == 139 ? "Video is sent to the computer" : "Files are open on the computer";
    int tw = text_width(s), hw = g_text_width(hint);
    const uint8_t *data;
    const pent_t *e = asset_t(USB_ICON(td->id), T_ICON2, &data);
    int t = e ? e->h + asc : asc;                          /* icon tile (or a gap) */
    int w = (tw > hw ? tw : hw) + asc * 6, h = t + asc * 8;
    if (w < 360) w = 360;
    int x = (FB_W - w) / 2, y = (FB_H - h) / 2;
    g_rrect_outline(cv, x, y, w, h, 24, 2, C_TRACK, C_CARD);
    int ty = y + asc * 2;
    if (e) {                                               /* round tile behind the glyph */
        g_rrect(cv, (FB_W - t) / 2, ty, t, t, t / 2, C_TINT, 16);
        g_icon2w(cv, e, data, (FB_W - e->w) / 2, ty + asc / 2, C_TABICO);
    }
    ty += t + asc * 2;
    g_text(cv, (const char *)s, (FB_W - tw) / 2, ty, C_TEXT, 16);
    g_text(cv, hint, (FB_W - hw) / 2, ty + asc * 2, C_DIM, 16);
    fw_free(s);
    return 0;
}

/* ------------------------------------------------------------------ our own menu pages (menu.c)
 * Drawn with the same skin, in the stock coordinate language, so the look is exactly the one
 * above: header card with tab chips and title, 4 rows per screen, footer with page number. */
#include "menu.h"
#define fw_lang() ((int)(*(const volatile uint8_t *)0x193b6c) - 1)

uint8_t *skin_str(uint16_t id) { return str_load((uint32_t)fw_lang(), id); }
int skin_lang(void) { return fw_lang(); }

static void skin_row_custom(int k, const char *label, const char *value, int sel)
{
    int yc = ycell_for(row_top(k) + PILL_H / 2);
    draw_text((const uint8_t *)label, TX(439), yc, sel ? C_SELTXT : C_TEXT);
    if (!value || !cfg_get_menu_values()) return;
    char shortv[24];
    if (g_text_width(value) > TS(100)) {          /* "1080FHD 1920X1080" -> "1080FHD", as stock rows */
        int i = 0;
        while (value[i] && value[i] != ' ' && i < 23) { shortv[i] = value[i]; i++; }
        shortv[i] = 0;
        if (value[i] == ' ' && value[i + 1] != '(') value = shortv;
    }
    int xr = TX(397 + 296) - TS(9), w = g_text_width(value);
    if (xr - w > TX(439) + g_text_width(label) + TS(8))
        draw_text((const uint8_t *)value, xr - w, yc, sel ? C_SELTXT : C_DIM);
}

void skin_page(uint16_t *canvas, const skin_page_t *p)
{
    cv = canvas;
    if (!font_ok()) return;
    int lang = fw_lang();
    /* header: active tab chip, tab icons, title right-aligned (stock x = 692 - width + 2, y 203) */
    for (int t = 0; t < p->ntabs; t++) {
        int x = 397 + 58 * t;
        if (t == p->active) { fw_desc_t c = {48, 39, 0x8C71, (uint16_t)x, 190}; draw_sprite("TOPBAR.GPZP", &c); }
        fw_desc_t d = {32, 32, 0x8C71, (uint16_t)(x + 8), 190};
        hk_blit(cv, (const uint16_t *)p->tab_icon[t], &d, t == p->active ? 3 : 1);
    }
    const uint8_t *title = (const uint8_t *)p->title;
    uint8_t *tl = 0;
    if (!title && p->title_id) title = tl = str_load((uint32_t)lang, p->title_id);
    if (title) {
        int ow = (text_width(title) * SC_DEN + SC_NUM - 1) / SC_NUM + 2;
        draw_text(title, TX(692 - ow + 2), TY(203), C_TEXT);
    }
    if (tl) fw_free(tl);
    /* footer: MODE+back, up, down, OK, then the page number */
    static const uint32_t ficon[4] = {0x14752c, 0x146d2c, 0x14652c, 0x144d2c};
    static const uint16_t fx[4] = {397, 527, 547, 599};
    for (int i = 0; i < 4; i++) {
        fw_desc_t d = {(uint16_t)(i ? 32 : 64), 32, 0x8C71, fx[i], 386};
        hk_blit(cv, (const uint16_t *)ficon[i], &d, 1);
    }
    int first = p->sel > 0 ? p->sel & ~3 : 0;
    char pg[4] = {(char)('0' + first / 4 + 1), '/', (char)('0' + (p->nrows + 3) / 4), 0};
    fw_text2_t pt = {0xFFFF, 0, 661, 391, 0x400, 600, pg};
    if (p->pageno) hk_text2(cv, &pt, 2);
    /* rows */
    for (int k = 0; k < 4 && first + k < p->nrows; k++) {
        const skin_row_t *r = &p->rows[first + k];
        int on = p->sel >= 0 && first + k == p->sel;
        if (on) { fw_desc_t b = {296, 40, 0x8C71, 397, (uint16_t)(230 + 40 * k)}; draw_sprite("SELECTBAR_LONG.GPZP", &b); }
        if (r->icon) {
            fw_desc_t d = {32, 32, 0x8C71, 402, (uint16_t)(233 + 40 * k)};
            hk_blit(cv, (const uint16_t *)r->icon, &d, on ? 2 : 1);
        }
        if (r->label) skin_row_custom(k, r->label, r->value, on);
        else {
            fw_text_t td = {(uint16_t)(on ? 0x001F : 0xFFFF), 0, 439, (uint16_t)(240 + 40 * k), 0x400, 600,
                            (uint16_t)lang, r->id, 0};
            hk_row_text(cv, &td, 2);
        }
    }
}

/* option card for our own items (stock look: card 439,226 256x160, bar 459 216x32, 4 slots) */
void skin_options(uint16_t *canvas, const char *const *opts, int n, int sel)
{
    cv = canvas;
    if (!font_ok()) return;
    fw_desc_t c = {256, 160, 0x8C71, 439, 226};
    draw_sprite("SELECTBOX_SUB.GPZP", &c);
    int first = sel & ~3;
    for (int k = 0; k < 4 && first + k < n; k++) {
        int on = first + k == sel;
        if (on) { fw_desc_t b = {216, 32, 0x8C71, 459, (uint16_t)(230 + 40 * k)}; draw_sprite("SELECTBAR_MIDD.GPZP", &b); }
        const uint8_t *s = (const uint8_t *)opts[first + k];
        draw_text(s, TX(439) + (TS(256) - text_width(s)) / 2, ycell_for(sub_top(k) + SUB_PH / 2), on ? C_SELTXT : C_TEXT);
    }
}
