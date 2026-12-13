/* Live-view status icons (battery, SD card, mode, record, play/pause...) at full resolution.
 *
 * The stock OSD is 81 slots drawn by 0x5D9C on every live frame (called from 0x81BC at 0x82E4):
 *   desc   0x120064 + 12*i  {u16 w, h; u32 key; u16 x, y}   (positions on the 1024x600 frame)
 *   image  [0x120430 + 4*i] (the firmware swaps the pointer: battery level, SD state, mode...)
 *   shown  bit i of the words at 0x169D48+0x18; slot 10 (record dot) blinks with bit 0 of 0x169D56.
 * We replace that call: same slots, same visibility, but known images are drawn from the asset
 * pack (colour icons with a halo, 1.5x) and placed by scaling their distance to the nearest edge,
 * so the layout keeps its shape. Unknown images are drawn exactly like the stock code.
 * Setting CFG_OSD: 0 hi-res, 1 stock, 2 hidden. */
#include "features/mod.h"
#include "fwui.h"

#define fw_osd_draw ((void (*)(uint16_t *fb))0x5d9d)
#define OSD_DESC ((const fw_desc_t *)0x120064)
#define OSD_IMG ((const uint16_t *const *)0x120430)
#define OSD_BITS ((const volatile uint32_t *)(0x169d48 + 0x18))
#define OSD_BLINK (*(const volatile uint8_t *)(0x169d48 + 0xe))
#define N_SLOTS 81

/* One margin for everything in the live-view corners and along its edges: icons, the time /
 * date pill, the resolution badge. For icons it is the visible glyph that sits at the margin:
 * the pack gives each icon's transparent border (assetpack.py, pent_t.extra). */
#define EDGE      18

/* new position of a stock slot (p, size sz) drawn n px wide on an axis of length len.
 * Edge groups keep their stock spacing (x1.5) but start at the common margin: stock put the
 * mode icon 20 px from the left, the left column 5, the battery 18 from the right... */
static int place_edge(int p, int sz, int n, int len, int near0, int nearend, int in0, int inend)
{
    int c = p + sz / 2;
    if (c < len / 3) { int d = p - near0; return EDGE - in0 + (d > 0 ? d * 3 / 2 : 0); }
    if (c > len - len / 3) { int d = (len - p - sz) - nearend; return len - EDGE + inend - n - (d > 0 ? d * 3 / 2 : 0); }
    return c - n / 2 + (c - len / 2) / 2;
}

/* new position of a 32-px slot drawn n px wide, on an axis of length len */
static int place(int p, int sz, int n, int len)
{
    int c = p + sz / 2;
    if (c < len / 3) return p * 3 / 2;                               /* near the start: scale from 0 */
    if (c > len - len / 3) return len - (len - p - sz) * 3 / 2 - n;  /* near the end: scale from len */
    return c - n / 2 + (c - len / 2) / 2;                            /* middle: scale from the centre */
}

static void stock_slot(uint16_t *fb, const fw_desc_t *d, const uint16_t *img)
{
    for (int j = 0; j < d->h; j++)
        for (int i = 0; i < d->w; i++) {
            uint16_t v = img[j * d->w + i];
            int x = d->x + i, y = d->y + j;
            if (v != d->key && (unsigned)x < FB_W && (unsigned)y < FB_H) fb[y * FB_W + x] = v;
        }
}

