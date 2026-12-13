/* System hooks: frame present, keys, settings.
 *
 * Frame: every LCD frame (camera + firmware OSD, menus, playback) is queued for display by one
 *   call, 0x81BC+0xBC: `bl 0x6CF8(queue 0x169E28, frame)`. We hook it: features draw on the frame,
 *   then it is queued as before. The frame is a display buffer: the firmware rewrites it fully
 *   before its next use, so nothing we draw sticks.
 * Keys: the ADC key table at 0x16A38C holds 7 entries of 12 bytes from +0x30:
 *   {void (*press)(u16 *cnt); void (*long_)(u16 *cnt); u16 ?; u16 cnt}. Handlers are called with
 *   &cnt (held time in scan ticks). 0xFA50(mode) rewrites the table; we hook its two callers and
 *   wrap the non-null handlers afterwards.
 * Settings: the firmware saves its 512-byte config sector (0x193B6C) at power off when dirty;
 *   it only uses bytes 0..0x57, we keep 48 bytes at 0x180 with our own magic and checksum.
 */
#include "sdk.h"

static uint32_t frames;
static int inited;
static volatile int shutting_down;

uint32_t sys_frames(void) { return frames; }
static volatile int usb_menu;          /* inside the USB menu / USB mode loop (0x1BD9D) */
static volatile uint32_t usb_left;     /* when the USB loop last ended (0: not since power-on) */
int sys_usb_menu(void) { return usb_menu; }
uint32_t sys_usb_left(void) { return usb_left; }
int sys_live(void) { uint16_t s = FW_STATE; return !shutting_down && !usb_menu && (s == ST_VIDEO || s == ST_PHOTO); }

/* Power off (0x14355) shows POWER_OFF_LOGO.JPG through the normal display path while the app
 * state is still video/photo: we hook its first call (0x1435A -> 0x123A4) to know it started,
 * so features stop drawing on the logo. */
#define fw_poweroff_first ((uint32_t (*)(uint32_t, uint32_t, uint32_t, uint32_t))0x123a5)
volatile uint32_t poweroff_caller;     /* who called power off (its return address) */
uint32_t poweroff_c(uint32_t a0, uint32_t a1, uint32_t a2, uint32_t a3)
{
    shutting_down = 1;
    off_note(poweroff_caller);
    sdlog_flush();                               /* features/sdlog.c: the log up to now */
    return fw_poweroff_first(a0, a1, a2, a3);
}
/* at 0x1435A, 0x14355 has pushed 8 registers and taken 0x28 bytes: its caller's return
 * address is at sp + 0x44. Read it before anything else touches the stack. */
__attribute__((naked)) uint32_t hk_poweroff(void)              /* r0-r3 passed on untouched */
{
    __asm volatile(
        "push {r4, lr}\n"
        "ldr r4, [sp, #0x4c]\n"                     /* 0x44 + the 8 just pushed */
        "movw ip, #:lower16:poweroff_caller\n"
        "movt ip, #:upper16:poweroff_caller\n"
        "str r4, [ip]\n"
        "pop {r4, lr}\n"
        "b poweroff_c\n");
}

/* while recording, every 5 s, to RECLOG.TXT: frames shown, our OSD drawing time per frame and the
 * longest gap between two key-task scans (device: OK presses were lost, "msg send err" on the
 * peripheral task's queue while recording) */
extern uint32_t osd_ms;
static uint32_t perf_t, perf_n, scan_last, scan_gap;
static void perf_frame(void)
{
    uint32_t now = fw_ticks();
    perf_n++;
    if (now - perf_t < 5000) return;
    if (*(volatile uint8_t *)0x16a3a8 && perf_n)
        ((int (*)(const char *, uint32_t, uint32_t, uint32_t))0x266dd)(
            "perf: %d frames/5s, osd %d ms/frame, key task max gap %d ms\r\n", perf_n, osd_ms / perf_n, scan_gap);
    perf_t = now; perf_n = 0; osd_ms = 0; scan_gap = 0;
}

