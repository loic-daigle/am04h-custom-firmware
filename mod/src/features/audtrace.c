/* SPDX-License-Identifier: GPL-3.0-or-later
 * Trace of the audio task's start (0xE2FA ...), for C:\RECLOG.TXT (features/sdlog.c).
 * Device log 2026-12-13: after a USB session the first recording's audio start did not answer
 * within 5 s ("[avi_audio_record_start] OSMbox ack Fail"), and the firmware prints nothing in
 * between. Each step prints when it is done (with its result and the time); they always run in
 * this order, so a hang is in the step after the last one printed: the buffer picks (0xE23C), the buffer set-ups (0x99BC / 0x99EC), the microphone ADC set-up
 * (0x9A44: 0x2C55C, 0x2C5B0, 0x2C764, 0x2C648) and the reply (0x471BC). */
#include <stdint.h>

#define fw_log ((int (*)(const char *, uint32_t, uint32_t, uint32_t))0x266dd)
typedef uint32_t (*f4_t)(uint32_t, uint32_t, uint32_t, uint32_t);

static __attribute__((noinline)) uint32_t step(const char *tag, uint32_t fn, uint32_t a, uint32_t b, uint32_t c, uint32_t d)
{
    uint32_t r = ((f4_t)fn)(a, b, c, d);
    fw_log("aud %s = %d\r\n", (uint32_t)tag, r, 0);
    return r;
}
#define TRACE(name, fn, tag) \
    uint32_t name(uint32_t a, uint32_t b, uint32_t c, uint32_t d) { return step(tag, fn, a, b, c, d); }

TRACE(hk_at_buf1,  0xe23d,  "buf1")
TRACE(hk_at_buf2,  0xe23d,  "buf2")
TRACE(hk_at_set1,  0x99bd,  "set1")
TRACE(hk_at_set2,  0x99ed,  "set2")
TRACE(hk_at_adc1,  0x2c55d, "adc1")
TRACE(hk_at_adc2,  0x2c5b1, "adc2")
TRACE(hk_at_adc3,  0x2c765, "adc3")
TRACE(hk_at_adc4,  0x2c649, "adc4")
TRACE(hk_at_reply, 0x471bd, "reply")
