/* SPDX-License-Identifier: GPL-3.0-or-later
 * Which step of video_encode_start (0x9C54) failed: each step's call is wrapped and the last
 * failing step kept in enc_step, which the record log (offlog.c) stores as 70 + step with
 * "Record fail". Steps: 5 encoder start (0x936C), 6 audio start (0xE0B8) inside it.
 * (The packer steps 1-4 were checked on the device: they pass.) */
#include <stdint.h>
void asset_drop(uint32_t key);                        /* sdk/assets.c */

uint8_t enc_step;
typedef int (*step_t)(uint32_t, uint32_t, uint32_t);
static __attribute__((noinline)) int enc_try(uint32_t fn, int step, uint32_t a, uint32_t b, uint32_t c)
{
    if (step == 5) enc_step = 0;                     /* a new start attempt */
    int r = ((step_t)fn)(a, b, c);
    if (r < 0 && !enc_step) enc_step = (uint8_t)step;   /* the innermost failure (audio inside encoder start) */
    return r;
}
void mem_mark_rec(void);                              /* memstat.c */
int hk_enc5(uint32_t a, uint32_t b, uint32_t c)
{
    /* the recorder takes nearly the whole heap: give the menu icons back first (device log
     * 2026-12-13: after a visit to the menus, the audio's 396 KB found no room) */
    asset_drop(1 /* T_ICON2 */);
    int r = enc_try(0x936d, 5, a, b, c);
    mem_mark_rec();
    return r;
}
int hk_enc6(uint32_t a, uint32_t b, uint32_t c) { return enc_try(0xe0b9, 6, a, b, c); }

/* push a code onto the record log (offlog.c shows it) */
uint8_t cfg_get(int i);
void cfg_set(int i, uint8_t v);
#define CFG_RECLOG 23                                  /* mod.h: last 4 record events, newest first */
extern uint8_t sdlog_pending;
void rec_note(uint8_t code)
{
    sdlog_pending = 1;                                 /* features/sdlog.c: write the log out */
    for (int k = CFG_RECLOG + 3; k > CFG_RECLOG; k--) cfg_set(k, cfg_get(k - 1));
    cfg_set(CFG_RECLOG, code);
}



/* leaving the settings menus (0x1BF98, "Exit setting state", its call at 0x1BFA6): the menu
 * icons go back to the heap before the video state allocates its 2 MB and 1 MB buffers, so those
 * land where they do after power on. Device log 2026-12-13: after a menu visit everything sat
 * ~254 KB higher and the audio's 396 KB found no room at the top. */
uint32_t hk_menu_exit(uint32_t a, uint32_t b, uint32_t c, uint32_t d)
{
    uint32_t r = ((uint32_t (*)(uint32_t, uint32_t, uint32_t, uint32_t))0x1274d)(a, b, c, d);
    asset_drop(1 /* T_ICON2 */);
    return r;
}

/* Microphone ADC set-up (0x2C55C, inside the audio task's start) settles with a busy-wait,
 * 0x30E64(200): 200 waits for a hardware counter to advance ~1 ms each. The audio task has a
 * low priority and the encoder, packer and display tasks are busy right then, so on the device
 * it took 5.6 s (RECLOG.TXT trace, 2026-12-13) and the recorder's 5 s wait for the audio start
 * ran out ("OSMbox ack Fail", log 76 17), leaving the audio buffers allocated. Its two tail calls
 * (0x2C58A, 0x2C5A0) now sleep 200 ms instead, giving the CPU to the others meanwhile. */
uint32_t hk_adc_settle(uint32_t ms)
{
    return ((uint32_t (*)(uint32_t))0x48291)(ms);    /* RTOS sleep, ms */
}

/* the recorder's wait for the audio start's reply (0xE0EA: 0x4752C, 5000 ms): 15 s */
uint32_t hk_aud_ackwait(uint32_t box, uint32_t msg, uint32_t timeout, uint32_t d)
{
    (void)timeout;
    return ((uint32_t (*)(uint32_t, uint32_t, uint32_t, uint32_t))0x4752d)(box, msg, 15000, d);
}

/* No audio (the microscope has no microphone). Two halves, both needed:
 *  - the file: the packer set-up 0x91B4 (main file, call at 0x9CBA) opens a packer context and
 *    sets audio format 1 (PCM) in it (byte +1; param 1 of the setter 0x42224). Set to 0, the
 *    MOV writer's own "no audio" value (0x444B2), once the set-up is done. The context is NOT the
 *    handle: 0x91B4 stores the packer's function table at handle+0 and the context at handle+4
 *    (0x92D2). The first build of this wrote handle+1, corrupting the function table pointer:
 *    hard crash at the first record start (2026-12-13).
 *  - the audio task: video_encode_preview_start (0x9B20) always marks audio on (*0x15C530 = 1);
 *    cleared before the encoder's preview start (0x9448, call at 0x9BC4), so encoder start
 *    skips the audio start (0x9380) and stop skips its stop.
 * The first try (2026-12-13) did only the second half: the file still declared an audio track
 * and the writer stalled after 16 frames. Without audio the mic ADC no longer shares the
 * converter with the front keys (stray key readings while recording). */
uint32_t hk_pack_setup(uint32_t handle, uint32_t b, uint32_t c, uint32_t d)
{
    uint32_t r = ((uint32_t (*)(uint32_t, uint32_t, uint32_t, uint32_t))0x91b5)(handle, b, c, d);
    /* only when a packer was opened just now: mode byte 0 (0x91EC), success, table pointer set */
    if ((int32_t)r >= 0 && handle && **(volatile uint8_t **)(0x15c52c + 8) == 0 &&
        *(volatile uint32_t *)handle == 0x15ca34) {
        uint32_t ctx = *(volatile uint32_t *)(handle + 4);
        if (ctx) *(volatile uint8_t *)(ctx + 1) = 0;
    }
    return r;
}
uint32_t hk_noaudio(uint32_t a, uint32_t b, uint32_t c, uint32_t d)
{
    **(volatile uint32_t **)0x15c530 = 0;
    return ((uint32_t (*)(uint32_t, uint32_t, uint32_t, uint32_t))0x9449)(a, b, c, d);
}

/* Video file tags. At close the stock writer (0xDCF0, call at 0xDDFE) tags every MOV with
 * (c)ART, (c)cpy and (c)pub = "Generalplus" and (c)day = "2018-06-27" (Windows: contributing
 * artist "Generalplus"). Only the artist is written, "Digital Microscope"; no fake date. The tag
 * adder 0x44F88(ctx, key, value) keeps the pointers until the file is written: constants. */
uint32_t hk_meta(uint32_t ctx)
{
    if (!ctx) return (uint32_t)-1;
    ((void (*)(uint32_t, const char *, const char *))0x44f89)(ctx, "\xa9" "ART", "Digital Microscope");
    return 0;
}