static void osd_draw(uint16_t *fb);
uint32_t osd_ms;                                     /* time spent drawing, for the perf line (sdk/system.c) */
void hk_osd(uint16_t *fb)
{
    uint32_t t = sys_ticks();
    osd_draw(fb);
    osd_ms += sys_ticks() - t;
}
static void osd_draw(uint16_t *fb)
{
    int mode = cfg_get(CFG_OSD);
    if (mode == 1) { fw_osd_draw(fb); return; }
    if (mode == 2) return;
    int assist = 0;
    for (int i = 0; i < N_SLOTS; i++) {
        if (!(OSD_BITS[i >> 5] & (1u << (i & 31)))) continue;
        if (i == 10) continue;                  /* record dot: shown in the timer pill instead */
        if (i >= 24 && i <= 27) { assist = 1; continue; }   /* Line Assist: 4 line images -> AA lines */
        const fw_desc_t *d = &OSD_DESC[i];
        const uint16_t *img = OSD_IMG[i];
        if (!d->h || !d->w || !img) continue;
        const uint8_t *data;
        const pent_t *e = asset_t((uint32_t)img, T_ICONC, &data);
        if (e) {
            /* stock edge offsets: x 20 (mode) / 5 (left column), right 18 (battery, SD);
             * y 10 (top row) / bottom 15 (battery) */
            int in = e->extra;
            int px = place_edge(d->x, d->w, e->w, FB_W, d->x >= 20 ? 20 : 5, 18, in & 15, in >> 8 & 15);
            int py = place_edge(d->y, d->h, e->h, FB_H, d->y >= 10 ? 10 : 0, 15, in >> 4 & 15, in >> 12 & 15);
            g_iconc(fb, e, data, px, py, 16);
            continue;
        }
        stock_slot(fb, d, img);
    }
    if (assist) {                               /* stock Line Assist: centre lines across the frame */
        g_vline16(fb, FB_W / 2 * 16, 0, FB_H - 1, 48, C_HALO, A_HALO - 2);
        g_hline16(fb, 0, FB_W - 1, FB_H / 2 * 16, 48, C_HALO, A_HALO - 2);
        g_vline16(fb, FB_W / 2 * 16, 0, FB_H - 1, 20, C_LINE, 10);
        g_hline16(fb, 0, FB_W - 1, FB_H / 2 * 16, 20, C_LINE, 10);
    }
}

/* ------------------------------------------------------------------ timer and date stamp
 * Stock: 0x73D4(fb, u8 t[3] = h,m,s, x, y, red) draws the recording timer with 8-px bitmap digits
 * (called at 0x82C2, top centre); 0x7E38(fb) draws the date/time stamp per mode
 * [0x169D48+0x11C] (1 date + time bottom left, 2 time, 3 two lines on the right) from the RTC
 * (0x450A0 fills {sec, min, hour, mday, mon, year} as int32) in the date format of setting
 * 0x193B6C+0x35 (0 Y/M/D, 1 D/M/Y, 2 M/D/Y). We draw both with the UI font on a dark pill. */
#define fw_timer   ((void (*)(uint16_t *, const uint8_t *, int, int, int))0x73d5)
#define fw_stamp   ((void (*)(uint16_t *))0x7e39)
#define fw_rtc_get ((void (*)(int32_t *tm))0x450a1)
#define fw_file_time ((void (*)(int32_t *tm))0x15c81)   /* playback: date of the shown file, same layout */
#define STAMP_MODE (*(const volatile uint32_t *)(0x169d48 + 0x11c))
#define DATE_FMT   (*(const volatile uint8_t *)(0x193b6c + 0x35))
#define C_REC      RGB(255, 92, 108)

static char *two(char *p, int v)
{
    *p++ = (char)('0' + v / 10 % 10);
    *p++ = (char)('0' + v % 10);
    *p = 0;
    return p;
}

static void pill_text(uint16_t *fb, const char *s, int x, int y, int dot)
{
    int asc = font_ascent(), h = asc * 2;
    int w = g_text_tab(fb, s, 0, 0, 0, 0) + (dot ? asc : 0);
    g_rrect(fb, x, y, w + asc * 2, h, h / 2, C_BG, 11);
    int tx = x + asc;
    if (dot) {                                    /* 1 = red dot, 2 = its blink-off phase (space kept) */
        if (dot == 1) g_circle16(fb, (tx + asc / 3) * 16 + 8, (y + h / 2) * 16 + 8, asc * 16 * 3 / 10, 0, C_REC, 16);
        tx += asc;
    }
    g_text_tab(fb, s, tx, y + h / 2 + asc * 36 / 100, C_TEXT, 1);
}

/* A stop takes 0.4-2.8 s on the device (the app task handles the message late while recording,
 * then the encoder, audio and file close). From the accepted press until the timer stops being
 * drawn red, the pill reads "Saving...", then "Saved!" for 2 s. Whether a press stops a recording
 * goes by what the screen shows (the timer drawn red in the last second): the flag 0x16A3A8 stays
 * set for a while after a stop, and the next OK (a start) showed "Saving..." (device). */
static volatile uint32_t stop_at, red_at, saved_at;
static volatile uint8_t stop_on, red_last, saved_on;
void rec_stop_mark(void)
{
    uint32_t now = sys_ticks();
    if (red_last && now - red_at < 1000 && *(volatile uint16_t *)0x1941c0 == 0x100)
        stop_at = now, stop_on = 1;
}
__attribute__((used)) int rec_stopping(void) { return stop_on; }
__attribute__((used)) int rec_saved(void) { return saved_on && sys_ticks() - saved_at < 2000; }