void rec_keyscan(void);
int hk_present(void *queue, uint16_t *frame)
{
    if (!inited) {
        inited = 1;
        for (const feature_t *const *f = features; *f; f++)
            if ((*f)->init) (*f)->init();
    }
    frames++;
    perf_frame();
    rec_keyscan();
#ifdef USB_PROBE
    probe_frame(frame);
#endif
    if (frame) {
        int st = shutting_down || usb_menu ? 0 : FW_STATE;  /* 0: no feature draws (power off, USB) */
        for (const feature_t *const *f = features; *f; f++)
            if ((*f)->frame) (*f)->frame(frame, st);
    }
    return fw_qpush(queue, frame);
}

/* idle (screen saver, auto off): features/idle.c */

/* ------------------------------------------------------------------ keys */
#define KTAB 0x16a38cu
static int rep_key = -1, rep_fired;
typedef void (*kfn_t)(uint16_t *);
static kfn_t orig[2][KEY_N];

/* diagnostics (debug overlay, features/debug.c): what the key task last did */
volatile uint32_t dbg_keys, dbg_orig_in, dbg_orig_out, dbg_last_key, dbg_swallowed, dbg_dropped;

/* A key held down is reported again every 40 scans (~0.8 s) while it stays down. Features that
 * act on a hold must act once per press: sys_key_repeat() tells them this hold is a repeat. */
static uint32_t hold_t[KEY_N];
static uint8_t hold_seen[KEY_N];
static int cur_repeat;
int sys_key_repeat(void) { return cur_repeat; }
uint32_t sys_ticks(void) { return fw_ticks(); }

void rec_stop_mark(void);
static void dispatch(uint16_t *p, int ev)
{
    dbg_keys++;
    uint32_t off = (uint32_t)p - (KTAB + 0x3a);
    uint32_t i = off / 12;
    if (off % 12 || i >= KEY_N) { dbg_dropped++; return; }
    int dur = *p;
    cur_repeat = 0;
    if (dur >= 40) {
        uint32_t now = fw_ticks();
        cur_repeat = hold_seen[i] && now - hold_t[i] < 1200;
        hold_t[i] = now;
        hold_seen[i] = 1;
    } else hold_seen[i] = 0;                /* a short press: the key was released */
    dbg_last_key = i | (uint32_t)ev << 4 | (uint32_t)(dur & 0xff) << 8;
    if ((int)i == rep_key && rep_fired) {          /* held UP/DOWN in a menu: our repeat moved */
        if (dur < 40) rep_key = -1, rep_fired = 0; /* released: no extra step */
        *p = 0;
        return;
    }
    ((int (*)(const char *, uint32_t, uint32_t, uint32_t))0x266dd)("key %d ev %d dur %d\r\n", i, (uint32_t)ev, (uint32_t)dur);  /* RECLOG.TXT */
    /* OK released in the video state: always a tap. The stock handler (0xF249) toggles recording
     * only for a press of <= 24 scan ticks and ignores longer ones there; while recording the key
     * task runs late and a tap could measure longer (device: OK did not stop a recording, the
     * remote did). Stock does nothing for a longer OK in that state, so nothing is lost. */
    if (keymap_run((int)i, dur)) { *p = 0; dbg_swallowed++; return; }    /* features/keymap.c */
    for (const feature_t *const *f = features; *f; f++)
        if ((*f)->key && (*f)->key((int)i, ev, dur)) { *p = 0; dbg_swallowed++; return; }
    /* only a press that reaches the stock OK handler (not one our key map or a feature took, such
     * as saving a calibration) */
    if ((int)i == 3 && ev == KEV_RELEASE && *(volatile uint16_t *)0x1941c0 == 0x100) {
        /* a second OK within 3 s of a start / stop is ignored: a stop takes up to 2 s (the audio
         * task's buffer), and a press meanwhile started a new recording (device, MOVI0037) */
        static uint32_t ok_at; static uint8_t ok_seen;
        uint32_t now = fw_ticks();
        if (ok_seen && now - ok_at < 3000) { *p = 0; return; }
        ok_seen = 1; ok_at = now;
        if (dur > 24) *p = 3;
        rec_stop_mark();                           /* osd.c: "Saving..." if this stops one */
    }
    kfn_t fn = orig[ev][i];
    dbg_orig_in++;
    if (fn) fn(p);
    dbg_orig_out++;
}
static void kw_press(uint16_t *p) { dispatch(p, KEV_RELEASE); }
static void kw_long(uint16_t *p) { dispatch(p, KEV_LONG); }

