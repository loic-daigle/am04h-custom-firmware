/* Mod settings: our own menu, drawn on the live view by the frame hook.
 *
 *   hold UP     open / close           UP / DOWN   move           OK   change the value
 *   MODE        close
 * While it is open every key is swallowed, so the firmware never sees them.
 * It closes by itself when the app leaves the live view. Values are saved at power off. */
#include "mod.h"

typedef struct { const char *label; uint8_t slot, n; const char *const *vals; } item_t;

static const char *const v_cross[] = {"Small", "Off", "Large", "Full"};
static const char *const v_grid[] = {"Off", "Thirds", "Fine"};
static const char *const v_onoff[] = {"On", "Off"};
static const char *const v_osd[] = {"Hi-res", "Stock", "Hidden"};
static const item_t items[] = {
    {"Crosshair", CFG_CROSS, 4, v_cross},
    {"Grid", CFG_GRID, 3, v_grid},
    {"Status icons", CFG_OSD, 3, v_osd},
    {"Values in menus", CFG_MENUVAL, 2, v_onoff},
    {"Hold DOWN: freeze", CFG_FREEZE, 2, v_onoff},
    {"Key display", CFG_KEYHUD, 2, v_onoff},
};
#define N_ITEMS (int)(sizeof(items) / sizeof(items[0]))

static volatile int open_, sel;
static volatile uint32_t last;        /* frame of the last key: closes itself after ~20 s idle */

int modmenu_open(void) { return open_; }

static int key(int k, int ev, int dur)
{
    (void)ev;
    if (!open_) {
        if (k == KEY_OPEN && dur >= HOLD && sys_live()) { sel = 0; open_ = 1; last = sys_frames(); return 1; }
        return 0;
    }
    if (!sys_live()) { open_ = 0; return 0; }
    last = sys_frames();
    if (k == KEY_MENU || (k == KEY_OPEN && dur >= HOLD)) open_ = 0;
    else if (k == KEY_UP) sel = (sel + N_ITEMS - 1) % N_ITEMS;
    else if (k == KEY_DOWN) sel = (sel + 1) % N_ITEMS;
    else if (k == KEY_OK) {
        const item_t *it = &items[sel];
        cfg_set(it->slot, (uint8_t)((cfg_get(it->slot) + 1) % it->n));
    }
    return 1;                                       /* swallow everything while open */
}

#define PW MM_W
#define ROW MM_ROW
#define HDR MM_HDR
#define FTR MM_FTR

static void frame(uint16_t *fb, int state)
{
    if (!open_) return;
    if (state != ST_VIDEO && state != ST_PHOTO) { open_ = 0; return; }
    if (sys_frames() - last > 600) { open_ = 0; return; }
    if (!font_ok()) return;
    int asc = font_ascent();
    int ph = HDR + N_ITEMS * ROW + 8 + FTR;
    int x = (FB_W - PW) / 2, y = (FB_H - ph) / 2;

    g_rrect(fb, x, y, PW, ph, MM_R, C_BG, 16);
    g_rrect(fb, x + 6, y + 6, PW - 12, HDR - 12, 14, C_CARD, 16);
    g_text(fb, "Mod settings", x + 24, y + HDR / 2 + asc * 36 / 100, C_TEXT, 16);
    const char *tag = "AM04H mod";
    g_text(fb, tag, x + PW - 24 - g_text_width(tag), y + HDR / 2 + asc * 36 / 100, C_DIM, 16);

    for (int i = 0; i < N_ITEMS; i++) {
        const item_t *it = &items[i];
        int ry = y + HDR + 4 + i * ROW;
        int on = i == sel;
        if (on) g_rrect(fb, x + 8, ry + 2, PW - 16, ROW - 4, 14, C_ACCENT, 16);
        int base = ry + ROW / 2 + asc * 36 / 100;
        g_text(fb, it->label, x + 28, base, on ? C_SELTXT : C_TEXT, 16);
        uint8_t v = cfg_get(it->slot);
        const char *val = it->vals[v < it->n ? v : 0];
        int w = g_text_width(val);
        int cx = x + PW - 28 - w;
        if (!on) g_rrect(fb, cx - 12, ry + 9, w + 24, ROW - 18, (ROW - 18) / 2, C_TRACK, 16);
        g_text(fb, val, cx, base, on ? C_SELTXT : C_TEXT, 16);
    }

    int fy = y + ph - FTR;
    g_fill(fb, x + 16, fy - 4, PW - 32, 1, C_TRACK, 16);
    const char *help = "UP/DOWN move   OK change   MODE close";
    g_text(fb, help, x + (PW - g_text_width(help)) / 2, fy + FTR / 2 + asc * 30 / 100, C_DIM, 16);
}

const feature_t feat_modmenu = { "modmenu", 0, frame, key };
