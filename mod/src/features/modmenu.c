/* Shortcut: hold UP in the live view opens the menu on its Tools tab (menu.c).
 * The Tools tab holds our settings (crosshair, grid, status icons, values in menus, freeze);
 * it replaced the old overlay panel. */
#include "mod.h"

void menu_open_tools(void);

static int key(int k, int ev, int dur)
{
    (void)ev;
    if (k == KEY_OPEN && dur >= HOLD && sys_live()) {
        menu_open_tools();
        sys_press(KEY_MENU);         /* MODE: the firmware opens its menu, ours shows Tools first */
        return 1;
    }
    return 0;
}

int modmenu_open(void) { return 0; }

const feature_t feat_modmenu = { "modmenu", 0, 0, key };