/* a short press of key i, as if the user pressed it (the stock handler under our wrapper) */
void sys_press(int i)
{
    if ((unsigned)i >= KEY_N || !orig[KEV_RELEASE][i]) return;
    volatile uint16_t *p = (volatile uint16_t *)(KTAB + 0x3a + 12 * i);
    uint16_t old = *p;
    *p = 3;
    orig[KEV_RELEASE][i]((uint16_t *)p);
    *p = old;
}

/* The USB menu (Mass storage / PC camera) and the USB modes run their own loop, 0x1BD9D, called
 * from 0x13420. Its key table (0xFA50 mode 5) is from the dashcam this firmware comes from: it
 * puts UP and DOWN on keys 1 and 2, so on this microscope the front UP / DOWN did nothing there
 * (the remote worked: it calls the handlers directly) and OK neither. While the loop runs we
 * give the front UP / DOWN / OK their actions, and features stop drawing (no crosshair or zoom
 * on the USB screens). */
#define fw_usb_loop ((uint32_t (*)(uint32_t, uint32_t))0x1bd9d)
#define fw_ok_key   ((uint32_t (*)(uint32_t))0x1035d)          /* the remote's OK action */
static void usb_up(uint16_t *p)   { ((void (*)(uint16_t *))0xf0a5)(p); }
static void usb_down(uint16_t *p) { ((void (*)(uint16_t *))0xf149)(p); }
static void usb_ok(uint16_t *p)   { *p = 0; fw_ok_key(5); }
static void kw_press(uint16_t *p);
/* key i has no handler in the current table: give it fn (through our wrapper) */
static void key_default(int i, kfn_t fn)
{
    volatile uint32_t *e = (volatile uint32_t *)(KTAB + 0x30 + 12 * i);
    if (e[0]) return;
    orig[KEV_RELEASE][i] = fn;
    e[0] = (uint32_t)kw_press;
}
static void usb_keys(void)
{
    key_default(5, usb_up);
    key_default(4, usb_down);
    key_default(3, usb_ok);
}
uint32_t hk_usb_menu(uint32_t a0, uint32_t a1)
{
    PROBE(7);
    usb_menu = 1;
    usb_keys();
    uint32_t r = fw_usb_loop(a0, a1);
    usb_menu = 0;
    usb_left = sys_ticks() | 1;
    PROBE(8);
    return r;
}

static void wrap_keys(void)
{
    for (int i = 0; i < KEY_N; i++) {
        volatile uint32_t *e = (volatile uint32_t *)(KTAB + 0x30 + 12 * i);
        kfn_t w[2] = {kw_press, kw_long};
        for (int k = 0; k < 2; k++) {
            kfn_t fn = (kfn_t)e[k];
            if (!fn || fn == w[k]) continue;
            orig[k][i] = fn;
            e[k] = (uint32_t)w[k];
        }
    }
}

/* Hold UP or DOWN in a menu to move fast. The stock key scanner (0xF7E9, every ~20 ms) moves on
 * release, and a held key only repeats every ~0.9 s. We hook its call (0x109E0): while UP or
 * DOWN stays down in the menu state we press it again ourselves:
 *   0.4 s: first step, then every 150 ms;  from 1.5 s: every 70 ms;  from 2.5 s: every 40 ms and
 *   sys_menu_repeat() = 2 (our lists then jump several items per step).
 * A new step is only sent once the menu has handled the previous one (sys_menu_moved), so a slow
 * redraw never queues steps up (no overshoot when the key is let go). The stock events of that
 * hold are swallowed (no extra step on release). */
