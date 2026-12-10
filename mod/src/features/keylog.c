/* Debug HUD: shows the last key event (index, event, hold time) for ~3 s at the bottom left.
 * Used to name the buttons; it never swallows a key. */
#include "mod.h"

static volatile int k_idx = -1, k_ev, k_dur;
static volatile uint32_t k_at;

static int key(int k, int ev, int dur)
{
    k_idx = k; k_ev = ev; k_dur = dur; k_at = sys_frames();
    return 0;
}

static void frame(uint16_t *fb, int state)
{
    if (!state) return;                          /* powering off */
    if (cfg_get(CFG_KEYHUD) == 1) return;
    if (k_idx < 0 || sys_frames() - k_at > 90 || !font_ok()) return;
    char s[48], *p = s;
    p = fmt_s(p, "KEY ");
    p = fmt_u(p, (uint32_t)k_idx);
    p = fmt_s(p, k_ev ? "  long  " : "  press  ");
    p = fmt_u(p, (uint32_t)k_dur);
    int w = g_text_width(s), a = font_ascent();
    g_rrect(fb, 16, FB_H - 24 - a * 2, w + 32, a * 2, a, C_BLACK, 11);
    g_text(fb, s, 32, FB_H - 24 - a / 2 - 2, C_WHITE, 16);
}

const feature_t feat_keylog = { "keylog", 0, frame, key };
