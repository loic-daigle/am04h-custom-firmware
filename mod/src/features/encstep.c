/* SPDX-License-Identifier: GPL-3.0-or-later
 * Which step of video_encode_start (0x9C54) failed: each step's call is wrapped and the last
 * failing step kept in enc_step, which the record log (offlog.c) stores as 70 + step with
 * "Record fail". Steps: 5 encoder start (0x936C), 6 audio start (0xE0B8) inside it.
 * (The packer steps 1-4 were checked on the device: they pass.) */
#include <stdint.h>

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
    int r = enc_try(0x936d, 5, a, b, c);
    mem_mark_rec();
    return r;
}
int hk_enc6(uint32_t a, uint32_t b, uint32_t c) { return enc_try(0xe0b9, 6, a, b, c); }

/* push a code onto the record log (offlog.c shows it) */
uint8_t cfg_get(int i);
void cfg_set(int i, uint8_t v);
#define CFG_RECLOG 23                                  /* mod.h: last 4 record events, newest first */
void rec_note(uint8_t code)
{
    for (int k = CFG_RECLOG + 3; k > CFG_RECLOG; k--) cfg_set(k, cfg_get(k - 1));
    cfg_set(CFG_RECLOG, code);
}

/* No audio: the microscope has no microphone, but video_encode_preview_start (0x9B20) always
 * marks audio on (writes 1 to the audio info at *0x15C530). Clearing it before the encoder's
 * preview start (0x9448, called at 0x9BC4) makes encoder start skip the audio task (0x9380:
 * audio info 0 -> no 0xE0B8), so its ~400 KB of buffers are never allocated, and stop skips it
 * too (0x94F0 only stops audio once its "started" flag is set). */
int hk_noaudio(uint32_t a, uint32_t b, uint32_t c, uint32_t d)
{
    **(volatile uint32_t **)0x15c530 = 0;
    return ((int (*)(uint32_t, uint32_t, uint32_t, uint32_t))0x9449)(a, b, c, d);
}
