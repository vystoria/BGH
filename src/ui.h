/* BIOS-style setup screen. Pure C, so it can be drawn and checked on a PC. */
#pragma once
#include "render.h"
#include "hekate.h"

#ifndef BSNX_VERSION            /* set from APP_VERSION in the Makefile */
#define BSNX_VERSION "1.6.0"
#endif

enum { UI_LAYOUT, UI_STYLE, UI_HINT, UI_ESTAR /* AMI only */, UI_SERIAL, UI_HOLIDAYS, UI_HALLOWEEN, UI_NEWYEAR, UI_DELAY, UI_SAVE, UI_RESTORE, UI_ROWS };

typedef struct {
    int row, dirty, ask_exit, ask_restore, info_page;
    int year, month, day;       /* year 0 = clock not set */
    const char *module;         /* module state text */
    const char *status;         /* result of the last action */
    const char *report, *log;   /* info page: detected values, config.ini problems */
    bsnx_hekate hk;             /* hekate_ipl.ini as it is on the SD card */
    int delay;                  /* chosen boot delay; written on save only if it differs from hk.delay */
} ui_state;

/* D-pad input, the same in both menus: move = up/down (row), step = left/right (value). */
void ui_change(bsnx_info *info, ui_state *s, int step, int move);
/* The picture the highlighted row is about. */
void ui_preview_info(const bsnx_info *info, const ui_state *s, bsnx_info *out);
/* Draws the screen into fb; scratch is another BSNX_W*BSNX_H buffer for the preview. */
void ui_draw(const bsnx_info *info, const ui_state *s, uint32_t *fb, uint32_t *scratch);
