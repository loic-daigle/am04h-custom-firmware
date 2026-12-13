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
enum { STOCK, MOD, SET };

/* A firmware setting run by our code: its getter/setter (the same functions the stock handler
 * 0x1B169 uses, so the config bytes and the camera see exactly the same thing), its option
 * strings (first id, count), an optional hardware call made with the value (exposure, sharpness,
 * light frequency) and whether moving in the list previews it live (MODE puts it back).
 * After a change: 0x119F9, as the stock handler does. English labels can be replaced. */
typedef struct {
    uint32_t get, set, fx;
    uint16_t first;
    uint8_t n, preview;
    const char *const *en;       /* optional English labels (n entries) */
} setting_t;

typedef struct {
    uint8_t kind;
    uint16_t id;                 /* STOCK: string id (label, value, options from the firmware) */
    uint32_t icon;
    const char *label;           /* optional new name (STOCK) / the name (MOD) */
    uint8_t slot, n;             /* MOD: setting slot and its values */
    const char *const *vals;
    void (*act)(int);            /* MOD: an action, run with the chosen value; the menu then closes */
    const setting_t *st;         /* SET: the firmware setting */
} item_t;
typedef struct { uint32_t icon; uint16_t title_id; const char *title; const item_t *items; uint8_t n; } page_t;

#define S(id_, icon_)        {STOCK, id_, icon_, 0, 0, 0, 0, 0, 0}
#define F(id_, icon_, st_)   {SET, id_, icon_, 0, 0, 0, 0, 0, &st_}
#define FL(label_, icon_, st_) {SET, 0, icon_, label_, 0, 0, 0, 0, &st_}   /* a setting with our own name */
#define M(slot_, icon_, label_, vals_) {MOD, 0, icon_, label_, slot_, sizeof(vals_) / sizeof(vals_[0]), vals_, 0, 0}
#define MA(slot_, icon_, label_, vals_, act_) {MOD, 0, icon_, label_, slot_, sizeof(vals_) / sizeof(vals_[0]), vals_, act_, 0}
#define PAGE(icon_, tid_, title_, arr_) {icon_, tid_, title_, arr_, sizeof(arr_) / sizeof(arr_[0])}

static const char *const v_cross[] = {"Small", "Off", "Large", "Full"};
static const char *const v_grid[]  = {"Off", "Thirds", "Fine"};
static const char *const v_osd[]   = {"Hi-res", "Stock", "Hidden"};
static const char *const v_onoff[] = {"On", "Off"};
static const char *const v_scale[] = {"Bar", "Off", "Measure"};
static const char *const v_calref[] = {"1 mm", "2 mm", "5 mm", "10 mm"};
static const char *const v_motion[] = {"On", "Off", "Show"};
static const char *const v_uvcq[] = {"High", "Stock", "Max"};
static const char *const v_pcview[] = {"Off", "Live"};   /* Off first: Live is not working yet */

/* the firmware settings (string id of the item -> its functions, from 0x1B169) */
static const char *const en_photo_res[] = {
    "16M (upscaled)", "12M (upscaled)", "10M (upscaled)", "8M (upscaled)", "5M (upscaled)",
    "3M (upscaled)", "1920x1080 (sensor)", "1280x960", "640x480" };
static const setting_t st_video_res  = {0x11b11, 0x11aed, 0,       9,   2,  0, 0};
static const setting_t st_exposure_v = {0x11a69, 0x11a51, 0x368f1, 20,  13, 1, 0};
static const setting_t st_stamp_v    = {0x12521, 0x12509, 0,       33,  2,  0, 0};
static const setting_t st_photo_res  = {0x11e95, 0x11e69, 0,       66,  9,  0, en_photo_res};
static const setting_t st_burst      = {0x11fd1, 0x11fb9, 0,       33,  2,  0, 0};
static const setting_t st_quality    = {0x11ecd, 0x11ea1, 0,       75,  3,  0, 0};
static const setting_t st_sharpness  = {0x11f85, 0x11f6d, 0x49bcd, 78,  3,  1, 0};
static const setting_t st_iso        = {0x11f15, 0x11efd, 0,       86,  3,  1, 0};
static const setting_t st_exposure_p = {0x11a91, 0x11a75, 0x368f1, 20,  13, 1, 0};
static const setting_t st_stamp_p    = {0x12549, 0x1252d, 0,       90,  3,  0, 0};
static const setting_t st_auto_off   = {0x12331, 0x12319, 0,       119, 4,  0, 0};
static const setting_t st_saver      = {0x12359, 0x1233d, 0,       119, 4,  0, 0};
static const setting_t st_light_freq = {0x12419, 0x123fd, 0x3d451, 129, 2,  0, 0};
static const setting_t st_line       = {0x123cd, 0x123b1, 0,       33,  2,  0, 0};
/* White balance: config byte 0x3E, never in the stock menu (its setter 0x11AC5 had no caller) but
 * still applied by the firmware when the photo mode starts (0x18368 -> 0x36AF1). 0x36AF1 maps
 * 0..4 to the AWB library's modes (1 auto, 7 daylight, 10 cloudy, 5 tungsten, 6 fluorescent).
 * Strings 81..85: Auto, Sunlight, Overcast, Tungsten lamp, Fluorescent lamp. */
