/* The features compiled into the firmware, in drawing order (null terminated). */
#include "mod.h"

extern const feature_t feat_crosshair, feat_keylog, feat_modmenu, feat_freeze;

const feature_t *const features[] = {
    &feat_crosshair,
    &feat_keylog,       /* before modmenu: logs keys the menu swallows */
    &feat_freeze,
    &feat_modmenu,      /* last: drawn on top */
    0
};
