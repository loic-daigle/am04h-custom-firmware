/* Our menu engine (menu.c) and the skin drawing it uses (ui_menu.c). */
#pragma once
#include <stdint.h>

typedef struct {
    uint32_t icon;              /* ICON2 key: a stock icon address or one of ours */
    uint16_t id;                /* stock string id (label + value from the firmware), when label is 0 */
    const char *label, *value;  /* our own row text */
} skin_row_t;

typedef struct {
    int ntabs, active;
    uint32_t tab_icon[6];
    uint16_t title_id;          /* stock title string, or */
    const char *title;          /* our own */
    const skin_row_t *rows;
    int nrows, sel;             /* sel -1: no selection bar (just opened, like stock) */
    int pageno;                 /* draw the page number (stock leaves it out under an option list) */
} skin_page_t;

void skin_page(uint16_t *canvas, const skin_page_t *p);
void skin_options(uint16_t *canvas, const char *const *opts, int n, int sel);
uint8_t *skin_str(uint16_t id);   /* malloc'd (fw_free) */
int skin_lang(void);
