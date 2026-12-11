/* PC camera (USB UVC, MJPEG 1280x720) picture quality.
 *
 * The PC camera stream uses the video encoder task (message 0x900000 from the UVC task, the
 * same path as recording). Its parameters are set at 0xA680 in the encoder context 0x18AF28:
 * JPEG quality 50 (+0x60 / +0x64) and a frame buffer of 0x96000 B (+0x38) in that mode, or
 * quality 75 and 0x57800 B in the other one. The quality goes through 0x6AF5C(table, quality,
 * header) (IJG scaling of the standard tables, 12 call sites). While the PC camera streams (the
 * UVC task's start 0x2268C / stop 0x2272C) we replace that quality with ours. Nothing else is
 * encoded during that time, so photos and videos are not affected.
 *
 * Frame size grows with quality; the cap keeps a busy 720p frame well inside the frame buffer:
 * up to 95 with the 600 KB buffer, up to 85 with the 350 KB one.
 * Setting CFG_UVCQ: 0 high (85), 1 stock, 2 max (95, capped as above). */
#include "mod.h"

#define fw_qset   ((uint32_t (*)(uint32_t, uint32_t, uint32_t))0x6af5d)
#define fw_start  ((uint32_t (*)(void))0x2268d)
#define fw_stop   ((uint32_t (*)(void))0x2272d)
#define ENC       0x18af28u
#define ENC_BUF   (*(volatile uint32_t *)(ENC + 0x38))
#define ENC_W     (*(volatile uint32_t *)(ENC + 0x58))
#define ENC_H     (*(volatile uint32_t *)(ENC + 0x5c))

static volatile int streaming;
static uint8_t log_q, log_qused, have_log;

uint32_t hk_uvc_start(void)
{
    streaming = 1;
    have_log = 1;
    log_q = log_qused = 0;
    return fw_start();
}

uint32_t hk_uvc_stop(void)
{
    streaming = 0;
    return fw_stop();
}

uint32_t uvc_quality(uint32_t stock_q)
{
    int m = cfg_get(CFG_UVCQ);
    if (m == 1) return stock_q;
    uint32_t q = m == 2 ? 95 : 85;
    uint32_t cap = ENC_BUF >= 0x90000 ? 95 : 85;
    return q > cap ? cap : q;
}

uint32_t hk_jpeg_q(uint32_t table, uint32_t q, uint32_t hdr)
{
    if (streaming) {
        if (!log_q) log_q = (uint8_t)q;
        q = uvc_quality(q);
        log_qused = (uint8_t)q;
    }
    return fw_qset(table, q, hdr);
}

/* "PC camera 1280x720 q50>85 buf 600K", or 0 before any PC camera session since power-on */
char *uvc_info(char *p)
{
    if (!have_log) return 0;
    p = fmt_s(p, "PC camera ");
    p = fmt_u(p, ENC_W); *p++ = 'x'; p = fmt_u(p, ENC_H);
    p = fmt_s(p, " q"); p = fmt_u(p, log_q); *p++ = '>'; p = fmt_u(p, log_qused);
    p = fmt_s(p, " buf "); p = fmt_u(p, ENC_BUF >> 10); *p++ = 'K';
    *p = 0;
    return p;
}
