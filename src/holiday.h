/* Holiday pictures: dates, config keys and the "which picture goes on screen today" step.
 * Pure C, shared by the app, the background module and the PC tests. */
#pragma once
#include <stddef.h>
#include <stdio.h>

#define BSNX_APP_DIR      "sdmc:/config/BGH"
#define BSNX_CONFIG_PATH  BSNX_APP_DIR "/config.ini"
#define BSNX_AUTO_DIR     BSNX_APP_DIR "/auto"          /* ready-made pictures for the module */
#define BSNX_DEFAULT_OUT  "sdmc:/bootloader/bootlogo.bmp"

enum { HOL_NONE = 0, HOL_HALLOWEEN, HOL_NEWYEAR };

typedef struct {
    int enabled;                /* holidays = on */
    int hw_from, hw_to;         /* month * 100 + day, both ends included; from > to wraps over New Year */
    int ny_from, ny_to;
} hol_cfg;

void hol_defaults(hol_cfg *c);
/* 1 = key taken, 0 = not a holiday key, -1 = bad value */
int  hol_set_key(hol_cfg *c, const char *key, const char *value);
int  hol_parse_bool(const char *v);             /* 1, 0 or -1 */
/* Returns today's season. If Halloween and New Year ranges overlap, New Year takes precedence. */
int  hol_season(const hol_cfg *c, int month, int day);
/* The year shown on the New Year picture: the coming one in July-Dec, the current one in Jan-June. */
int  hol_newyear_year(int year, int month);

/* Reads one line. 0 = end of file, 1 = ok, 2 = longer than the buffer (the rest is skipped). */
int  hol_read_line(FILE *f, char *line, size_t n);
/* Splits "key = value" in place. 0 = empty or comment, 1 = key/value, -1 = no '='. */
int  hol_split_kv(char *line, char **key, char **value);
/* Drops a trailing "  (hint)" copied from the config template, e.g. "on boot     (on boot | now)". */
void hol_strip_hint(char *value);
/* Reads only what the module needs: holiday keys and output. */
void hol_load_config(const char *config_path, hol_cfg *c, char *out_path, size_t out_sz);

/* Path of a ready-made picture: <dir>/normal.bmp, halloween.bmp or newyear-YYYY.bmp */
void hol_picture_path(char *out, size_t n, const char *dir, int season, int newyear_year);
/* Deletes the app's ready-made pictures: all of them (keep_count 0), or only the New Year ones
 * outside keep_from .. keep_from + keep_count - 1. */
void hol_prune_pictures(const char *dir, int keep_from, int keep_count);
/* The module's whole job. Puts today's picture at out_path if it is one of ours (or missing).
 * Returns a short text for the log. */
const char *hol_apply(const hol_cfg *c, int year, int month, int day, const char *auto_dir, const char *out_path);
