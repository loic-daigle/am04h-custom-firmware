/* Firmware (stock AM04H / DM9H main code) functions and structures, found by reverse engineering.
 * Addresses are RUNTIME addresses (code is decompressed to RAM 0x0, .data copied to 0x120000).
 * Thumb functions: call address = function | 1. */
#pragma once
#include <stdint.h>

#define CANVAS_W 1024           /* UI canvas = full LCD frame buffer, RGB565, stride 1024 */
#define CANVAS_H 600
#define UI_X0 388               /* the stock 320x240 menu is drawn at this offset inside it */
#define UI_Y0 180
#define KEY565 0x8C71           /* transparent colour */

typedef struct {                /* image descriptor used by every blit */
    uint16_t w, h;
    uint32_t key;               /* transparent colour (0x8C71) */
    uint16_t x, y;              /* canvas coordinates */
} fw_desc_t;

/* blit an RGB565 image: mode 1 = transparent key, 2 = recolour white->0x001F (selected) */
#define fw_blit        ((void (*)(uint16_t *canvas, const uint16_t *px, fw_desc_t *d, uint32_t mode))0x191b5)
/* decompress a named GPZP sprite from the resource pack and blit it */
#define fw_blit_named  ((int (*)(const char *name, uint16_t *canvas, fw_desc_t *d, uint32_t mode))0x192cd)
/* heap */
#define fw_malloc      ((void *(*)(uint32_t size))0x454fd)
#define fw_free        ((void (*)(void *p))0x45659)
/* debug printf to the UART */
#define fw_printf      ((int (*)(const char *fmt, ...))0x266dd)
