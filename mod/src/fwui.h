/* Firmware text API (used by the menu skin and the OSD). */
#pragma once
#include <stdint.h>

typedef struct {
    uint16_t color, font, x, y, stride, clip_h, lang, id;
    uint32_t row0;
} fw_text_t;
_Static_assert(sizeof(fw_text_t) == 20, "fw_text_t");
typedef struct {
    uint16_t color, font, x, y, stride, clip_h;
    const char *str;
} fw_text2_t;

#define fw_text        ((int (*)(uint16_t *, fw_text_t *, uint32_t))0x154e1)
#define fw_text2       ((int (*)(uint16_t *, fw_text2_t *, uint32_t))0x15565)
#define fw_measure     ((int (*)(fw_text_t *, uint16_t *))0x14b95)
#define fw_string_load ((uint8_t *(*)(uint32_t lang, uint32_t id))0x14a59)

