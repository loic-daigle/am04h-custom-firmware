/* THEME - every colour and size of our UI in one place. Edit here, rebuild, done.
 *
 * Colours are written as RGB(r, g, b) with 0..255 components (stored as RGB565).
 * UI_SCALE is the size of the stock menus relative to their original 320x240 (3/2 = 1.5x);
 * the asset pack must be built at the same scale (build.py does both). */
#pragma once
#include "sdk/sdk.h"

/* ---- scale (menus, status icons) */
#ifndef SC_NUM
#define SC_NUM 3
#define SC_DEN 2
#endif

/* ---- palette (OpenScope dark) */
#define C_BG     RGB(11, 14, 19)       /* panels */
#define C_CARD   RGB(21, 26, 34)       /* header / footer cards, value chips */
#define C_TRACK  RGB(38, 45, 58)       /* outlines, separators, unselected chips */
#define C_ACCENT RGB(90, 200, 250)     /* selection pill, active tab outline */
#define C_TINT   RGB(31, 58, 73)       /* active tab fill */
#define C_TEXT   RGB(243, 245, 249)    /* text */
#define C_DIM    RGB(140, 150, 165)    /* secondary text */
#define C_SELTXT RGB(11, 14, 19)       /* text on the accent pill */
#define C_SELICO RGB(90, 200, 250)     /* selected row: glyph colour on its dark tile */
#define C_TABICO RGB(140, 225, 255)    /* active tab glyph */

/* ---- menus (old 320x240 units, scaled by UI_SCALE) */
#define TAB_CHIP_H 30                  /* height of the active tab chip in the header (stock art: 25) */
#define TAB_GAP    16                  /* gap between header tab slots */
/* footer hint widths in px (visible part of the icons at 1.5x: MODE+back, the 2 arrows, OK) */
#define FT_W_MODE  85
#define FT_W_PAIR  52
#define FT_W_OK    37

/* ---- overlays */
#define C_LINE   RGB(255, 255, 255)    /* crosshair / grid lines */
#define C_HALO   RGB(0, 0, 0)          /* their halo */
#define A_LINE   15                    /* opacity 0..16 */
#define A_HALO   6

/* ---- mod menu (sizes in px on the 1024x600 screen) */
#define MM_W     480                   /* panel width */
#define MM_ROW   48                    /* row height */
#define MM_HDR   60                    /* header height */
#define MM_FTR   44                    /* footer height */
#define MM_R     18                    /* panel corner radius */
