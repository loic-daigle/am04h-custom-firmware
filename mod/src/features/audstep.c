/* SPDX-License-Identifier: GPL-3.0-or-later */
#include <stdint.h>

/* inside the audio task's start (0xE2FA): buffer allocation (0x9914, ~400 KB) and the two buffer
 * setups (0x99BC, 0x99EC). A failure is logged as 20 / 21 / 22. */
void rec_note(uint8_t code);                          /* encstep.c */
typedef int (*f3_t)(uint32_t, uint32_t, uint32_t);
static __attribute__((noinline)) int aud_try(uint32_t fn, uint8_t code, uint32_t a, uint32_t b, uint32_t c)
{
    int r = ((f3_t)fn)(a, b, c);
    if (r < 0) rec_note(code);
    return r;
}
int hk_aud_alloc(uint32_t a, uint32_t b, uint32_t c) { return aud_try(0x9915, 20, a, b, c); }
int hk_aud_buf1(uint32_t a, uint32_t b, uint32_t c) { return aud_try(0x99bd, 21, a, b, c); }
int hk_aud_buf2(uint32_t a, uint32_t b, uint32_t c) { return aud_try(0x99ed, 22, a, b, c); }
