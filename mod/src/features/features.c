/* The features compiled into the firmware, in drawing order (null terminated). */
#include "mod.h"

extern const feature_t feat_crosshair, feat_modmenu, feat_freeze, feat_debug;

const feature_t *const features[] = {
    &feat_crosshair,
    &feat_freeze,
    &feat_modmenu,
    &feat_debug,        /* last: drawn on top (only does anything with -DDEBUG_OVERLAY) */
    0
};
