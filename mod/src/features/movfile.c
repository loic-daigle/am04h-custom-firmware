/* Video files: the tags and dates the stock MOV writer puts in every video. */
#include "mod.h"

/* Video file dates. The MOV writer gives the movie, track and media headers (mvhd 0x440D0 /
 * 0x440DA, tkhd 0x43DEC / 0x43DF6, mdhd 0x43F34 / 0x43F3E) a fixed creation and modification time,
 * 0xB9E3B1CE = 2002-10-29 03:32:30 (QuickTime: seconds since 1904-01-01), through the big-endian
 * writer 0x420E4(dst, value, bytes). We write the device clock's time instead (0x450A0 fills
 * sec, min, hour, day, month, year). The clock has no time zone: it is stored as is. */
uint32_t hk_mov_time(uint32_t dst, uint32_t val, uint32_t n)
{
    int32_t tm[8];
    ((void (*)(int32_t *))0x450a1)(tm);
    int32_t y = tm[5], m = tm[4];
    if (val == 0xb9e3b1ceu) {         /* the clock: year 2000+, month 1..12 */
        /* days since 1904-03-01 with a March-based year (Feb 29 last), + 60 for Jan / Feb 1904 */
        if (m <= 2) y--, m += 12;
        uint32_t yy = (uint32_t)(y - 1904);
        uint32_t days = 60 + yy * 365 + yy / 4 + (153u * (uint32_t)(m - 3) + 2) / 5 + (uint32_t)(tm[3] - 1);
        val = days * 86400u + (uint32_t)tm[2] * 3600u + (uint32_t)tm[1] * 60u + (uint32_t)tm[0];
    }
    return ((uint32_t (*)(uint32_t, uint32_t, uint32_t))0x420e5)(dst, val, n);
}
