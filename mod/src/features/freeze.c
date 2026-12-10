/* Freeze: hold DOWN in live view to freeze the camera picture (to look closely, compare,
 * take a photo of it); hold DOWN again, or leave the live view, to unfreeze. The status icons,
 * timer and overlays stay live on top of the frozen picture.
 *
 * How: 0x81BC copies each camera frame into a display frame with 0x2B348(src, dst, size, 0, 0)
 * (DMA, waits) at 0x820C. We hook that copy: when frozen, the first frame is kept in our own
 * buffer and then used as the source of every copy. Setting CFG_FREEZE: 0 on, 1 off. */
#include "mod.h"

#define fw_copy ((int (*)(const void *src, void *dst, uint32_t size, uint32_t a3, uint32_t a4))0x2b349)

static volatile int want;          /* set by the key task, applied by the display task */
static void *saved;
static uint32_t saved_size;

int freeze_active(void) { return want; }

static int key(int k, int ev, int dur)
{
    (void)ev;
    if (cfg_get(CFG_FREEZE) == 1) return 0;
    if (k == KEY_DOWN && dur >= HOLD && sys_live()) {
        if (!sys_key_repeat()) want = !want;          /* once per hold, not every 0.8 s */
        return 1;
    }
    return 0;
}

int hk_copy(const void *src, void *dst, uint32_t size, uint32_t a3, uint32_t a4)
{
    if (want && sys_live() && size) {
        if (!saved) {
            saved = fw_malloc(size);
            if (saved) { fw_copy(src, saved, size, 0, 0); saved_size = size; }
        }
        if (saved && saved_size == size) return fw_copy(saved, dst, size, a3, a4);
    } else if (saved) {
        if (!sys_live()) want = 0;
        fw_free(saved);
        saved = 0;
    }
    return fw_copy(src, dst, size, a3, a4);
}

static void frame(uint16_t *fb, int state)
{
    if (!state) return;                          /* powering off */
    if (!want || !saved) return;
    sys_keep_awake();                            /* looking at a frozen picture: stay on */
    if (!font_ok()) return;
    const char *s = "FROZEN";
    int asc = font_ascent(), w = g_text_width(s) + asc * 2, h = asc * 2;
    int x = FB_W - w - 16, y = 16;
    g_rrect(fb, x, y, w, h, h / 2, C_ACCENT, 15);
    g_text(fb, s, x + asc, y + h / 2 + asc * 36 / 100, C_SELTXT, 16);
}

const feature_t feat_freeze = { "freeze", 0, frame, key };