#define fw_keyscan ((void (*)(void))0xf7e9)
#define fw_key_of  ((uint32_t (*)(uint32_t))0xf755)   /* ADC value -> key index (7 = none) */
/* The ADC result at KTAB is shared: the scanner alternates the key and battery channels, so
 * right after a scan it often holds the battery voltage. The scanner keeps the value of the key
 * being held in [0x1936EA] (0 when none; cleared for one scan when its own 40-scan repeat fires). */
#define HELD_ADC   (*(volatile uint16_t *)0x1936ea)
#define APP_STATE  (*(volatile uint16_t *)0x1941c0)
enum { K_DOWN = 4, K_UP = 5 };
static uint32_t rep_next, rep_t0, rep_up_t, rep_post_t;
static volatile int rep_pending;
#ifdef MENU_TIMING
/* timing build: how often the key task runs, how often we step, post -> menu latency */
static uint32_t tm_scans, tm_reps, tm_t, tm_scan_hz, tm_rep_hz, tm_lat;
void sys_timing(int *scan_hz, int *rep_hz, int *lat) { *scan_hz = (int)tm_scan_hz; *rep_hz = (int)tm_rep_hz; *lat = (int)tm_lat; }
#endif


int sys_menu_repeat(void)
{
    if (rep_key < 0 || !rep_fired) return 0;
    return fw_ticks() - rep_t0 >= 2500 ? 2 : 1;
}
void sys_menu_moved(void)
{
#ifdef MENU_TIMING
    if (rep_pending) tm_lat = fw_ticks() - rep_post_t;
#endif
    rep_pending = 0;
}

/* While recording the key task runs only every 0.6-1.7 s (device perf log), and the stock scan
 * (0xF7E9) needs OK seen on at least 2 scans in a row ([0x1936E4] > 1 at 0xF856) before its
 * release counts: a tap was almost never caught. The display task presents a frame every ~50 ms
 * then, so it also runs the stock scan (the scan itself skips if < 20 ms since the last one).
 * scan_busy: never both at once. The key task (priority 7) can preempt the display task (5) but
 * not the reverse, so it simply skips while the display task is inside the scan. */
static volatile uint8_t scan_busy;
void rec_keyscan(void)
{
    if (!*(volatile uint8_t *)0x16a3a8 || APP_STATE != 0x100 || scan_busy) return;
    scan_busy = 1;
    fw_keyscan();
    scan_busy = 0;
}

