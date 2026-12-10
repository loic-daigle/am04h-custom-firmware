/* Anti-aliased drawing. Public alpha is 0..16 (opacity); coverage is computed internally with
 * 256 levels (g_blend8). Sub-pixel geometry is in 1/16 px. */
#include "sdk.h"

/* Fast RGB565 blend: both colours spread over 32 bits (0x07E0F81F: G in the top half, R and B
 * below) so all channels blend with one multiply. Coverage a = 0..256 is used at 32 levels,
 * which is finer than RGB565 itself can show (5/6-bit channels). */
static inline uint16_t mix565(uint32_t d, uint32_t s32, uint32_t a32)
{
    uint32_t d32 = (d | d << 16) & 0x07E0F81Fu;
    d32 = (d32 + (((s32 - d32) * a32) >> 5)) & 0x07E0F81Fu;
    return (uint16_t)(d32 | d32 >> 16);
}
#define SPREAD(c) (((uint32_t)(c) | (uint32_t)(c) << 16) & 0x07E0F81Fu)

void g_blend8(uint16_t *fb, int x, int y, uint16_t c, int a)
{
    if ((unsigned)x >= FB_W || (unsigned)y >= FB_H || a <= 0) return;
    uint16_t *p = &fb[y * FB_W + x];
    if (a >= 248) { *p = c; return; }
    uint32_t a32 = (uint32_t)(a + 4) >> 3;
    if (!a32) return;
    *p = mix565(*p, SPREAD(c), a32);
}

void g_blend(uint16_t *fb, int x, int y, uint16_t c, int a) { g_blend8(fb, x, y, c, a * 16); }

void g_fill(uint16_t *fb, int x, int y, int w, int h, uint16_t c, int a)
{
    if (x < 0) w += x, x = 0;
    if (y < 0) h += y, y = 0;
    if (x + w > FB_W) w = FB_W - x;
    if (y + h > FB_H) h = FB_H - y;
    if (w <= 0 || h <= 0 || a <= 0) return;
    uint32_t s32 = SPREAD(c), a32 = (uint32_t)a * 2;      /* opacity 0..16 -> 0..32 */
    for (int j = y; j < y + h; j++) {
        uint16_t *p = &fb[j * FB_W + x];
        if (a >= 16) for (int i = 0; i < w; i++) p[i] = c;
        else for (int i = 0; i < w; i++) p[i] = mix565(p[i], s32, a32);
    }
}

static uint32_t isqrt(uint32_t v);

/* coverage of a quarter disc of radius r (r*r bytes, 0..255), cached: the same radii are drawn
 * every frame */
#define CC_N 12
#define CC_MAX 40
static struct { int r; uint8_t *cov; } cc[CC_N];     /* tables on the heap: the cave is small */
static int cc_next;

static const uint8_t *corner(int r)
{
    for (int k = 0; k < CC_N; k++) if (cc[k].r == r) return cc[k].cov;
    int k = cc_next++ % CC_N;
    cc[k].r = 0;
    if (!cc[k].cov) cc[k].cov = fw_malloc(CC_MAX * CC_MAX);
    if (!cc[k].cov) return 0;
    int S = 256, R = r * S;                           /* 1/256 px; corner centre at (r, r) */
    for (int j = 0; j < r; j++)
        for (int i = 0; i < r; i++) {
            int dx = R - (i * S + S / 2), dy = R - (j * S + S / 2);
            int d = (int)isqrt((uint32_t)(dx * dx + dy * dy));
            int cov = R - d + S / 2;                  /* signed distance to the edge + half a pixel */
            cc[k].cov[j * r + i] = (uint8_t)(cov <= 0 ? 0 : cov > 255 ? 255 : cov);
        }
    cc[k].r = r;
    return cc[k].cov;
}

/* rounded rectangle; corners use the exact distance to the arc (cached coverage) */
void g_rrect(uint16_t *fb, int x, int y, int w, int h, int r, uint16_t c, int a)
{
    if (r * 2 > h) r = h / 2;
    if (r * 2 > w) r = w / 2;
    if (r < 0) r = 0;
    if (r > CC_MAX) r = CC_MAX;
    g_fill(fb, x + r, y, w - 2 * r, h, c, a);
    g_fill(fb, x, y + r, r, h - 2 * r, c, a);
    g_fill(fb, x + w - r, y + r, r, h - 2 * r, c, a);
    if (!r) return;
    const uint8_t *cv = corner(r);
    if (!cv) return;
    for (int j = 0; j < r; j++)
        for (int i = 0; i < r; i++) {
            int cov = cv[j * r + i];
            if (!cov) continue;
            cov = (cov + (cov >> 7)) * a / 16;
            g_blend8(fb, x + i, y + j, c, cov);
            g_blend8(fb, x + w - 1 - i, y + j, c, cov);
            g_blend8(fb, x + i, y + h - 1 - j, c, cov);
            g_blend8(fb, x + w - 1 - i, y + h - 1 - j, c, cov);
        }
}

void g_rrect_outline(uint16_t *fb, int x, int y, int w, int h, int r, int t, uint16_t edge, uint16_t fill)
{
    g_rrect(fb, x, y, w, h, r, edge, 16);
    g_rrect(fb, x + t, y + t, w - 2 * t, h - 2 * t, r > t ? r - t : 1, fill, 16);
}

/* overlap of pixel [p*16, p*16+16) with [lo, hi), in 1/16 px */
static inline int overlap(int p, int lo, int hi)
{
    int a = p * 16 > lo ? p * 16 : lo, b = p * 16 + 16 < hi ? p * 16 + 16 : hi;
    return b > a ? b - a : 0;
}

