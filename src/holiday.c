#include "holiday.h"
#include "files.h"
#include <ctype.h>
#include <string.h>

void hol_defaults(hol_cfg *c) {
    c->enabled = 0;
    c->hw_from = 1024; c->hw_to = 1101;
    c->ny_from = 1220; c->ny_to = 110;
}

int hol_parse_bool(const char *v) {
    if (!strcmp(v, "1") || !strcmp(v, "yes") || !strcmp(v, "true") || !strcmp(v, "on")) return 1;
    if (!strcmp(v, "0") || !strcmp(v, "no") || !strcmp(v, "false") || !strcmp(v, "off")) return 0;
    return -1;
}

/* "MM-DD..MM-DD" */
static int parse_range(const char *v, int *from, int *to) {
    static const int DAYS[12] = { 31, 29, 31, 30, 31, 30, 31, 31, 30, 31, 30, 31 };
    int m1, d1, m2, d2; char tail;
    if (sscanf(v, "%2d-%2d..%2d-%2d%c", &m1, &d1, &m2, &d2, &tail) != 4) return -1;
    if (m1 < 1 || m1 > 12 || m2 < 1 || m2 > 12 || d1 < 1 || d1 > DAYS[m1 - 1] || d2 < 1 || d2 > DAYS[m2 - 1]) return -1;
    *from = m1 * 100 + d1; *to = m2 * 100 + d2;
    return 0;
}

int hol_set_key(hol_cfg *c, const char *key, const char *value) {
    if (!strcmp(key, "holidays")) {
        int b = hol_parse_bool(value);
        if (b < 0) return -1;
        c->enabled = b; return 1;
    }
    if (!strcmp(key, "halloween_dates")) return parse_range(value, &c->hw_from, &c->hw_to) ? -1 : 1;
    if (!strcmp(key, "newyear_dates"))   return parse_range(value, &c->ny_from, &c->ny_to) ? -1 : 1;
    return 0;
}

static int in_range(int md, int from, int to) {
    return from <= to ? (md >= from && md <= to) : (md >= from || md <= to);
}

int hol_season(const hol_cfg *c, int month, int day) {
    int md = month * 100 + day;
    if (in_range(md, c->ny_from, c->ny_to)) return HOL_NEWYEAR;
    if (in_range(md, c->hw_from, c->hw_to)) return HOL_HALLOWEEN;
    return HOL_NONE;
}

int hol_newyear_year(int year, int month) { return month >= 7 ? year + 1 : year; }

int hol_read_line(FILE *f, char *line, size_t n) {
    if (!fgets(line, (int)n, f)) return 0;
    size_t len = strlen(line);
    if (len + 1 < n || line[len - 1] == '\n') return 1;
    int c = fgetc(f);
    if (c == EOF || c == '\n') return 1;        /* fitted exactly */
    while (c != EOF && c != '\n') c = fgetc(f);
    return 2;
}

static char *trim(char *s) {
    while (isspace((unsigned char)*s)) s++;
    char *e = s + strlen(s);
    while (e > s && isspace((unsigned char)e[-1])) *--e = 0;
    return s;
}

int hol_split_line(char *line, char **key, char **value) {
    if (!strncmp(line, "\xEF\xBB\xBF", 3)) line += 3;      /* UTF-8 BOM added by some editors */
    char *s = trim(line);
    *key = s; *value = s;
    if (!*s || *s == '#' || *s == ';') return 0;
    char *eq = strchr(s, '=');
    if (!eq) return -1;
    *eq = 0;
    char *k = trim(s), *v = trim(eq + 1);
    /* allow a trailing "(...)" hint copied from the template, e.g. "on boot     (on boot | now)" */
    char *hint = strstr(v, "  (");
    if (hint) { *hint = 0; v = trim(v); }
    *key = k; *value = v;
    return 1;
}

void hol_load_config(const char *config_path, hol_cfg *c, char *out_path, size_t out_sz) {
    hol_defaults(c);
    snprintf(out_path, out_sz, "%s", BSNX_DEFAULT_OUT);
    FILE *f = fopen(config_path, "r");
    if (!f) return;
    char line[256], *k, *v;
    int r;
    while ((r = hol_read_line(f, line, sizeof line)) != 0) {
        if (r != 1 || hol_split_line(line, &k, &v) != 1) continue;
        if (!strcmp(k, "output")) snprintf(out_path, out_sz, "%s", v);
        else hol_set_key(c, k, v);
    }
    fclose(f);
}

void hol_picture_path(char *out, size_t n, const char *dir, int season, int newyear_year) {
    if (season == HOL_NEWYEAR)        snprintf(out, n, "%s/newyear-%d.bmp", dir, newyear_year);
    else if (season == HOL_HALLOWEEN) snprintf(out, n, "%s/halloween.bmp", dir);
    else                              snprintf(out, n, "%s/normal.bmp", dir);
}

const char *hol_apply(const hol_cfg *c, int year, int month, int day, const char *auto_dir, const char *out_path) {
    char src[300];
    if (!c->enabled) return "holidays are off";
    hol_picture_path(src, sizeof src, auto_dir, hol_season(c, month, day), hol_newyear_year(year, month));
    if (!bsnx_file_exists(src)) hol_picture_path(src, sizeof src, auto_dir, HOL_NONE, 0);
    if (!bsnx_file_exists(src)) return "no ready pictures, open the app and press A";
    if (bsnx_file_exists(out_path)) {
        if (!bsnx_is_own_bmp(out_path)) return "boot logo was replaced by hand, left as is";
        if (bsnx_same_file(src, out_path)) return "already up to date";
    }
    return bsnx_copy_file(src, out_path) ? "could not write the boot logo" : "boot logo changed";
}
