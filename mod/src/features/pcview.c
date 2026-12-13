/* SPDX-License-Identifier: GPL-3.0-or-later
 * Live picture on the screen while the PC camera streams (Tools > PC camera screen).
 *
 * Plugging the cable leaves the video-preview state, which stops the screen preview (message
 * 0x65000000, argument 6, to the display task). PC camera mode (0x17C38(0, 0x107), called at
 * 0x134C4) then sets the camera up exactly like video mode, display fields included, but never
 * starts the screen preview again. We start it right after, with the mode the live view uses
 * (*0x16A5B1), from a stopped preview, as a state entry does. Before PC camera ends we stop it
 * again (pcview_stop, from the 0x7018 handlers), so the live view's own start finds it stopped:
 * re-running the set-up on a running job froze the device (features/zoom.c).
 * docs/video_outputs.md has the details. */
#include "mod.h"

#define fw_disp_post ((void (*)(uint32_t, uint32_t))0x8c89)    /* message to the display task */
#define PREVIEW      0x65000000u
#define PREVIEW_MODE (*(volatile uint8_t *)0x16a5b1)
#define PREVIEW_STOP 6

static uint8_t on;

uint32_t hk_pc_mode(uint32_t a, uint32_t b)
{
    uint32_t r = ((uint32_t (*)(uint32_t, uint32_t))0x17c39)(a, b);
    if (cfg_get(CFG_PCVIEW) == 0 && !on) {
        on = 1;
        fw_disp_post(PREVIEW, PREVIEW_MODE);
    }
    return r;
}

void pcview_stop(void)
{
    if (on) {
        on = 0;
        fw_disp_post(PREVIEW, PREVIEW_STOP);
    }
}
