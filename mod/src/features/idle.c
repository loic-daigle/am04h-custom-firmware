/* Idle: what keeps the screen saver and auto power off away. All the rules are here.
 *
 * The stock idle check 0xFBF0 (peripheral task, every scan) counts idle time in [0x1936DC]
 * (+4 per call, >> 7 = s), reset by a front key (0xF7BC). Past the Screen saver delay it turns
 * the backlight off (message 0x600B); past the Auto power off delay it powers off. Stock only
 * skips auto off while recording. We hook its call (0x109DC, hk_idle) and keep its timers.
 *
 * Two kinds of rules:
 *  - HOLD: while one is true, the idle time stays at 0 (table `holds`, checked every scan).
 *  - ACTIVITY: something happened that counts like a button press: idle_activity(how).
 *    Today: motion in the picture (features/motion.c), a remote key (features/remote.c).
 * A new rule is one line in `holds`, or one idle_activity() call where the event is seen. */
#include "mod.h"

#define IDLE       (*(volatile uint32_t *)0x1936dc)   /* idle time, reset by any key */
#define KEYS_SEEN  (*(volatile uint16_t *)0x16a426)   /* > 2: the idle task wakes a dark screen */
#define RECORDING  (*(volatile uint8_t *)0x16a3a8)    /* recording or playing a video */
#define DISP_MODE  (*(volatile uint8_t *)0x169d48)    /* 1 LCD, 3 HDMI */
#define fw_idle    ((void (*)(void))0xfbf1)
#define fw_lcd     ((void (*)(uint32_t))0xf719)        /* backlight on / off */

static volatile uint32_t awake_until;
volatile uint32_t dbg_idle_held;
volatile uint8_t dbg_idle_why;                         /* 1 + index of the last hold that applied */

/* a feature asks to stay on for the next 2 s (calls it again while it needs to) */
void sys_keep_awake(void) { awake_until = sys_ticks() + 2000; }

static int recording(void) { return RECORDING != 0; }
static int on_hdmi(void)   { return DISP_MODE == 3; }    /* nobody touches the keys watching a TV */
static int asked(void)     { return (int32_t)(awake_until - sys_ticks()) > 0; }  /* frozen picture, calibration */

static int (*const holds[])(void) = {
    recording,
    on_hdmi,
    asked,
};

void hk_idle(void)
{
    for (unsigned i = 0; i < sizeof holds / sizeof holds[0]; i++)
        if (holds[i]()) {
            IDLE = 0;
            dbg_idle_held++;
            dbg_idle_why = (uint8_t)(i + 1);
            break;
        }
    fw_idle();
}

void idle_activity(int how)
{
    IDLE = 0;
    if (how == IDLE_WAKE_NOW) fw_lcd(1);                 /* as a front key does (0xF7BC) */
    else if (how == IDLE_WAKE_TASK) KEYS_SEEN = 3;        /* the idle task turns the screen back on */
}