void hk_timer(uint16_t *fb, const uint8_t *t, int x, int y, int red)
{
    int mode = cfg_get(CFG_OSD);
    if (mode == 1 || !font_ok()) { fw_timer(fb, t, x, y, red); return; }
    if (mode == 2) return;
    /* video mode, not recording: stock shows the loop-recording segment length there (00:10:00,
     * the fallback with loop recording off), which means nothing on a microscope: nothing shown.
     * Playback keeps its position timer. */
    if (*(volatile uint16_t *)0x1941c0 == 0x100) {
        uint32_t now = sys_ticks();
        red_last = (uint8_t)(red != 0); red_at = now;
        if (stop_on && now - stop_at > 10000) stop_on = 0;          /* never stuck */
        if (stop_on && !red) stop_on = 0, saved_on = 1, saved_at = now;
        if (red && !stop_on) saved_on = 0;        /* a new recording: no "Saved!" */
        if (stop_on || rec_saved() || !red) return;   /* the pill: rec_pill_frame */
    }
    char s[12], *p = s;
    p = two(p, t[0]); *p++ = ':'; p = two(p, t[1]); *p++ = ':'; p = two(p, t[2]);
    int asc = font_ascent();
    int w = g_text_tab(fb, s, 0, 0, 0, 0) + asc * (red ? 3 : 2);   /* the dot's space only with the dot */
    (void)y;                                      /* top centre, at the common edge margin */
    pill_text(fb, s, (FB_W - w) / 2, EDGE, red ? (!(OSD_BLINK & 1) ? 1 : 2) : 0);
}

/* "Saving..." / "Saved!" are drawn on every frame (features list), not from the timer call: the
 * stock OSD skips the timer for a moment during a stop (neither of its two flags set at 0x82AA),
 * and "Saving..." vanished before "Saved!" (device). */
static void rec_pill_frame(uint16_t *fb, int st)
{
    if (!st || *(volatile uint16_t *)0x1941c0 != 0x100) return;
    int mode = cfg_get(CFG_OSD);
    if (mode == 1 || mode == 2 || !font_ok()) return;
    if (stop_on && sys_ticks() - stop_at > 10000) stop_on = 0;     /* never stuck */
    const char *msg = stop_on ? "Saving..." : rec_saved() ? "Saved!" : 0;
    if (!msg) return;
    int w = g_text_tab(fb, msg, 0, 0, 0, 0) + font_ascent() * 2;
    pill_text(fb, msg, (FB_W - w) / 2, EDGE, 0);
}
const feature_t feat_recpill = { "recpill", 0, rec_pill_frame, 0 };

void hk_stamp(uint16_t *fb)
{
    int mode = cfg_get(CFG_OSD), m = STAMP_MODE;
    if (mode == 1 || m < 1 || m > 3 || !font_ok()) { fw_stamp(fb); return; }
    if (mode == 2) return;
    /* live view: shown as the date stamp setting of the mode says (the stock always showed it).
     * Video: byte 0x12 (0 off, 1 on). Photo: byte 0x34 (0 off, 1 date, 2 date and time). */
    int only_date = 0;
    if (m != 3) {
        uint16_t st = *(volatile uint16_t *)0x1941c0;
        uint8_t v = *(volatile uint8_t *)(0x193b6c + (st == 0x101 ? 0x34 : 0x12));
        if ((st == 0x100 || st == 0x101) && v == 0) return;
        only_date = st == 0x101 && v == 1;
    }
    int32_t tm[8];
    if (m == 3) fw_file_time(tm); else fw_rtc_get(tm);
    int year = tm[5], mon = tm[4], day = tm[3];
    char s[32], *p = s;
    if (m != 2) {
        int a = year, b = mon, c = day;                 /* 0: Y/M/D */
        if (DATE_FMT == 1) a = day, b = mon, c = year;  /* D/M/Y */
        if (DATE_FMT == 2) a = mon, b = day, c = year;  /* M/D/Y */
        p = a > 99 ? fmt_u(p, (uint32_t)a) : two(p, a); *p++ = '/';
        p = b > 99 ? fmt_u(p, (uint32_t)b) : two(p, b); *p++ = '/';
        p = c > 99 ? fmt_u(p, (uint32_t)c) : two(p, c);
        if (!only_date) p = fmt_s(p, "  ");
    }
    if (!only_date) {
        p = two(p, tm[2]); *p++ = ':'; p = two(p, tm[1]);
        if (m != 3) { *p++ = ':'; p = two(p, tm[0]); }
    }
    int asc = font_ascent();
    if (m == 3) {                     /* playback: the file's date, right side above the battery */
        int w = g_text_tab(fb, s, 0, 0, 0, 0) + asc * 2;
        pill_text(fb, s, FB_W - EDGE - w, 522 - asc * 2, 0);
        return;
    }
    pill_text(fb, s, EDGE, FB_H - EDGE - asc * 2, 0);
}


