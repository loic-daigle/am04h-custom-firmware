/* Our menu: the pages, their order and their items come from the table below.
 *
 * The stock menu (state 0x103, loop 0x1BFBD) is a fixed run of string ids per page (base
 * [0x16A664], count [0x16A665]); 0x1B169(item, action) holds every setting (0 show value,
 * 1 open options, 2 apply, 3 preview, 4 second level). We take over the page level:
 *   - drawing the page: every call of 0x19B8D (draw + present) and 0x19A7D (draw) -> ours
 *   - keys in the menu: OK 0x1B9E5, UP/DOWN 0x1BBE9, MODE 0x1A0E1 (called from 0x1BFBD)
 * On a page we move, switch tabs and draw. Opening a stock item hands it to the stock code:
 * base = item id, row = 0, then 0x1B9E5 runs the option list, date editor, confirmations,
 * format... exactly as before (drawn by the skin), and comes back through 0x19B8D. Our own
 * items (MOD) have their option card here and store in our setting slots.
 * Anything we do not know (busy states, a stock sub-level) goes to the stock handlers. */
#include "features/mod.h"
#include "fwui.h"
#include "menu.h"

#define fw_ok      ((void (*)(uint8_t *, uint8_t *, uint32_t, uint32_t))0x1b9e5)
#define fw_move    ((void *(*)(uint8_t *, uint8_t *, uint32_t, uint32_t, uint32_t))0x1bbe9)
#define fw_mode    ((int (*)(uint8_t *, uint8_t *, uint32_t *, uint32_t *))0x1a0e1)
#define fw_present ((void (*)(void))0x19b59)
#define fw_page    ((uint32_t (*)(uint32_t, uint32_t, uint8_t *, uint32_t))0x19b8d)
#define fw_pagedraw ((void (*)(uint32_t, uint32_t, uint8_t *, uint32_t))0x19a7d)
#define fw_enter   ((void (*)(uint32_t, uint32_t, uint8_t *, uint32_t))0x1bf69)

#define BASE      (*(volatile uint8_t *)0x16a664)
#define ENTERING  (*(volatile uint8_t *)0x16a677)     /* just opened: no selection until a key */
#define SPECIAL   (*(volatile uint16_t *)0x16a668)    /* 0 normal; 92 date editor, 115 version, 21930 busy... */
#define CANVAS    (*(uint16_t *volatile *)0x16a670)
#define APP_STATE (*(volatile uint16_t *)0x1941c0)
#define MSG_NEXT  0x7002                               /* DOWN */
#define MSG_MODE  0x7008
#define fw_post   ((void (*)(uint32_t, uint32_t, uint32_t, uint32_t, uint32_t))0x1d9)  /* queue, msg, data, len, 0 */

/* ------------------------------------------------------------------ the table */
enum { STOCK, MOD };
typedef struct {
    uint8_t kind;
    uint16_t id;                 /* STOCK: string id (label, value, options from the firmware) */
    uint32_t icon;
    const char *label;           /* optional new name (STOCK) / the name (MOD) */
    uint8_t slot, n;             /* MOD: setting slot and its values */
    const char *const *vals;
    void (*act)(int);            /* MOD: an action, run with the chosen value; the menu then closes */
} item_t;
typedef struct { uint32_t icon; uint16_t title_id; const char *title; const item_t *items; uint8_t n; } page_t;

#define S(id_, icon_)        {STOCK, id_, icon_, 0, 0, 0, 0, 0}
#define M(slot_, icon_, label_, vals_) {MOD, 0, icon_, label_, slot_, sizeof(vals_) / sizeof(vals_[0]), vals_, 0}
#define MA(slot_, icon_, label_, vals_, act_) {MOD, 0, icon_, label_, slot_, sizeof(vals_) / sizeof(vals_[0]), vals_, act_}
#define PAGE(icon_, tid_, title_, arr_) {icon_, tid_, title_, arr_, sizeof(arr_) / sizeof(arr_[0])}

static const char *const v_cross[] = {"Small", "Off", "Large", "Full"};
static const char *const v_grid[]  = {"Off", "Thirds", "Fine"};
static const char *const v_osd[]   = {"Hi-res", "Stock", "Hidden"};
static const char *const v_onoff[] = {"On", "Off"};
static const char *const v_scale[] = {"Bar", "Off", "Measure"};
static const char *const v_calref[] = {"1 mm", "2 mm", "5 mm", "10 mm"};

