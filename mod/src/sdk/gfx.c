/* Anti-aliased drawing. Alpha and coverage are 0..16; sub-pixel geometry is in 1/16 px. */
#include "sdk.h"

void g_blend(uint16_t *fb, int x, int y, uint16_t c, int a)
{
    if ((unsigned)x >= FB_W || (unsigned)y >= FB_H || a <= 0) return;
    uint16_t *p = &fb[y * FB_W + x];
    if (a >= 16) { *p = c; return; }
    uint32_t d = *p;
    uint32_t r = ((c >> 11) * a + (d >> 11) * (16 - a)) >> 4;
    uint32_t g = (((c >> 5) & 63) * a + ((d >> 5) & 63) * (16 - a)) >> 4;
    uint32_t b = ((c & 31) * a + (d & 31) * (16 - a)) >> 4;
    *p = (uint16_t)(r << 11 | g << 5 | b);
}

void g_fill(uint16_t *fb, int x, int y, int w, int h, uint16_t c, int a)
{
    if (x < 0) w += x, x = 0;
    if (y < 0) h += y, y = 0;
    if (x + w > FB_W) w = FB_W - x;
    if (y + h > FB_H) h = FB_H - y;
    if (w <= 0 || h <= 0 || a <= 0) return;
    for (int j = y; j < y + h; j++) {
        uint16_t *p = &fb[j * FB_W + x];
        if (a >= 16) for (int i = 0; i < w; i++) p[i] = c;
        else for (int i = 0; i < w; i++) g_blend(fb, x + i, j, c, a);
    }
}

/* rounded rectangle, 4x4 supersampled corners; a = overall alpha */
void g_rrect(uint16_t *fb, int x, int y, int w, int h, int r, uint16_t c, int a)
{
    if (r * 2 > h) r = h / 2;
    if (r * 2 > w) r = w / 2;
    if (r < 0) r = 0;
    g_fill(fb, x + r, y, w - 2 * r, h, c, a);
    g_fill(fb, x, y + r, r, h - 2 * r, c, a);
    g_fill(fb, x + w - r, y + r, r, h - 2 * r, c, a);
    int r4 = r * 4, rr = r4 * r4;
    for (int j = 0; j < r; j++)
        for (int i = 0; i < r; i++) {
            int cov = 0;
            for (int sj = 0; sj < 4; sj++)
                for (int si = 0; si < 4; si++) {
                    int dx = r4 - (i * 4 + si) - 1, dy = r4 - (j * 4 + sj) - 1;
                    if (dx * dx + dy * dy < rr) cov++;
                }
            if (!cov) continue;
            int aa = cov * a / 16;
            g_blend(fb, x + i, y + j, c, aa);
            g_blend(fb, x + w - 1 - i, y + j, c, aa);
            g_blend(fb, x + i, y + h - 1 - j, c, aa);
            g_blend(fb, x + w - 1 - i, y + h - 1 - j, c, aa);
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
