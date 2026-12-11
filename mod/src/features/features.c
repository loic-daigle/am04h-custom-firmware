/* The features compiled into the firmware, in drawing order (null terminated). */
#include "mod.h"

extern const feature_t feat_motion, feat_crosshair, feat_scale, feat_freeze, feat_usbname, feat_debug;

const feature_t *const features[] = {
    &feat_motion,       /* first: it samples the camera picture before anything is drawn on it */
    &feat_crosshair,
    &feat_scale,        /* before freeze: it lets hold DOWN through */
    &feat_freeze,
    &feat_usbname,      /* init only: the PC Camera name */
    &feat_debug,        /* last: drawn on top (only does anything with -DDEBUG_OVERLAY) */
    0
};
