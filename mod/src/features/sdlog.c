/* SPDX-License-Identifier: GPL-3.0-or-later
 * Firmware log on the SD card: C:\RECLOG.TXT.
 *
 * The firmware prints a running log through one function (0x266DC): it formats each line with
 * vsnprintf (0x7D838, called at 0x2670A) into a 512-byte buffer, then sends it to the serial
 * port, which nobody reads. We copy each formatted line, with a timestamp, into a 16 KB ring in
 * RAM. The ring is written to the card later, from the key task (hk_keyscan), when a recording
 * event was logged and nothing is recording or on USB; and at power off. Never from inside the
 * print hook: the printing task may hold the file system lock.
 *
 * File functions (wrappers that take the FS lock themselves): open 0x5A750 (path, 0x402 = read /
 * write, create, no truncate; as the MOV packer appends), lseek 0x5A6CC (fd, 0, 2 = end),
 * write 0x5A9E8 (fd, buf, n), close 0x5A1AC (fd). */
#include "mod.h"

#define fw_vsnprintf ((int (*)(char *, uint32_t, const char *, void *))0x7d839)
#define fw_open      ((int (*)(const char *, uint32_t))0x5a751)
#define fw_lseek     ((int (*)(int, int, int))0x5a6cd)
#define fw_write     ((int (*)(int, const void *, uint32_t))0x5a9e9)
#define fw_close     ((int (*)(int))0x5a1ad)
#define RECORDING    (*(volatile uint8_t *)0x16a3a8)
#define USB_MODE     (*(volatile uint8_t *)0x1936e1)
#define RING         16384u

static char *ring;
static uint32_t total, flushed;                    /* bytes ever added / ever written to the card */
static uint8_t line_start = 1, busy;
uint8_t sdlog_pending;

static void put(char c)
{
    ring[total % RING] = c;
    total++;
}

/* 0x2670A: the print function's vsnprintf. The line is copied after it is formatted. */
int hk_logline(char *buf, uint32_t size, const char *fmt, void *ap)
{
    int n = fw_vsnprintf(buf, size, fmt, ap);
    if (n <= 0 || !ring || busy) return n;
    busy = 1;
    for (const char *p = buf; *p; p++) {
        if (line_start) {                              /* "[  12.345] " */
            char t[16], *q = t;
            uint32_t ms = sys_ticks();
            *q++ = '[';
            q = fmt_u(q, ms / 1000);
            *q++ = '.';
            uint32_t f = ms % 1000;
            *q++ = (char)('0' + f / 100); *q++ = (char)('0' + f / 10 % 10); *q++ = (char)('0' + f % 10);
            *q++ = ']'; *q++ = ' ';
            for (char *r = t; r < q; r++) put(*r);
            line_start = 0;
        }
        if (*p == '\r') continue;
        put(*p);
        if (*p == '\n') line_start = 1;
    }
    busy = 0;
    return n;
}

/* the new part of the ring to C:\RECLOG.TXT */
void sdlog_flush(void)
{
    if (!ring || total == flushed) return;
    int fd = fw_open("C:\\RECLOG.TXT", 0x402);
    if (fd < 0) return;
    fw_lseek(fd, 0, 2);
    if (total - flushed > RING) {                     /* overwritten before it was written */
        static const char lost[] = "\n[... lines lost ...]\n";
        fw_write(fd, lost, sizeof lost - 1);
        flushed = total - RING;
    }
    uint32_t end = total;                             /* lines added meanwhile go next time */
    while (flushed < end) {
        uint32_t at = flushed % RING, n = end - flushed;
        if (n > RING - at) n = RING - at;
        if (fw_write(fd, ring + at, n) <= 0) break;
        flushed += n;
    }
    fw_close(fd);
}

/* key task, every scan: the ring is made here (a task, not inside a print), and written out
 * once a recording event was logged and the card is free */
void sdlog_tick(void)
{
    if (!ring) {
        ring = fw_malloc(RING);
        if (ring) {
            static const char hello[] = "\n===== power on (custom firmware " MOD_VERSION ") =====\n";
            for (const char *p = hello; *p; p++) put(*p);
        }
        return;
    }
    if (sdlog_pending && !RECORDING && !USB_MODE) {
        sdlog_pending = 0;
        sdlog_flush();
    }
}
