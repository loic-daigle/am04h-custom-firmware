/* Shortcut: hold UP in the live view opens the menu on its Tools tab (menu.c).
 * The Tools tab holds our settings (crosshair, grid, status icons, values in menus, freeze);
 * it replaced the old overlay panel. */
#include "mod.h"

int menu_open_tools(void);        /* 1 if a request is already on its way (not opened yet) */

/* Exactly one MODE press per hold. A second one while the firmware is still switching from the
 * live view to the menu would be queued, and the firmware would try to open the menu again from
 * inside the menu once it closes: it never becomes ready and every key, power included, is
 * re-queued forever (v28 bug). So: act on the first report of a hold only, and swallow UP
 * holds while a request is pending (it clears when the menu opens, or after 3 s). */
static int opened_by_hold;

static int key(int k, int ev, int dur)
{
    (void)ev;
    if (k != KEY_OPEN) return 0;
    if (dur < HOLD) { opened_by_hold = 0; return 0; }
    if (sys_key_repeat()) return opened_by_hold || sys_live();   /* the same hold, still down */
    opened_by_hold = 0;
    if (!sys_live()) return 0;
    if (menu_open_tools()) return 1;                 /* already requested: wait for it */
    opened_by_hold = 1;
    sys_press(KEY_MENU);             /* MODE: the firmware opens its menu, ours shows Tools first */
    return 1;
}

int modmenu_open(void) { return 0; }

const feature_t feat_modmenu = { "modmenu", 0, 0, key };
