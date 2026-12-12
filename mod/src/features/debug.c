/* Debug overlay (only in builds made with -DDEBUG_OVERLAY): one line at the bottom of every
 * frame, to see on the device which task stops.
 *   st   app state (0x1941C0)          rdy  menu ready flag (0x194234)
 *   k    key events seen by our wrapper  in/out  stock key handlers entered / returned
 *   sw   keys we swallowed               last key (index, event, hold time)
 *   f    frames shown (display task alive if it moves)
 *   mt   our menu: tab, row, option card */
#include "mod.h"

extern volatile uint32_t dbg_keys, dbg_orig_in, dbg_orig_out, dbg_last_key, dbg_swallowed, dbg_dropped;
void menu_debug(int *tab, int *row, int *own);

#if defined(DEBUG_OVERLAY) || defined(USB_PROBE)
static char *hx(char *p, uint32_t v, int n) { for (int i = n - 1; i >= 0; i--) *p++ = "0123456789ABCDEF"[(v >> (4 * i)) & 15]; return p; }
static char *dec(char *p, uint32_t v) { char t[10]; int n = 0; do t[n++] = (char)('0' + v % 10); while (v /= 10); while (n) *p++ = t[--n]; return p; }
static char *str(char *p, const char *s) { while (*s) *p++ = *s++; return p; }

#endif

static void frame(uint16_t *fb, int state)
{
    (void)state;
#ifdef DEBUG_OVERLAY
    if (!font_ok()) return;
    char b[120], *p = b;
    int tab, row, own;
    menu_debug(&tab, &row, &own);
    p = str(p, "st "); p = hx(p, *(volatile uint16_t *)0x1941c0, 3);
    p = str(p, " rdy "); p = dec(p, *(volatile uint8_t *)0x194234);
    p = str(p, " k "); p = dec(p, dbg_keys);
    p = str(p, " in "); p = dec(p, dbg_orig_in);
    p = str(p, " out "); p = dec(p, dbg_orig_out);
    p = str(p, " sw "); p = dec(p, dbg_swallowed);
    p = str(p, " dr "); p = dec(p, dbg_dropped);
    p = str(p, " last "); p = hx(p, dbg_last_key, 4);
    p = str(p, " f "); p = dec(p, sys_frames());
    p = str(p, " mt "); p = dec(p, (uint32_t)tab); *p++ = '/'; p = dec(p, (uint32_t)row); *p++ = '/'; p = dec(p, (uint32_t)own);
    *p = 0;
    int asc = font_ascent(), w = g_text_width(b) + asc * 2, h = asc * 2;
    g_fill(fb, (FB_W - w) / 2, FB_H - h - 4, w, h, C_BLACK, 16);
    g_text(fb, b, (FB_W - w) / 2 + asc, FB_H - 4 - h / 2 + asc * 36 / 100, C_WHITE, 16);
#else
    (void)fb;
#endif
}

const feature_t feat_debug = { "debug", 0, frame, 0 };

#ifdef USB_PROBE
/* USB replug diagnostics. When no frame has been shown for 1.5 s, the key-scan task (still
 * running when the screen task is stuck) draws one line on the frame left on screen:
 *   step   last step reached (1 controller start, 2 started ok, 3 start failed, 7 USB menu
 *          entered, 8 left, 9 USB session ended, 20 cable-in set-up entered, 21 returned,
 *          22 SD card start, 23 PC camera start)
 *   usb    USB task: W waiting for a message / B busy in a handler, last message
 *   menu   USB menu loop: the same
 *   ust    USB task state 0x16C0BC   app  app state 0x1941C0
 *   f      frames shown so far */
volatile uint32_t probe_stage;
static volatile uint32_t usb_wait, usb_msg, ui_wait, ui_msg;
static uint16_t *probe_fb;
static uint32_t probe_t, probe_drawn;

void probe_frame(uint16_t *frame) { if (frame) { probe_fb = frame; probe_t = sys_ticks(); } }

#define fw_usb_recv ((uint32_t (*)(uint32_t, uint32_t *, uint32_t, uint32_t))0x4752d)
uint32_t hk_probe_usb_recv(uint32_t q, uint32_t *buf, uint32_t to, uint32_t a3)
{
    usb_wait = 1;
    uint32_t r = fw_usb_recv(q, buf, to, a3);
    usb_wait = 0;
    usb_msg = buf ? *buf : 0;
    return r;
}
#define fw_ui_recv ((uint32_t (*)(uint32_t, uint32_t *, uint32_t, uint32_t))0x325)
uint32_t hk_probe_ui_recv(uint32_t q, uint32_t *buf, uint32_t n, uint32_t a3)
{
    ui_wait = 1;
    uint32_t r = fw_ui_recv(q, buf, n, a3);
    ui_wait = 0;
    ui_msg = buf ? *buf : 0;
    return r;
}
#define fw_plug_setup ((uint32_t (*)(void))0x22361)
uint32_t hk_probe_plug(void) { PROBE(20); uint32_t r = fw_plug_setup(); PROBE(21); return r; }
#define fw_msdc_start ((uint32_t (*)(void))0x22531)
uint32_t hk_probe_msdc(void) { PROBE(22); return fw_msdc_start(); }
#define fw_uvc_start ((uint32_t (*)(void))0x229d1)
uint32_t hk_probe_uvc(void) { PROBE(23); return fw_uvc_start(); }

void probe_scan(void)
{
    uint32_t now = sys_ticks();
    if (!probe_fb || now - probe_t < 1500 || now - probe_drawn < 500 || !font_ok()) return;
    probe_drawn = now;
    char b[120], *p = b;
    p = str(p, "step "); p = dec(p, probe_stage);
    p = str(p, " usb "); *p++ = usb_wait ? 'W' : 'B'; p = hx(p, usb_msg, 4);
    p = str(p, " menu "); *p++ = ui_wait ? 'W' : 'B'; p = hx(p, ui_msg, 4);
    p = str(p, " ust "); p = dec(p, *(volatile uint32_t *)0x16c0bc);
    p = str(p, " app "); p = hx(p, *(volatile uint16_t *)0x1941c0, 3);
    p = str(p, " f "); p = dec(p, sys_frames());
    *p = 0;
    int asc = font_ascent(), w = g_text_width(b) + asc * 2, h = asc * 2;
    g_fill(probe_fb, (FB_W - w) / 2, 8, w, h, C_BLACK, 16);
    g_text(probe_fb, b, (FB_W - w) / 2 + asc, 8 + h / 2 + asc * 36 / 100, RGB(255, 220, 0), 16);
}
#endif
