/* Debug overlay (only in builds made with -DDEBUG_OVERLAY): one line at the bottom of every
 * frame, to see on the device which task stops.
 *   st   app state (0x1941C0)          rdy  menu ready flag (0x194234)
 *   k    key events seen by our wrapper  in/out  stock key handlers entered / returned
 *   sw   keys we swallowed               last key (index, event, hold time)
 *   f    frames shown (display task alive if it moves)
 *   mt   our menu: tab, row, option card */
#include "mod.h"

extern volatile uint32_t dbg_keys, dbg_orig_in, dbg_orig_out, dbg_last_key, dbg_swallowed, dbg_dropped;
void menu_debug(int *tab, int *row, int *own);

#ifdef DEBUG_OVERLAY
static char *hx(char *p, uint32_t v, int n) { for (int i = n - 1; i >= 0; i--) *p++ = "0123456789ABCDEF"[(v >> (4 * i)) & 15]; return p; }
static char *dec(char *p, uint32_t v) { char t[10]; int n = 0; do t[n++] = (char)('0' + v % 10); while (v /= 10); while (n) *p++ = t[--n]; return p; }
static char *str(char *p, const char *s) { while (*s) *p++ = *s++; return p; }

#endif

static void frame(uint16_t *fb, int state)
{
    (void)state;
#ifdef DEBUG_OVERLAY
    if (!font_ok()) return;
    char b[120], *p = b;
    int tab, row, own;
    menu_debug(&tab, &row, &own);
    p = str(p, "st "); p = hx(p, *(volatile uint16_t *)0x1941c0, 3);
    p = str(p, " rdy "); p = dec(p, *(volatile uint8_t *)0x194234);
    p = str(p, " k "); p = dec(p, dbg_keys);
    p = str(p, " in "); p = dec(p, dbg_orig_in);
    p = str(p, " out "); p = dec(p, dbg_orig_out);
    p = str(p, " sw "); p = dec(p, dbg_swallowed);
    p = str(p, " dr "); p = dec(p, dbg_dropped);
    p = str(p, " last "); p = hx(p, dbg_last_key, 4);
    p = str(p, " f "); p = dec(p, sys_frames());
    p = str(p, " mt "); p = dec(p, (uint32_t)tab); *p++ = '/'; p = dec(p, (uint32_t)row); *p++ = '/'; p = dec(p, (uint32_t)own);
    *p = 0;
    int asc = font_ascent(), w = g_text_width(b) + asc * 2, h = asc * 2;
    g_fill(fb, (FB_W - w) / 2, FB_H - h - 4, w, h, C_BLACK, 16);
    g_text(fb, b, (FB_W - w) / 2 + asc, FB_H - 4 - h / 2 + asc * 36 / 100, C_WHITE, 16);
#else
    (void)fb;
#endif
}

const feature_t feat_debug = { "debug", 0, frame, 0 };
