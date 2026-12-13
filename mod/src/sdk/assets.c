/* Asset pack (MODP) at flash 0x109000: icons and the font, inflated on first use.
 * Several tasks can ask at once: loading is guarded by an atomic busy flag; a task that finds
 * the pack busy gets 0 and falls back (the menu uses the stock drawing, overlays skip a frame). */
#include "sdk.h"

#define PACK_FLASH 0x109000
_Static_assert(sizeof(pent_t) == 24, "pent_t");

static uint8_t *pack;
static uint32_t pack_n;
static void **cache;               /* pack_n entries, allocated with the pack (keeps the cave free) */
static int pack_state;             /* 0 = not tried, 1 = ok, -1 = unavailable */
static volatile uint32_t busy;

static int lock(void)
{
    uint32_t z = 0;
    return __atomic_compare_exchange_n(&busy, &z, 1, 0, __ATOMIC_ACQUIRE, __ATOMIC_RELAXED);
}
static void unlock(void) { __atomic_store_n(&busy, 0, __ATOMIC_RELEASE); }

static int pack_load(void)
{
    if (pack_state) return pack_state > 0;
    pack_state = -1;
    uint32_t hdr[64];
    fw_flash_read(PACK_FLASH, hdr);
    if (hdr[0] != 0x50444F4Du /* 'MODP' */ || hdr[1] == 0 || hdr[1] > 128 || hdr[2] > 0x37000) return 0;
    uint32_t total = (hdr[2] + 255) & ~255u;
    uint8_t *p = fw_malloc(total);
    if (!p) return 0;
    void **c = fw_malloc(hdr[1] * sizeof(void *));
    if (!c) { fw_free(p); return 0; }
    for (uint32_t i = 0; i < hdr[1]; i++) c[i] = 0;
    cache = c;
    for (uint32_t o = 0; o < total; o += 256)
        fw_flash_read(PACK_FLASH + o, p + o);
    pack = p;
    pack_n = hdr[1];
    __atomic_store_n(&pack_state, 1, __ATOMIC_RELEASE);
    return 1;
}

const pent_t *asset_t(uint32_t key, uint32_t type, const uint8_t **data)
{
    int st = __atomic_load_n(&pack_state, __ATOMIC_ACQUIRE);
    if (st < 0) return 0;
    if (st > 0) {            /* fast path: already inflated, no lock needed */
        const pent_t *e = (const pent_t *)(pack + 16);
        for (uint32_t i = 0; i < pack_n; i++, e++)
            if (e->key == key && (!type || e->type == type) && cache[i]) { *data = cache[i]; return e; }
    }
    if (!lock()) return 0;
    const pent_t *r = 0;
    if (pack_load()) {
        const pent_t *e = (const pent_t *)(pack + 16);
        for (uint32_t i = 0; i < pack_n; i++, e++) {
            if (e->key != key || (type && e->type != type)) continue;
            if (!cache[i]) {
                uint8_t *buf = fw_malloc(e->usize + 16);
                if (!buf) break;
                if (fw_inflate(pack + e->off + 4, buf) != (int)e->usize) { fw_free(buf); break; }
                __atomic_store_n(&cache[i], buf, __ATOMIC_RELEASE);
            }
            *data = cache[i];
            r = e;
            break;
        }
    }
    unlock();
    return r;
}

const pent_t *asset(uint32_t key, const uint8_t **data) { return asset_t(key, 0, data); }

/* free an inflated asset that is rarely needed (the 316 KB boot artwork), or every asset of a type
 * (key < 8: a type, e.g. T_ICON2 = the menu icons): the heap is shared with the recorder, which
 * leaves only ~600 KB free and needs ~400 KB of it in one piece for its audio. Inflated again on
 * the next use. */
void asset_drop(uint32_t key)
{
    if (__atomic_load_n(&pack_state, __ATOMIC_ACQUIRE) <= 0 || !lock()) return;
    const pent_t *e = (const pent_t *)(pack + 16);
    for (uint32_t i = 0; i < pack_n; i++, e++)
        if ((e->key == key || (key < 8 && e->type == key)) && cache[i]) { fw_free(cache[i]); cache[i] = 0; }
    unlock();
}