static const item_t video[] = { S(5, 0x155d2c), S(6, 0x154d2c), S(7, 0x153d2c) };
static const item_t photo[] = { S(56, 0x155d2c), S(57, 0x151d2c), S(58, 0x15152c), S(59, 0x150d2c),
                                S(60, 0x14fd2c), S(61, 0x154d2c), S(62, 0x153d2c) };
static const item_t playback[] = { S(93, 0x14e52c), S(94, 0x14dd2c) };
static const item_t tools[] = {
    M(CFG_CROSS,   0x544C0000, "Crosshair",       v_cross),
    M(CFG_GRID,    0x544C0001, "Grid",            v_grid),
    M(CFG_OSD,     0x544C0002, "Status icons",    v_osd),
    M(CFG_MENUVAL, 0x544C0003, "Values in menus", v_onoff),
    M(CFG_FREEZE,  0x544C0004, "Hold DOWN: freeze", v_onoff),
    M(CFG_SCALE,   0x544C0005, "Scale",           v_scale),
    MA(CFG_CALREF, 0x544C0006, "Calibrate scale", v_calref, scale_calibrate),
};
static const item_t setup[] = { S(107, 0x14d52c), S(108, 0x14cd2c), S(109, 0x14c52c), S(110, 0x14ad2c),
                                S(111, 0x149d2c), S(112, 0x14ed2c), S(113, 0x14952c), S(114, 0x148d2c),
                                S(115, 0x14852c) };

static const page_t p_video    = PAGE(0x157d2c, 1, 0, video);
static const page_t p_photo    = PAGE(0x15752c, 2, 0, photo);
static const page_t p_playback = PAGE(0x156d2c, 3, 0, playback);
static const page_t p_tools    = PAGE(0x544C0010, 0, "Tools", tools);
static const page_t p_setup    = PAGE(0x15652c, 4, 0, setup);

/* the tabs of one visit: the page of the mode the menu was opened from, Tools, Setup */
#define MAX_TABS 4
static const page_t *tabs[MAX_TABS];
static int ntabs, tab, row, active, own_sub, sub_sel, leaving;
static uint32_t entered_from;

#ifndef MENU_TOOLS
#define MENU_TOOLS 1
#endif

static void begin(uint32_t from)
{
    entered_from = from;
    ntabs = 0;
    if (from == ST_VIDEO) tabs[ntabs++] = &p_video;
    else if (from == ST_PHOTO) tabs[ntabs++] = &p_photo;
    else if (from == 0x102 || from == 0x106) tabs[ntabs++] = &p_playback;
    if (MENU_TOOLS) tabs[ntabs++] = &p_tools;
    tabs[ntabs++] = &p_setup;
    tab = 0;
    row = 0;
    own_sub = 0;
    leaving = 0;
    active = font_ok();          /* without our font: the stock menu, untouched */
}

static int on(void) { return active && APP_STATE == 0x103; }

/* ------------------------------------------------------------------ drawing */
static void draw_p(int pageno)
{
    const page_t *p = tabs[tab];
    skin_row_t rows[12];
    int n = p->n > 12 ? 12 : p->n;
    for (int i = 0; i < n; i++) {
        const item_t *it = &p->items[i];
        rows[i].icon = it->icon;
        rows[i].id = it->id;
        rows[i].label = it->label;
        rows[i].value = 0;
        if (it->kind == MOD) {
            uint8_t v = cfg_get(it->slot);
            rows[i].value = it->vals[v < it->n ? v : 0];
        }
    }
    skin_page_t sp = { ntabs, tab, {0}, p->title_id, p->title, rows, n, ENTERING ? -1 : row, pageno };
    for (int t = 0; t < ntabs; t++) sp.tab_icon[t] = tabs[t]->icon;
    skin_page(CANVAS, &sp);
    if (own_sub) {
        const item_t *it = &p->items[row];
        skin_options(CANVAS, it->vals, it->n, sub_sel);
    }
}
static void draw(void) { draw_p(!own_sub); }

/* every stock "draw the page" lands here while our menu is on */
uint32_t hk_menu_page(uint32_t a0, uint32_t a1, uint8_t *a2, uint32_t a3)
{
    if (!on()) return fw_page(a0, a1, a2, a3);
    draw();
    fw_present();
    return 0;
}
void hk_menu_pagedraw(uint32_t a0, uint32_t a1, uint8_t *a2, uint32_t a3)
{
    if (!on()) { fw_pagedraw(a0, a1, a2, a3); return; }
    draw_p(a3 != 0);
}

