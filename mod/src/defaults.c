/* Our defaults: applied whenever the firmware resets its settings (Setup > Default setting, and
 * the first boot / a damaged settings sector). The firmware's reset (0x11D49) clears the whole
 * 512-byte settings sector (our Tools settings included, back to 0 = their defaults), loads its
 * factory values and sanitises them; then we write the values below on top.
 *
 * Byte offsets in the settings sector (0x193B6C), mapped with the firmware's own settings code
 * (option index -> value):
 *   0x00 language (1 English)       0x01 auto power off (0 off, 1 3 min, 2 5 min, 3 10 min)
 *   0x04 ISO (0 auto, 1 100, 2 200) 0x0B photo quality (0 high, 1 standard, 2 economic)
 *   0x0F photo resolution (0 16M .. 6 2MHD 1920x1080 .. 8 VGA)
 *   0x11 sharpness (0 intensive, 1 standard, 2 soft)
 *   0x12 video date stamp (0 off, 1 on)   0x14 burst (0 off, 1 on)
 *   0x0D parking / G-sensor level (0 off)   0x23 loop recording minutes (0 off)
 *   0x22 light source frequency (0 50 Hz, 1 60 Hz)   0x32 video resolution (0 1080p, 1 720p)
 *   0x33 screen saver (like auto power off)          0x34 photo date stamp (0 off, 1 date, 2 date+time)
 *   0x35 date format (0..2)          0x46 line assist (0 off, 1 on) */
#include "features/mod.h"

static const uint8_t ours[][2] = {
    {0x22, 1},      /* 60 Hz: North American mains (50 Hz makes LED / fluorescent light flicker) */
    {0x12, 0},      /* no date burned into videos */
    {0x34, 0},      /* no date burned into photos */
    {0x0B, 0},      /* photos in high quality */
    {0x23, 0},      /* loop recording off (dashcam: deletes old videos; features/dashcam.c) */
    {0x0D, 0},      /* parking mode / G-sensor off (features/dashcam.c) */
};

#define CFG ((volatile uint8_t *)0x193b6c)
#define fw_reset ((uint32_t (*)(uint32_t, uint32_t, uint32_t, uint32_t))0x11d49)

uint32_t hk_defaults(uint32_t a0, uint32_t a1, uint32_t a2, uint32_t a3)
{
    uint32_t r = fw_reset(a0, a1, a2, a3);
    for (unsigned i = 0; i < sizeof ours / sizeof ours[0]; i++) CFG[ours[i][0]] = ours[i][1];
    CFG[0x44] = 1;                     /* dirty: saved with the rest at power off */
    return r;
}

/* Keep the settings across firmware updates. After writing a new firmware, the stock updater
 * marks the settings as invalid (0x12F26: byte +6 = 0x55 instead of 0xEE) and saves them
 * (0x12F2A -> 0x12874), so the next boot resets everything to defaults. Our layout of the
 * settings does not change between our versions, so we put the valid mark back before that
 * save. This runs in the firmware doing the update: it works from the update after this one. */
#define fw_cfg_save ((uint32_t (*)(uint32_t, uint32_t, uint32_t, uint32_t))0x12875)
uint32_t hk_upgrade_save(uint32_t a0, uint32_t a1, uint32_t a2, uint32_t a3)
{
    if (CFG[6] == 0x55) CFG[6] = 0xEE;
    return fw_cfg_save(a0, a1, a2, a3);
}