static const setting_t st_wb         = {0x11ae1, 0x11ac5, 0x36af1, 81,  5,  1, 0};

static const item_t video[] = { F(5, 0x155d2c, st_video_res), F(6, 0x154d2c, st_exposure_v),
                                FL("White balance", 0x544C0007, st_wb), F(7, 0x153d2c, st_stamp_v) };
static const item_t photo[] = { F(56, 0x155d2c, st_photo_res), F(57, 0x151d2c, st_burst),
                                F(58, 0x15152c, st_quality), F(59, 0x150d2c, st_sharpness),
                                F(60, 0x14fd2c, st_iso), F(61, 0x154d2c, st_exposure_p),
                                FL("White balance", 0x544C0007, st_wb), F(62, 0x153d2c, st_stamp_p) };
static const item_t playback[] = { S(93, 0x14e52c), S(94, 0x14dd2c) };
static const item_t tools[] = {
    M(CFG_CROSS,   0x544C0000, "Crosshair",       v_cross),
    M(CFG_GRID,    0x544C0001, "Grid",            v_grid),
    M(CFG_OSD,     0x544C0002, "Status icons",    v_osd),
    M(CFG_MENUVAL, 0x544C0003, "Values in menus", v_onoff),
    M(CFG_FREEZE,  0x544C0004, "Hold DOWN: freeze", v_onoff),
    M(CFG_SCALE,   0x544C0005, "Scale",           v_scale),
    MA(CFG_CALREF, 0x544C0006, "Calibrate scale", v_calref, scale_calibrate),
    M(CFG_MOTION,  0x544C0009, "Motion keeps awake", v_motion),
    M(CFG_ZOOM,    0x544C000A, "UP/DOWN: zoom",   v_onoff),
    M(CFG_UVCQ,    0x544C000B, "PC camera quality", v_uvcq),
    M(CFG_PCVIEW,  0x544C000C, "PC camera screen", v_pcview),
};
static const item_t setup[] = { S(107, 0x14d52c), F(108, 0x14cd2c, st_auto_off), F(109, 0x14c52c, st_saver),
                                S(110, 0x14ad2c), F(111, 0x149d2c, st_light_freq), F(112, 0x544C0008, st_line),
                                S(113, 0x14952c), S(114, 0x148d2c), S(115, 0x14852c) };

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

/* ------------------------------------------------------------------ firmware settings */
#define fw_settings_changed ((void (*)(void))0x119f9)
static int st_get(const setting_t *t) { int v = ((int (*)(void))t->get)() & 0xff; return v < t->n ? v : 0; }
static void st_put(const setting_t *t, int v)
{
    ((void (*)(uint32_t))t->set)((uint32_t)v);
    if (t->fx) ((void (*)(uint32_t))t->fx)((uint32_t)v);
}
static int english(void) { return skin_lang() == 0; }
/* label of value v: ours (English) or the firmware's string (malloc'd: *own = 1, fw_free it) */
static const char *st_label(const setting_t *t, int v, int *own)
{
    *own = 0;
    if (t->en && english()) return t->en[v];
    *own = 1;
    return (const char *)skin_str((uint16_t)(t->first + v));
}
static int sub_orig;                   /* value when the list opened (restored on MODE if previewed) */

