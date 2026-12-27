/* BIOS-style setup screen. Pure C, so it can be drawn and checked on a PC. */
#pragma once
#include "render.h"
#include "hekate.h"

#ifndef BSNX_VERSION            /* set from APP_VERSION in the Makefile */
#define BSNX_VERSION "1.9.0"
#endif

enum { UI_LAYOUT, UI_STYLE, UI_HINT, UI_ESTAR /* AMI only */, UI_SERIAL, UI_HOLIDAYS, UI_DELAY, UI_SAVE, UI_RESTORE, UI_UPDATE, UI_ROWS };
/* what A on the highlighted row asks the app to do */
enum { UI_ACT_NONE, UI_ACT_SAVE, UI_ACT_RESTORE, UI_ACT_UPDATE };

typedef struct {
    int row, dirty, ask_exit, ask_restore, ask_update, info_page;
    char new_version[16];       /* offered by the update popup */
    int year, month, day;       /* year 0 = clock not set */
    const char *module;         /* module state text */
    int installed;              /* the boot logo on the SD card is ours */
    int no_restore;             /* there is nothing of ours to undo: Restore is greyed out */
    int full_view;              /* full preview: 0 = current, 1 = Halloween, 2 = New Year */
    const char *popup;          /* result of Save / Restore with a reboot offer, or NULL */
    const char *status;         /* result of the last action */
    const char *report, *log;   /* info page: detected values, config.ini problems */
    bsnx_hekate hk;             /* hekate_ipl.ini as it is on the SD card */
    int delay;                  /* chosen boot delay; written on save only if it differs from hk.delay */
} ui_state;

/* D-pad input, the same in both menus: move = up/down (row), step = left/right (value). */
void ui_change(bsnx_info *info, ui_state *s, int step, int move);
/* A: changes the value of a setting row; for an action row only returns UI_ACT_*. */
int  ui_press_a(bsnx_info *info, ui_state *s);
/* The full screen preview, with a note on how to leave it. */
void ui_draw_full(const bsnx_info *info, const ui_state *s, uint32_t *fb);
/* The picture the highlighted row is about. */
void ui_preview_info(const bsnx_info *info, const ui_state *s, bsnx_info *out);
/* Draws the screen into fb; scratch is another BSNX_W*BSNX_H buffer for the preview. */
void ui_draw(const bsnx_info *info, const ui_state *s, uint32_t *fb, uint32_t *scratch);
