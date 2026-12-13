/* SPDX-License-Identifier: GPL-3.0-or-later */
#include <stdint.h>
void rec_note(uint8_t code);                          /* encstep.c: record log */

/* The audio task's buffers (its start, 0xE2FA, calls 0x9914 at 0xE33E): six buffers of
 * `size` (66 KB when recording), which 0x9914 takes as ONE 16-aligned block of 6 x size
 * (396 KB) and points [audio info +0x18 .. +0x2C] at base + i x size. The recorder leaves only
 * ~600 KB of the heap, in pieces: after a visit to the menus no piece held 396 KB although
 * ~590 KB were free (device RECLOG.TXT, 2026-12-13: holes of 139, 97, 150 and 198 KB), so the
 * audio failed (log 20). The six buffers are used one by one, so when the one block does not
 * fit, six separate ones are taken; hk_aud_free (0x9968's free at 0x9982) then frees all six. */
#define fw_malloc_align ((void *(*)(uint32_t, uint32_t))0x45591)
#define fw_free_mem     ((void (*)(void *))0x45659)
#define AUD_BUF(i)      (((void *volatile *)(*(volatile uint32_t *)0x15c530 + 0x18))[i])
static uint8_t aud_split;
int hk_aud_alloc(uint32_t size)
{
    uint32_t n = (size + 15) & ~15u;
    *(volatile uint8_t *)0x169fa8 = 0;                     /* as 0x9914 does first */
    uint8_t *one = fw_malloc_align(6 * n, 16);
    aud_split = one == 0;
    for (int i = 0; i < 6; i++) {
        void *b = one ? one + i * n : fw_malloc_align(n, 16);
        AUD_BUF(i) = b;
        if (!b) {                                           /* not even six pieces */
            while (--i >= 0) { fw_free_mem(AUD_BUF(i)); AUD_BUF(i) = 0; }
            aud_split = 0;
            rec_note(20);
            return -1;
        }
    }
    return 0;
}
void hk_aud_free(void *first)
{
    if (!aud_split) { fw_free_mem(first); return; }
    for (int i = 0; i < 6; i++) if (AUD_BUF(i)) fw_free_mem(AUD_BUF(i));
    aud_split = 0;
}