void g_hline16(uint16_t *fb, int x0, int x1, int y16, int t16, uint16_t c, int a)
{
    int lo = y16 - t16 / 2, hi = lo + t16;
    if (x0 > x1) { int t = x0; x0 = x1; x1 = t; }
    for (int j = lo >> 4; j <= (hi - 1) >> 4; j++) {
        int cov = overlap(j, lo, hi) * a / 16;
        if (cov) g_fill(fb, x0, j, x1 - x0 + 1, 1, c, cov);
    }
}

void g_vline16(uint16_t *fb, int x16, int y0, int y1, int t16, uint16_t c, int a)
{
    int lo = x16 - t16 / 2, hi = lo + t16;
    if (y0 > y1) { int t = y0; y0 = y1; y1 = t; }
    for (int i = lo >> 4; i <= (hi - 1) >> 4; i++) {
        int cov = overlap(i, lo, hi) * a / 16;
        if (cov) g_fill(fb, i, y0, 1, y1 - y0 + 1, c, cov);
    }
}

static uint32_t isqrt(uint32_t v)
{
    uint32_t r = 0, b = 1u << 30;
    while (b > v) b >>= 2;
    while (b) {
        if (v >= r + b) { v -= r + b; r = (r >> 1) + b; }
        else r >>= 1;
        b >>= 2;
    }
    return r;
}

static inline int clamp16(int v) { return v < 0 ? 0 : v > 16 ? 16 : v; }

void g_line16(uint16_t *fb, int x0, int y0, int x1, int y1, int t16, uint16_t c, int a)
{
    int hw = t16 / 2 + 8;
    int bx0 = ((x0 < x1 ? x0 : x1) - hw) >> 4, bx1 = ((x0 > x1 ? x0 : x1) + hw) >> 4;
    int by0 = ((y0 < y1 ? y0 : y1) - hw) >> 4, by1 = ((y0 > y1 ? y0 : y1) + hw) >> 4;
    if (bx0 < 0) bx0 = 0;
    if (by0 < 0) by0 = 0;
    if (bx1 >= FB_W) bx1 = FB_W - 1;
    if (by1 >= FB_H) by1 = FB_H - 1;
    int dx = x1 - x0, dy = y1 - y0;
    int64_t ll = (int64_t)dx * dx + (int64_t)dy * dy;
    for (int j = by0; j <= by1; j++)
        for (int i = bx0; i <= bx1; i++) {
            int px = i * 16 + 8 - x0, py = j * 16 + 8 - y0;
            int64_t t = ll ? ((int64_t)px * dx + (int64_t)py * dy) : 0;
            int qx, qy;
            if (t <= 0 || !ll) qx = px, qy = py;
            else if (t >= ll) qx = px - dx, qy = py - dy;
            else qx = px - (int)(t * dx / ll), qy = py - (int)(t * dy / ll);
            int d = (int)isqrt((uint32_t)(qx * qx + qy * qy));
            int cov = clamp16(t16 / 2 + 8 - d);
            if (cov) g_blend(fb, i, j, c, cov * a / 16);
        }
}

void g_circle16(uint16_t *fb, int cx, int cy, int r16, int t16, uint16_t c, int a)
{
    if (r16 + t16 < 120 * 16) {                       /* exact at 1/256 px (fits 32 bits) */
        int ext = r16 + t16 / 2 + 16;
        for (int j = (cy - ext) >> 4; j <= (cy + ext) >> 4; j++) {
            if ((unsigned)j >= FB_H) continue;
            for (int i = (cx - ext) >> 4; i <= (cx + ext) >> 4; i++) {
                if ((unsigned)i >= FB_W) continue;
                int px = (i * 16 + 8 - cx) * 16, py = (j * 16 + 8 - cy) * 16;
                int d = (int)isqrt((uint32_t)(px * px + py * py));
                int cov;
                if (t16 > 0) { int e = d - r16 * 16; if (e < 0) e = -e; cov = t16 * 8 + 128 - e; }
                else cov = r16 * 16 + 128 - d;
                if (cov <= 0) continue;
                if (cov > 256) cov = 256;
                g_blend8(fb, i, j, c, cov * a / 16);
            }
        }
        return;
    }
    int ext = r16 + t16 / 2 + 16;
    for (int j = (cy - ext) >> 4; j <= (cy + ext) >> 4; j++) {
        if ((unsigned)j >= FB_H) continue;
        for (int i = (cx - ext) >> 4; i <= (cx + ext) >> 4; i++) {
            if ((unsigned)i >= FB_W) continue;
            int px = i * 16 + 8 - cx, py = j * 16 + 8 - cy;
            int d = (int)isqrt((uint32_t)(px * px + py * py));
            int cov;
            if (t16 > 0) { int e = d - r16; if (e < 0) e = -e; cov = clamp16(t16 / 2 + 8 - e); }
            else cov = clamp16(r16 + 8 - d);
            if (cov) g_blend(fb, i, j, c, cov * a / 16);
        }
    }
}

char *fmt_u(char *p, uint32_t v)
{
    char t[12];
    int n = 0;
    do t[n++] = (char)('0' + v % 10), v /= 10; while (v);
    while (n) *p++ = t[--n];
    *p = 0;
    return p;
}

char *fmt_s(char *p, const char *s)
{
    while (*s) *p++ = *s++;
    *p = 0;
    return p;
}
