/* Key map: what the buttons do, in one table.
 *
 * The stock key scanner (0xF7E9) calls one handler per key from KTAB (0x16A38C + 0x30 + 12*i),
 * on release with the press time in scan ticks (a hold is reported at 40 ticks, then every
 * ~0.8 s while it stays down). sdk/system.c wraps those handlers; for every key event it asks
 * this table first. The first matching row whose action returns 1 takes the key; if none does,
 * the stock handler runs (stock handlers: camera 0xF10D, MODE 0xF1BD, OK 0xF249, DOWN 0xF149,
 * UP 0xF0A5; key 1 0xF301, key 6 0xF10D; they post the key to the current app state).
 *
 * Rows are tried in order. An action may decline (setting off, not in its mode) and let the next
 * row or the stock handler have the key. To make a button do something new: write an action
 * (int fn(int arg), return 1 if handled) and add a row. To send a key as another key: as_key. */
#include "mod.h"

#define APP_STATE (*(volatile uint16_t *)0x1941c0)

enum { W_ANY, W_LIVE, W_MENU, W_PLAYBACK };     /* where: any, live view, menus, playback */
enum { SHORT, HOLD_ };                         /* short press (released before 40 ticks) or hold */

typedef struct {
    uint8_t where, key, kind;
    int8_t arg;
    int (*act)(int arg);
} keymap_t;

/* press the stock handler of key `arg` instead (a remap) */
static int as_key(int arg) { sys_press(arg); return 1; }

static const keymap_t map[] = {
    /* scale: measuring / calibrating take UP and DOWN, OK saves and MODE cancels a calibration */
    { W_LIVE, KEY_UP,   SHORT, +1, scale_step },
    { W_LIVE, KEY_DOWN, SHORT, -1, scale_step },
    { W_LIVE, KEY_UP,   HOLD_,  0, scale_step },     /* held UP: ignored while measuring */
    { W_LIVE, KEY_OK,   SHORT,  0, scale_save },
    { W_LIVE, KEY_MENU, SHORT,  0, scale_cancel },
    /* digital zoom */
    { W_LIVE, KEY_UP,   SHORT, +1, zoom_step },
    { W_LIVE, KEY_DOWN, SHORT, -1, zoom_step },
    /* freeze */
    { W_LIVE, KEY_DOWN, HOLD_,  0, freeze_toggle },
};

static int here(int w)
{
    uint16_t st = APP_STATE;
    switch (w) {
    case W_LIVE:     return sys_live();
    case W_MENU:     return st == 0x103;
    case W_PLAYBACK: return st == 0x102 || st == 0x106;
    default:         return 1;
    }
}

int keymap_run(int key, int dur)
{
    int kind = dur >= HOLD ? HOLD_ : SHORT;
    if (key == KEY_OK && kind == SHORT && dur != 3 && sys_live()) rec_note(32);   /* record log: front OK in the live view */
    for (unsigned i = 0; i < sizeof map / sizeof map[0]; i++) {
        const keymap_t *m = &map[i];
        if (m->key == key && m->kind == kind && here(m->where) && m->act(m->arg)) return 1;
    }
    return 0;
}

/* referenced so the remap helper stays available to new rows without a warning */
int (*const keymap_as_key)(int) = as_key;
