/* Dashcam behaviours of the stock firmware (a GeneralPlus car-camera SDK), turned off for a
 * microscope. Each hook changes one call, and only to what the firmware already does in a
 * normal case. Mapped 2026-12-12, docs/own_logic.md.
 *
 *  - Every new video file first asks 0x1FB1C for room for a whole segment plus a reserve
 *    ((+0x2EC + +0x2F0) MB). If that much is not free, it deletes the oldest videos (MOVI####,
 *    not photos or protected files) with loop recording on (settings 0x23), and refuses with it
 *    off. Both are wrong here: the first deleted videos, the second (the first version of this
 *    file, which forced "off") stopped every recording after 2-3 s on a card with less free
 *    space than a segment (device, 2026-12-12). The four calls (0x20582, 0x20A02, 0x20B02,
 *    0x20B14) now get a plain check: record if 64 MB (or the whole need, if smaller) is free.
 *    Nothing is ever deleted; the recorder stops by itself when the card really fills
 *    ("Video Record Stop [NO free space]").
 *  - A second deleter runs from the storage task's timer (0x1FF78, "Step Delete"): below a free
 *    space threshold it deletes the oldest video. Its free-space read (0x1FFA6) says plenty: it
 *    takes its normal "enough room" path. (The recorder checks free space on its own.)
 *  - HDMI unplugged: the peripheral task sends "HDMI removed" (0x703C), which takes the UI back
 *    to the built-in screen, then powers off (0x107F8). The power-off is skipped. (The power key
 *    and auto power off on HDMI already send 0x703C without powering off.)
 *  - Parking mode: at power off the G-sensor is armed to wake the device on a bump (0x144D2 ->
 *    0x38389, level = settings 0x0D); a bump-wake then starts recording (0xFE20 -> 0x7007) and
 *    powers off when "time over". Always armed with level 0 (interrupts off, both chip drivers),
 *    and the wake flag read at 0xFE32 says no (no recording at power-on). Without a G-sensor
 *    chip (type 0x15C670 = 0) none of this ran anyway.
 *  - Reverse camera: rear sensor plug (GPIO 0x45) and reverse gear (GPIO 0x44) polled from a
 *    peripheral message (0x1097A -> 0x10511), switching the display. There is no rear camera:
 *    not polled (same as a stable pin, which is what the device shows today). */
#include "mod.h"

#define fw_card_free ((uint64_t (*)(int))0x5a669)
#define fw_status_icon ((void (*)(uint32_t, uint32_t))0x13065)
#define ROOM_MIN (64u << 20)
uint32_t hk_room(uint32_t need)                                          /* the four 0x1FB1C calls */
{
    uint32_t want = need < ROOM_MIN ? need : ROOM_MIN;
    if (fw_card_free(2) >= want) return 0;
    fw_status_icon(0x99, 0xffff);                 /* "card full", as 0x1FB1C does */
    return 0xffffffffu;
}
uint64_t hk_autodel_free(int drive) { (void)drive; return 1ull << 40; }  /* 0x1FFA6: 1 TB free */
uint32_t hk_hdmi_out_off(void) { return 0; }                             /* 0x107F8 */
#define fw_park ((uint32_t (*)(uint32_t))0x38389)
uint32_t hk_park(uint32_t level) { (void)level; return fw_park(0); }     /* 0x144D2 */
uint32_t hk_gsensor_woke(void) { return 0; }                             /* 0xFE32 */
uint32_t hk_rear_poll(void) { return 0; }                                /* 0x1097A */