/* Safety net. If the firmware is asked to open the menu while it is leaving the menu (a second
 * MODE press queued during the switch), 0x1BFBD starts with "previous state" = 0x103: its init
 * never marks the menu ready ([0x194234] stays 0), and from then on every key, power off
 * included, is re-queued forever (seen on v28 with a hold-UP shortcut, since removed). We turn that into a normal opening
 * from the last live mode: at worst the menu opens again, it can never lock up.
 * a2 is &row (sp+9) in 0x1BFBD; its copies of the states are at sp+0x10 / sp+0x14. */
void *memcpy(void *d, const void *s, uint32_t n);
static uint32_t last_from = ST_VIDEO;

void hk_menu_enter(uint32_t a0, uint32_t a1, uint8_t *a2, uint32_t a3)
{
    if (a0 == 0x103 || a0 < 0x100 || a0 > 0x106) {
        a0 = a1 = a3 = last_from;
        memcpy(a2 + 7, &last_from, 4);
        memcpy(a2 + 11, &last_from, 4);
    } else last_from = a0;
    begin(a0);
    fw_enter(a0, a1, a2, a3);
}

/* ------------------------------------------------------------------ keys */
static int page_level(const uint8_t *sub) { return *sub == 0xFF && SPECIAL == 0; }

void hk_menu_ok(uint8_t *a0, uint8_t *a1, uint32_t a2, uint32_t a3)
{
    if (!on()) { fw_ok(a0, a1, a2, a3); return; }
    const page_t *p = tabs[tab];
    if (own_sub) {                                     /* our option card: apply */
        const item_t *it = &p->items[row];
        cfg_set(it->slot, (uint8_t)sub_sel);
        own_sub = 0;
        draw(); fw_present();
        if (it->act) {                                 /* an action: run it, then close the menu */
            it->act(sub_sel);                          /* with one MODE press, handled as on the */
            leaving = 1;                               /* last tab (one message, menu steady) */
            fw_post(*(volatile uint32_t *)0x1941e8, MSG_MODE, 0, 0, 0);
        }
        return;
    }
    if (!page_level(a1) || ENTERING) { fw_ok(a0, a1, a2, a3); return; }
    const item_t *it = &p->items[row];
    if (it->kind == MOD) {
        uint8_t v = cfg_get(it->slot);
        sub_sel = v < it->n ? v : 0;
        own_sub = 1;
        draw(); fw_present();
        return;
    }
    BASE = (uint8_t)it->id;                            /* stock item: base + row (0) = its id */
    *a0 = 0;
    fw_ok(a0, a1, a2, a3);
}

void *hk_menu_move(uint8_t *a0, uint8_t *a1, uint32_t msg, uint32_t a3, uint32_t a4)
{
    if (!on()) return fw_move(a0, a1, msg, a3, a4);
    int step = msg == MSG_NEXT ? 1 : -1;
    if (own_sub) {
        int n = tabs[tab]->items[row].n;
        sub_sel = (sub_sel + step + n) % n;
        draw(); fw_present();
        return 0;
    }
    if (ENTERING) { ENTERING = 0; draw(); fw_present(); return 0; }
    if (!page_level(a1)) return fw_move(a0, a1, msg, a3, a4);
    int n = tabs[tab]->n;
    row = (row + step + n) % n;
    draw(); fw_present();
    return 0;
}

int hk_menu_mode(uint8_t *a0, uint8_t *a1, uint32_t *a2, uint32_t *a3)
{
    if (!on()) return fw_mode(a0, a1, a2, a3);
    if (own_sub) { own_sub = 0; draw(); fw_present(); return 0; }
    if (!page_level(a1)) return fw_mode(a0, a1, a2, a3);   /* close a stock option list / editor */
    if (!leaving && tab + 1 < ntabs) {
        tab++;
        row = 0;
        draw(); fw_present();
        return 0;
    }
    *a2 = 259;                                         /* last tab: leave, the stock way */
    return fw_mode(a0, a1, a2, a3);
}

void menu_debug(int *t, int *r, int *o) { *t = tab; *r = row; *o = own_sub; }