void zoom_watchdog(void);
void sdlog_tick(void);
void hk_keyscan(void)
{
    /* The peripheral task (keys, idle; table at 0xAECE8, priority 2 -> FreeRTOS 5: the create
     * wrapper 0x463B8 adds 3) sits below the video encoder and the software timers (6). While
     * recording it went up to 1.5 s without running (device perf log), and the key scan only
     * samples the ADC every 8th run, so most OK taps were never seen. It does little per scan:
     * once, from inside it, it moves itself to 7 with vTaskPrioritySet (0x47CF8, NULL = itself). */
    static uint8_t raised;
    if (!raised) {
        raised = 1;
        ((void (*)(void *, uint32_t))0x47cf9)(0, 7);
    }
    uint32_t t0 = fw_ticks();
    if (scan_last && t0 - scan_last > scan_gap) scan_gap = t0 - scan_last;
    scan_last = t0;
    if (!scan_busy) { scan_busy = 1; fw_keyscan(); scan_busy = 0; }
    zoom_watchdog();
    sdlog_tick();                                /* features/sdlog.c: the log to the SD card */
#ifdef USB_PROBE
    probe_scan();
#endif
    uint32_t v = HELD_ADC, now = fw_ticks();
    {   /* while recording, the raw key ADC (KTAB+0 >> 4) and the decoded value, when they change:
         * front keys are missed during recordings, the remote (IR, its own pin) is not; the mic
         * uses the same ADC then. RECLOG.TXT */
        static uint32_t last_raw = 0xffff, last_v = 0xffff;
        uint32_t raw = *(volatile uint16_t *)KTAB >> 4;
        if (*(volatile uint8_t *)0x16a3a8 && (raw + 40 < last_raw || raw > last_raw + 40 || v != last_v)) {
            ((int (*)(const char *, uint32_t, uint32_t, uint32_t))0x266dd)("adc %d held %d\r\n", raw, v, 0);
            last_raw = raw; last_v = v;
        }
    }
#ifdef MENU_TIMING
    tm_scans++;
    if (now - tm_t >= 1000) { tm_scan_hz = tm_scans; tm_rep_hz = tm_reps; tm_scans = tm_reps = 0; tm_t = now; }
#endif
    int k = -1;
    if (APP_STATE == 0x103 && v >= 300 && v - 300 <= 3796) {
        uint32_t i = fw_key_of(v);
        if (i == K_UP || i == K_DOWN) k = (int)i;
    }
    if (k < 0) {                                   /* nothing held (or not in a menu) */
        if (rep_key >= 0 && now - rep_up_t > 150) rep_key = -1, rep_fired = 0;  /* gone for good */
        return;
    }
    rep_up_t = now;
    if (k != rep_key) { rep_key = k; rep_fired = 0; rep_t0 = now; rep_next = now + 400; return; }
    if ((int32_t)(now - rep_next) < 0) return;
    if (rep_pending && now - rep_post_t < 400) return;     /* previous step not drawn yet */
    uint32_t held = now - rep_t0;
    rep_fired = 1;
    rep_next = now + (held < 1500 ? 150 : held < 2500 ? 70 : 40);
    rep_pending = 1;
    rep_post_t = now;
#ifdef MENU_TIMING
    tm_reps++;
#endif
    sys_press(k);
}

void hk_keymode(uint32_t mode)
{
    fw_keymode(mode);
    wrap_keys();
    if (usb_menu) usb_keys();                     /* table set again inside the USB loop */
}

/* ------------------------------------------------------------------ settings */
#define MCFG ((volatile uint8_t *)(0x193b6c + 0x180))
static uint8_t sum(void)
{
    uint8_t s = 0x5A;
    for (int i = 0; i < CFG_SIZE; i++) s = (uint8_t)((s << 1 | s >> 7) ^ MCFG[8 + i]);
    return s;
}
static int cfg_valid(void)
{
    return MCFG[0] == 'M' && MCFG[1] == 'O' && MCFG[2] == 'D' && MCFG[3] == 'C' && MCFG[4] == 1 && MCFG[5] == sum();
}

uint8_t cfg_get(int i)
{
    if ((unsigned)i >= CFG_SIZE || !cfg_valid()) return 0;
    return MCFG[8 + i];
}

void cfg_set(int i, uint8_t v)
{
    if ((unsigned)i >= CFG_SIZE) return;
    if (!cfg_valid()) {
        for (int k = 0; k < 8 + CFG_SIZE; k++) MCFG[k] = 0;
        MCFG[0] = 'M'; MCFG[1] = 'O'; MCFG[2] = 'D'; MCFG[3] = 'C'; MCFG[4] = 1;
    }
    MCFG[8 + i] = v;
    MCFG[5] = sum();
    FW_CFG_DIRTY = 1;
}

/* (features/usbfix.c explains this one: SD card mode, then replug) */
/* 0x133F8: a free frame for the USB screen */
#define fw_take_frame ((uint32_t (*)(uint32_t))0x6c91)
#define fw_sleep ((uint32_t (*)(uint32_t))0x48291)
#define POOL_FRAME0 0x1800000u                /* the pool's first frame (fixed at boot) */
uint32_t hk_usb_frame(uint32_t pool)
{
    for (int i = 0; i < 2000; i++) {
        uint32_t f = fw_take_frame(pool);
        if (f) return f;
        fw_sleep(1);
    }
    return POOL_FRAME0;                          /* never 0 */
}
