/* The features compiled into the firmware, in drawing order (null terminated). */
#include "mod.h"

extern const feature_t feat_crosshair, feat_modmenu, feat_freeze;

const feature_t *const features[] = {
    &feat_crosshair,
    &feat_freeze,
    &feat_modmenu,      /* last: drawn on top */
    0
};