/* ------------------------------------------------------------------ text badges
 * The state tasks show texts on the live view (resolution, playback speed, counters...) as
 * "string images": 0x13260 / 0x132C0 malloc a w*h buffer, fill it with the key colour, draw the
 * text into it with the stock font (0x154E0 by string id at 0x13296, 0x15564 raw at 0x132F4)
 * and register it (message 0x53000000) in one of 5 records at 0x169D78
 * {u8 used; u16 w, h; u16 *img; u16 x, y} that 0x5FEC (called at 0x82EA) blits on every frame.
 * We remember which text went into which buffer, and draw the records ourselves: the same
 * text in our font on a dark pill, placed like the status icons. Unknown buffers: stock pixels. */
#define fw_dyn_draw ((void (*)(uint16_t *fb))0x5fed)
#define DYN ((volatile uint8_t *)0x169d78)
#define N_DYN 5
const char *str_override(uint32_t lang, uint32_t id);

typedef struct { const void *buf; uint16_t color; char s[24]; } dyntext_t;
static dyntext_t dyn[8];
static int dyn_next;

static void dyn_remember(const void *buf, const char *s, uint16_t color)
{
    dyntext_t *d = 0;
    for (int i = 0; i < 8; i++) if (dyn[i].buf == buf) d = &dyn[i];
    if (!d) d = &dyn[dyn_next++ & 7];
    d->buf = 0;                                     /* not usable while it changes */
    int n = 0;
    for (; s[n] && n < 23; n++) d->s[n] = (char)((uint8_t)s[n] < 128 ? s[n] : '?');
    d->s[n] = 0;
    d->color = color;
    d->buf = buf;
}

int hk_dyn_text(uint16_t *buf, fw_text_t *td, uint32_t mode)          /* 0x13296: text by id */
{
    const char *o = str_override(td->lang, td->id);
    if (o) dyn_remember(buf, o, td->color);
    else if (td->lang == 0) {
        uint8_t *p = fw_string_load(td->lang, td->id);
        if (p) { dyn_remember(buf, (const char *)p, td->color); fw_free(p); }
    }
    return fw_text(buf, td, mode);
}

int hk_dyn_text2(uint16_t *buf, fw_text2_t *td, uint32_t mode)        /* 0x132F4: raw string */
{
    if (td->str) dyn_remember(buf, td->str, td->color);
    return fw_text2(buf, td, mode);
}

static const dyntext_t *dyn_find(const void *buf)
{
    for (int i = 0; i < 8; i++) if (dyn[i].buf && dyn[i].buf == buf) return &dyn[i];
    return 0;
}

