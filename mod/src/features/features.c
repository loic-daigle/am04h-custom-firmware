/* The features compiled into the firmware, in drawing order (null terminated). */
#include "../sdk/sdk.h"

extern const feature_t feat_crosshair, feat_keylog;

const feature_t *const features[] = {
    &feat_crosshair,
    &feat_keylog,
    0
};
