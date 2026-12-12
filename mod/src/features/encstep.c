/* SPDX-License-Identifier: GPL-3.0-or-later
 * Which step of video_encode_start (0x9C54) failed: each step's call is wrapped and the last
 * failing step kept in enc_step, which the record log (offlog.c) stores as 70 + step with
 * "Record fail". Steps: 1/2 packer setup main/rear (0x91B4), 3/4 packer send main/rear (0x9328),
 * 5 encoder start (0x936C), 6 audio start (0xE0B8). */
#include <stdint.h>

uint8_t enc_step;
typedef int (*step_t)(uint32_t, uint32_t, uint32_t);
static __attribute__((noinline)) int enc_try(uint32_t fn, int step, uint32_t a, uint32_t b, uint32_t c)
{
    if (step == 1) enc_step = 0;                     /* a new start attempt */
    int r = ((step_t)fn)(a, b, c);
    if (r < 0) enc_step = (uint8_t)step;
    return r;
}
int hk_enc1(uint32_t a, uint32_t b, uint32_t c) { return enc_try(0x91b5, 1, a, b, c); }
int hk_enc2(uint32_t a, uint32_t b, uint32_t c) { return enc_try(0x91b5, 2, a, b, c); }
int hk_enc3(uint32_t a, uint32_t b, uint32_t c) { return enc_try(0x9329, 3, a, b, c); }
int hk_enc4(uint32_t a, uint32_t b, uint32_t c) { return enc_try(0x9329, 4, a, b, c); }
int hk_enc5(uint32_t a, uint32_t b, uint32_t c) { return enc_try(0x936d, 5, a, b, c); }
int hk_enc6(uint32_t a, uint32_t b, uint32_t c) { return enc_try(0xe0b9, 6, a, b, c); }
