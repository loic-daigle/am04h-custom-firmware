/* The features compiled into the firmware, in drawing order (null terminated). */
#include "mod.h"

extern const feature_t feat_motion, feat_crosshair, feat_scale, feat_zoom, feat_freeze, feat_usbname, feat_debug, feat_recpill;

const feature_t *const features[] = {
    &feat_motion,       /* first: it samples the camera picture before anything is drawn on it */
    &feat_crosshair,
    &feat_scale,        /* before zoom and freeze: measuring takes UP/DOWN */
    &feat_zoom,         /* short UP/DOWN in the live view */
    &feat_freeze,
    &feat_usbname,      /* init only: the PC Camera name */
    &feat_recpill,      /* "Saving..." / "Saved!" after a stop (osd.c) */
    &feat_debug,        /* last: drawn on top (only does anything with -DDEBUG_OVERLAY) */
    0
};