/* ------------------------------------------------------------------ drawing */
static void draw_p(int pageno)
{
    const page_t *p = tabs[tab];
    skin_row_t rows[12];
    const char *own_txt[24];            /* firmware strings to free after drawing */
    int nown = 0;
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
        } else if (it->kind == SET && (english() || it->label)) {   /* other languages: the stock row */
            int o;
            const char *lab = it->label ? it->label : (const char *)skin_str(it->id);
            const char *val = st_label(it->st, st_get(it->st), &o);
            if (lab && !it->label) own_txt[nown++] = lab;
            if (o && val) own_txt[nown++] = val;
            if (lab) { rows[i].label = lab; rows[i].value = val; }
        }
    }
    skin_page_t sp = { ntabs, tab, {0}, p->title_id, p->title, rows, n, ENTERING ? -1 : row, pageno };
    for (int t = 0; t < ntabs; t++) sp.tab_icon[t] = tabs[t]->icon;
    skin_page(CANVAS, &sp);
    for (int i = 0; i < nown; i++) fw_free((void *)own_txt[i]);
    if (own_sub) {
        const item_t *it = &p->items[row];
        if (it->kind == SET) {
            const char *opt[16];
            int o[16], m = it->st->n > 16 ? 16 : it->st->n;
            for (int i = 0; i < m; i++) { opt[i] = st_label(it->st, i, &o[i]); if (!opt[i]) opt[i] = "?", o[i] = 0; }
            skin_options(CANVAS, opt, m, sub_sel);
            for (int i = 0; i < m; i++) if (o[i]) fw_free((void *)opt[i]);
        } else skin_options(CANVAS, it->vals, it->n, sub_sel);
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
    if (own_sub && p->items[row].kind == SET) {         /* firmware setting: apply */
        const setting_t *t = p->items[row].st;
        st_put(t, sub_sel);
        fw_settings_changed();
        own_sub = 0;
        draw(); fw_present();
        return;
    }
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
    if (it->kind == SET) {
        sub_sel = sub_orig = st_get(it->st);
        own_sub = 1;
        draw(); fw_present();
        return;
    }
    BASE = (uint8_t)it->id;                            /* stock item: base + row (0) = its id */
    *a0 = 0;
    fw_ok(a0, a1, a2, a3);
}

/* one step, or while UP/DOWN is held: stop at the ends (no wrap), and after 2.5 s jump 3 items
 * at a time in long lists */
static int move_to(int cur, int step, int n)
{
    int r = sys_menu_repeat();
    if (!r) return (cur + step + n) % n;
    if (r == 2 && n > 6) step *= 3;
    cur += step;
    return cur < 0 ? 0 : cur >= n ? n - 1 : cur;
}

#ifdef MENU_TIMING
/* timing build: one line at the top of the menu: key-task rate, our steps per second, delay from
 * our step to the menu handling it, and the last step's drawing / presenting time (ms) */
void sys_timing(int *scan_hz, int *rep_hz, int *lat);
static uint32_t tm_draw, tm_pres;
static void step_draw(void)
{
    uint32_t t0 = sys_ticks();
    draw();
    uint32_t t1 = sys_ticks();
    int sh, rh, lat;
    sys_timing(&sh, &rh, &lat);
    char b[96], *q = b;
    q = fmt_s(q, "scan "); q = fmt_u(q, (uint32_t)sh); q = fmt_s(q, "/s  steps "); q = fmt_u(q, (uint32_t)rh);
    q = fmt_s(q, "/s  wait "); q = fmt_u(q, (uint32_t)lat); q = fmt_s(q, "  draw "); q = fmt_u(q, tm_draw);
    q = fmt_s(q, "  present "); fmt_u(q, tm_pres);
    g_fill(CANVAS, 0, 0, FB_W, 40, C_BG, 16);
    g_text(CANVAS, b, 12, 30, C_TEXT, 16);
    fw_present();
    tm_draw = t1 - t0;
    tm_pres = sys_ticks() - t1;
}
#define STEP_DRAW() step_draw()
#else
#define STEP_DRAW() (draw(), fw_present())
#endif

void *hk_menu_move(uint8_t *a0, uint8_t *a1, uint32_t msg, uint32_t a3, uint32_t a4)
{
    sys_menu_moved();
    if (!on()) return fw_move(a0, a1, msg, a3, a4);
    int step = msg == MSG_NEXT ? 1 : -1;
    if (own_sub) {
        const item_t *it = &tabs[tab]->items[row];
        int n = it->kind == SET ? it->st->n : it->n;
        sub_sel = move_to(sub_sel, step, n);
        if (it->kind == SET && it->st->preview) st_put(it->st, sub_sel);   /* live: exposure... */
        STEP_DRAW();
        return 0;
    }
    if (ENTERING) { ENTERING = 0; STEP_DRAW(); return 0; }
    if (!page_level(a1)) return fw_move(a0, a1, msg, a3, a4);
    int n = tabs[tab]->n;
    row = move_to(row, step, n);
    STEP_DRAW();
    return 0;
}

int hk_menu_mode(uint8_t *a0, uint8_t *a1, uint32_t *a2, uint32_t *a3)
{
    if (!on()) return fw_mode(a0, a1, a2, a3);
    if (own_sub) {
        const item_t *it = &tabs[tab]->items[row];
        if (it->kind == SET && it->st->preview && sub_sel != sub_orig) st_put(it->st, sub_orig);
        own_sub = 0; draw(); fw_present(); return 0;
    }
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
