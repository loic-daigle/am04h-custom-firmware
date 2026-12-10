/* The name a computer shows for the microscope in PC Camera mode (Windows Camera, OBS, Zoom...).
 * Stock: "GENERAL - UVC " by "GENERAL" (Generalplus demo strings). The USB string descriptors are
 * in RAM (copied from the data image at boot, used when the cable is plugged in), so we rewrite
 * them at startup, keeping each one inside its stock slot.
 * Windows may keep showing the old name for a device it already knows until it is reinstalled. */
#include "mod.h"

#define PRODUCT ((volatile uint8_t *)0x15c860)     /* string 2: 30-byte slot */
#define MAKER   ((volatile uint8_t *)0x15c880)     /* string 1: 16-byte slot */

static void put(volatile uint8_t *d, int slot, const char *s)
{
    if (d[1] != 3 || d[0] != slot) return;        /* not the stock layout: leave it */
    int n = 0;
    while (s[n] && 2 + 2 * (n + 1) <= slot) { d[2 + 2 * n] = (uint8_t)s[n]; d[3 + 2 * n] = 0; n++; }
    d[0] = (uint8_t)(2 + 2 * n);
}

static void init(void)
{
    put(PRODUCT, 30, "USB Microscope");
    put(MAKER, 16, "Annlov");
}

const feature_t feat_usbname = { "usbname", init, 0, 0 };