/* ICON2: 2 bytes per pixel, white coverage then black coverage, 0..255 */
void g_icon2(uint16_t *fb, const pent_t *e, const uint8_t *d, int x, int y, uint16_t white, uint16_t black)
{
    for (int j = 0; j < e->h; j++)
        for (int i = 0; i < e->w; i++, d += 2) {
            if (d[1]) g_blend8(fb, x + i, y + j, black, d[1] + (d[1] >> 7));
            if (d[0]) g_blend8(fb, x + i, y + j, white, d[0] + (d[0] >> 7));
        }
}

/* ICON2, glyph layer only (no dark tile) */
void g_icon2w(uint16_t *fb, const pent_t *e, const uint8_t *d, int x, int y, uint16_t white)
{
    for (int j = 0; j < e->h; j++)
        for (int i = 0; i < e->w; i++, d += 2)
            if (d[0]) g_blend8(fb, x + i, y + j, white, d[0] + (d[0] >> 7));
}

void g_iconc(uint16_t *fb, const pent_t *e, const uint8_t *d, int x, int y, int a)
{
    for (int j = 0; j < e->h; j++)
        for (int i = 0; i < e->w; i++, d += 3)
            if (d[2]) g_blend8(fb, x + i, y + j, (uint16_t)(d[0] | d[1] << 8), (d[2] + (d[2] >> 7)) * a / 16);
}

/* ------------------------------------------------------------------ font */
typedef struct { uint8_t w, h; int8_t xo, yo; uint8_t adv, _p; uint16_t _q; uint32_t off; } glyph_t;
static const uint8_t *font;
#define F_ASC   (*(const uint16_t *)(font + 2))
#define F_FIRST (*(const uint16_t *)(font + 4))
#define F_COUNT (*(const uint16_t *)(font + 6))

int font_ok(void)
{
    if (font) return 1;
    const uint8_t *d;
    if (!asset(KEY_FONT, &d)) return 0;
    font = d;
    return 1;
}

int font_ascent(void) { return font ? F_ASC : 0; }

static const glyph_t *glyph(int c)
{
    if (c < F_FIRST || c >= F_FIRST + F_COUNT) c = '?';
    return (const glyph_t *)(font + 8) + (c - F_FIRST);
}

int g_text_width(const char *s)
{
    if (!font_ok()) return 0;
    int w = 0;
    for (; *s; s++) w += glyph((uint8_t)*s)->adv;
    return w;
}

void g_text(uint16_t *fb, const char *s, int x, int baseline, uint16_t c, int a)
{
    if (!font_ok()) return;
    const uint8_t *data = font + 8 + F_COUNT * sizeof(glyph_t);
    for (; *s; s++) {
        const glyph_t *g = glyph((uint8_t)*s);
        const uint8_t *p = data + g->off;
        for (int j = 0; j < g->h; j++)                /* 8-bit coverage, one byte per pixel */
            for (int i = 0; i < g->w; i++) {
                int v = p[j * g->w + i];
                if (v) g_blend8(fb, x + g->xo + i, baseline - F_ASC + g->yo + j, c, (v + (v >> 7)) * a / 16);
            }
        x += g->adv;
    }
}

/* text with digits on a fixed pitch (the width of '0'): numbers that change do not move.
 * Returns the end x; draw = 0 only measures. n < 0: whole string, else the first n chars. */
int g_text_tab_n(uint16_t *fb, const char *s, int n, int x, int base, uint16_t c, int draw)
{
    char one[2] = {'0', 0};
    int pitch = g_text_width(one);
    for (; *s && n != 0; s++, n--) {
        one[0] = *s;
        int gw = g_text_width(one);
        int w = (*s >= '0' && *s <= '9') ? pitch : gw;
        if (draw) g_text(fb, one, x + (w - gw) / 2, base, c, 16);
        x += w;
    }
    return x;
}

int g_text_tab(uint16_t *fb, const char *s, int x, int base, uint16_t c, int draw)
{
    return g_text_tab_n(fb, s, -1, x, base, c, draw);
}
