/* BIOS-style setup screen. Pure C, so it can be drawn and checked on a PC. */
#pragma once
#include "render.h"

enum { UI_LAYOUT, UI_STYLE, UI_HINT, UI_SERIAL, UI_HOLIDAYS, UI_HALLOWEEN, UI_NEWYEAR, UI_SAVE, UI_ROWS };

typedef struct {
    int row, dirty, ask_exit, info_page;
    int ami_tab, ami_item, ask_save;   /* AMI (Aptio-style) menu only */
    int year, month, day;       /* year 0 = clock not set */
    const char *module;         /* module state text */
    const char *status;         /* result of the last action */
    const char *report, *log;   /* info page: detected values, config.ini problems */
} ui_state;

/* AMI menu input: step = left/right (screen), move = up/down (item), enter = A.
 * Returns 1 when the app should close without saving. */
int ui_ami_input(bsnx_info *info, ui_state *s, int step, int move, int enter);
/* The picture the highlighted row is about. */
void ui_preview_info(const bsnx_info *info, const ui_state *s, bsnx_info *out);
/* Draws the screen into fb; scratch is another BSNX_W*BSNX_H buffer for the preview. */
void ui_draw(const bsnx_info *info, const ui_state *s, uint32_t *fb, uint32_t *scratch);
