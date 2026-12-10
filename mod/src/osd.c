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

#define fw_osd_draw ((void (*)(uint16_t *fb))0x5d9d)
#define OSD_DESC ((const fw_desc_t *)0x120064)
#define OSD_IMG ((const uint16_t *const *)0x120430)
#define OSD_BITS ((const volatile uint32_t *)(0x169d48 + 0x18))
#define OSD_BLINK (*(const volatile uint8_t *)(0x169d48 + 0xe))
#define N_SLOTS 81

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

void hk_osd(uint16_t *fb)
{
    int mode = cfg_get(CFG_OSD);
    if (mode == 1) { fw_osd_draw(fb); return; }
    if (mode == 2) return;
    for (int i = 0; i < N_SLOTS; i++) {
        if (!(OSD_BITS[i >> 5] & (1u << (i & 31)))) continue;
        if (i == 10 && (OSD_BLINK & 1)) continue;
        const fw_desc_t *d = &OSD_DESC[i];
        const uint16_t *img = OSD_IMG[i];
        if (!d->h || !d->w || !img) continue;
        const uint8_t *data;
        const pent_t *e = asset((uint32_t)img, &data);
        if (e && e->type == T_ICONC) {
            g_iconc(fb, e, data, place(d->x, d->w, e->w, FB_W), place(d->y, d->h, e->h, FB_H), 16);
            continue;
        }
        stock_slot(fb, d, img);
    }
}
