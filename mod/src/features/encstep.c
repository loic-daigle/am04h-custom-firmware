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


/* inside the audio task's start (0xE2FA): its buffer allocation (0x9914, ~400 KB in one
 * piece). A failure is logged as 20: then memory is what stops recordings. */
int hk_aud_alloc(uint32_t size)
{
    int r = ((int (*)(uint32_t))0x9915)(size);
    if (r < 0) rec_note(20);
    return r;
}

/* Audio buffer length. The audio task's start (0xE2FA) picks its buffers from one flag (bit
 * 0x80 of the encoder flags, 0x9900): clear (recording) = 32000 samples per buffer (2 s at
 * 16 kHz), 6 x 66 KB; set = 2048 samples (0.128 s), 6 x 6 KB, used when the audio goes to USB.
 * Stopping waits for the current buffer to finish, so a stop took up to 2 s (device,
 * 2026-12-13). Only this one read sees the flag set: the sizes, count and timing it picks come
 * as a consistent set, and every other read (where the audio goes) sees the real flags. */
uint32_t hk_aud_len(void)
{
    return ((uint32_t (*)(void))0x9901)() | 0x80;
}