void hk_dynosd(uint16_t *fb)
{
    int mode = cfg_get(CFG_OSD);
    if (mode == 1 || !font_ok()) { fw_dyn_draw(fb); return; }
    if (mode == 2) return;
    int asc = font_ascent(), h = asc * 2;
    int used[N_DYN][2], nu = 0;                     /* placed pills (x, y): keep them apart */
    for (int i = 0; i < N_DYN; i++) {
        volatile uint8_t *r = DYN + 16 * i;
        if (!r[0]) continue;
        int w = *(volatile uint16_t *)(r + 2), hh = *(volatile uint16_t *)(r + 4);
        const uint16_t *img = *(const uint16_t *const volatile *)(r + 8);
        int x = *(volatile uint16_t *)(r + 0xc), y = *(volatile uint16_t *)(r + 0xe);
        const dyntext_t *t = dyn_find(img);
        if (t && t->s[0]) {
            int tw = g_text_tab(fb, t->s, 0, 0, 0, 0), pw = tw + asc * 2;
            int c = x + w / 2, px;
            if (c > FB_W * 2 / 3) px = FB_W - EDGE - pw;            /* right column */
            else if (c < FB_W / 3) px = EDGE;                       /* left column */
            else px = place(x, w, pw, FB_W);
            int py = place(y, hh, h, FB_H);
            if (py < EDGE) py = EDGE;
            for (int k = 0; k < nu; k++)                            /* below a pill it would touch */
                if (py < used[k][1] + h + 6 && py + h + 6 > used[k][1] && (px < FB_W / 2) == (used[k][0] < FB_W / 2))
                    py = used[k][1] + h + 6;
            used[nu][0] = px; used[nu][1] = py; nu++;
            g_rrect(fb, px, py, pw, h, h / 2, C_BG, 11);
            g_text_tab(fb, t->s, px + asc, py + h / 2 + asc * 36 / 100,
                       t->color == 0xFFFF || t->color == 0 ? C_TEXT : t->color, 1);
            continue;
        }
        if (!img) continue;
        const uint8_t *data;                        /* a stock icon we redrew (playback OK pill...) */
        const pent_t *e = asset_t((uint32_t)img, T_ICONC, &data);
        if (e) {
            g_iconc(fb, e, data, place(x, w, e->w, FB_W), place(y, hh, e->h, FB_H), 16);
            continue;
        }
        /* unknown: the stock pixels, 1:1 */
        for (int j = 0; j < hh; j++)
            for (int k = 0; k < w; k++) {
                uint16_t v = img[j * w + k];
                int X = x + k, Y = y + j;
                if (v != 0x8c71 && v != 0x8c80 && (unsigned)X < FB_W && (unsigned)Y < FB_H) fb[Y * FB_W + X] = v;
            }
    }
}

/* ------------------------------------------------------------------ message boxes
 * Short messages ("Please insert SD card", "SD card full", "Battery low", "Protected"...):
 * 0x13064(string id, colour) and 0x13130 render the text with the stock font into a buffer
 * (text at 0x130E6 / 0x131E0), send it with message 0x50000000 (0x6B04: mode 3 at +0x28,
 * {w, h, img} at +0x84) and 0x60F4 blits it at the screen centre with 0x6038 (at 0x65E2).
 * We remember the text (same table as the badges) and draw a card in our font instead. */
typedef void (*blitfn_t)(uint16_t *fb, const uint16_t *img, void *desc);

static void msgbox(uint16_t *fb, const uint16_t *img, void *desc, blitfn_t stock)
{
    int mode = cfg_get(CFG_OSD);
    const dyntext_t *t = dyn_find(img);
    if (mode == 1 || !t || !t->s[0] || !font_ok()) { stock(fb, img, desc); return; }
    int asc = font_ascent();
    int tw = g_text_width(t->s), w = tw + asc * 4, h = asc * 3;
    if (w > FB_W - 64) w = FB_W - 64;
    int x = (FB_W - w) / 2, y = (FB_H - h) / 2;
    g_rrect(fb, x - 2, y - 2, w + 4, h + 4, 20, C_TRACK, 16);       /* hairline edge */
    g_rrect(fb, x, y, w, h, 18, C_BG, 16);
    g_text(fb, t->s, (FB_W - tw) / 2, y + h / 2 + asc * 36 / 100,
           t->color == 0xFFFF || t->color == 0 ? C_TEXT : t->color, 16);
}

/* two blitters depending on [0x169D48] (LCD vs other output) */
void hk_msgbox(uint16_t *fb, const uint16_t *img, void *desc)  { msgbox(fb, img, desc, (blitfn_t)0x6039); }
void hk_msgbox2(uint16_t *fb, const uint16_t *img, void *desc) { msgbox(fb, img, desc, (blitfn_t)0x5F59); }

/* Wraps 0x60F4 (called at 0x8232). When we will draw the message card ourselves,
 * drop the stock blue panel flag ([0x169DCB], painted at 0x6664) so it never shows. */
void hk_flags(uint16_t *fb)
{
    volatile uint8_t *st = (volatile uint8_t *)0x169D48;
    if (st[0x28] == 3 && st[0x83] && cfg_get(CFG_OSD) != 1 && font_ok()) {
        const dyntext_t *t = dyn_find(*(const void *const *)0x169DD0);
        if (t && t->s[0]) st[0x83] = 0;
    }
    ((void (*)(uint16_t *))0x60F5)(fb);
}
