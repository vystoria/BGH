/* hekate's Boot time delay (bootwait= in hekate_ipl.ini) - pure C so it can be tested on a PC.
 * The file is read the way hekate reads it (bdk/utils/ini.c): keys have no spaces around '=',
 * and a section ends at the first empty line, comment or caption. */
#pragma once

#define BSNX_HEKATE_INI "sdmc:/bootloader/hekate_ipl.ini"
#define BSNX_DELAY_MIN  3    /* the app never writes less: time to see the logo and press VOL- */
#define BSNX_DELAY_MAX  6    /* the app never writes more, the same limit as hekate's own menu */
#define HEKATE_WAIT_MAX 20   /* hekate turns anything above this back into 3 */

enum { BSNX_HK_NO_FILE, BSNX_HK_UNREADABLE, BSNX_HK_NO_CONFIG, BSNX_HK_OK };

typedef struct {
    int state;          /* BSNX_HK_* ; the fields below mean something only with BSNX_HK_OK */
    int delay;          /* seconds hekate really waits on auto boot */
    int autoboot;       /* 0 = Auto Boot is off, so the delay does nothing */
    int autoboot_list;  /* the auto boot entry is in bootloader/ini/ */
} bsnx_hekate;

void bsnx_hekate_read(const char *path, bsnx_hekate *h);
/* Sets the delay (BSNX_DELAY_MIN..MAX) in [config], and in the auto boot entry if that has its own
 * bootwait (it would win). Every other byte is kept. The previous file is saved as <path>.bgh.bak,
 * and the delay it had is noted in the file 'memo' for the undo below. Returns 0 on success. */
int  bsnx_hekate_set_delay(const char *path, const char *memo, int seconds);
/* Writes back the delay from before the app first changed it, unless it was changed elsewhere since.
 * Returns 1 = restored (*seconds is it), 0 = nothing to undo, -1 = failed. */
int  bsnx_hekate_restore_delay(const char *path, const char *memo, int *seconds);
/* Puts <path>.old back if a write was cut off between the two renames. */
void bsnx_hekate_recover(const char *path);
/* Next value for Left (-1) / Right (+1). 'original' stays in the cycle, so a change can be undone. */
int  bsnx_delay_step(int delay, int original, int step);
