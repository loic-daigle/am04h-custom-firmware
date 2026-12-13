/* SPDX-License-Identifier: GPL-3.0-or-later
 * Free memory, for Setup > Version. The firmware's allocator (gp_malloc 0x454FC, state at
 * 0x1769B0) keeps its used blocks in a list: each block holds the address of the next one and
 * the end of its own used area; the gaps between are free. Walked with the scheduler stopped,
 * like gp_malloc does (0x47FA4 / 0x480E8). The largest gap is what one big request can get. */
#include "mod.h"

#define HEAP_HEAD (*(volatile uint32_t *)(0x1769b0 + 8))

uint32_t mem_rec;                                     /* largest free block once recording runs (KB) */

static uint32_t scan(uint32_t *largest)
{
    uint32_t total = 0, big = 0;
    ((void (*)(void))0x47fa5)();
    uint32_t cur = HEAP_HEAD;
    for (int n = 0; cur && n < 100000; n++) {
        uint32_t next = *(volatile uint32_t *)cur;
        if (!next) break;
        uint32_t gap = next - ((volatile uint32_t *)cur)[1];
        if (gap < 0x4000000) { total += gap; if (gap > big) big = gap; }
        cur = next;
    }
    ((void (*)(void))0x480e9)();
    *largest = big;
    return total;
}

/* called once the encoder has started (features/encstep.c): the low point while recording */
void mem_mark_rec(void)
{
    uint32_t big;
    scan(&big);
    mem_rec = big >> 10;
}

static char *mb(char *p, uint32_t kb)                 /* "12.3" */
{
    p = fmt_u(p, kb >> 10);
    *p++ = '.';
    return fmt_u(p, (kb & 1023) * 10 >> 10);
}

/* "RAM free 12.3 MB, block 8.1": free in all and the largest free block; once something was
 * recorded, the largest free block while that recording ran: "RAM free 12.3 MB, rec block 7.9" */
char *mem_info(char *p)
{
    uint32_t big, total = scan(&big);
    p = mb(fmt_s(p, "RAM free "), total >> 10);
    p = mb(fmt_s(p, mem_rec ? " MB, rec block " : " MB, block "), mem_rec ? mem_rec : big >> 10);
    *p = 0;
    return p;
}
