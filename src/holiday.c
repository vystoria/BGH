#include "holiday.h"
#include "files.h"
#include <ctype.h>
#include <string.h>
#include <sys/stat.h>
#include <unistd.h>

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

/* Parses 1 or 2 ASCII digits without allowing leading whitespace or signs. */
static const char *parse_2d(const char *p, int *out) {
    if (!isdigit((unsigned char)p[0])) return NULL;
    int v = p[0] - '0';
    p++;
    if (isdigit((unsigned char)p[0])) { v = v * 10 + (p[0] - '0'); p++; }
    *out = v;
    return p;
}

/* Strict "MM-DD..MM-DD" (also allows single-digit M/D, rejects whitespace/signs/garbage). */
static int parse_range(const char *v, int *from, int *to) {
    static const int DAYS[12] = { 31, 29, 31, 30, 31, 30, 31, 31, 30, 31, 30, 31 };
    int m1, d1, m2, d2;
    const char *p = parse_2d(v, &m1);
    if (!p || *p++ != '-') return -1;
    p = parse_2d(p, &d1);
    if (!p || p[0] != '.' || p[1] != '.') return -1;
    p += 2;
    p = parse_2d(p, &m2);
    if (!p || *p++ != '-') return -1;
    p = parse_2d(p, &d2);
    if (!p || *p != '\0') return -1;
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
    if (!f || !line || n < 2) return 0;
    if (!fgets(line, (int)n, f)) return 0;
    size_t len = strlen(line);
    if (len + 1 < n || (len > 0 && line[len - 1] == '\n')) return 1;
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

int hol_split_kv(char *line, char **key, char **value) {
    if (!strncmp(line, "\xEF\xBB\xBF", 3)) line += 3;      /* UTF-8 BOM added by some editors */
    char *s = trim(line);
    *key = s; *value = s;
    if (!*s || *s == '#' || *s == ';') return 0;
    char *eq = strchr(s, '=');
    if (!eq) return -1;
    *eq = 0;
    *key = trim(s); *value = trim(eq + 1);
    return 1;
}

void hol_strip_hint(char *value) {
    char *hint = strstr(value, "  (");
    if (hint) { *hint = 0; trim(value); }     /* value has no leading space, so trim() only cuts the tail */
}

void hol_load_config(const char *config_path, hol_cfg *c, char *out_path, size_t out_sz) {
    hol_defaults(c);
    if (out_sz) snprintf(out_path, out_sz, "%s", BSNX_DEFAULT_OUT);
    FILE *f = fopen(config_path, "r");
    if (!f) return;
    char line[256], *k, *v;
    int r, ami = 0;
    while ((r = hol_read_line(f, line, sizeof line)) != 0) {
        if (r != 1 || hol_split_kv(line, &k, &v) != 1) continue;
        if (!strcmp(k, "output")) {
            if (v[0] && out_sz) snprintf(out_path, out_sz, "%s", v);
        } else {
            hol_strip_hint(v);
            /* the module only has classic pictures: it must never replace an AMI one */
            if (!strcmp(k, "layout")) {
                if (!strcmp(v, "ami")) ami = 1;
                else if (!strcmp(v, "classic")) ami = 0;
            } else hol_set_key(c, k, v);
        }
    }
    fclose(f);
    if (ami) c->enabled = 0;
}

void hol_picture_path(char *out, size_t n, const char *dir, int season, int newyear_year) {
    if (!n) return;
    if (season == HOL_NEWYEAR)        snprintf(out, n, "%s/newyear-%d.bmp", dir, newyear_year);
    else if (season == HOL_HALLOWEEN) snprintf(out, n, "%s/halloween.bmp", dir);
    else                              snprintf(out, n, "%s/normal.bmp", dir);
}

void hol_prune_pictures(const char *dir, int keep_from, int keep_count) {
    char path[300];
    struct stat st;
    if (stat(dir, &st)) return;   /* nothing was ever prepared: skip ~90 lookups on the SD card */
    if (!keep_count) {
        hol_picture_path(path, sizeof path, dir, HOL_NONE, 0);
        if (bsnx_is_own_bmp(path)) remove(path);
        hol_picture_path(path, sizeof path, dir, HOL_HALLOWEEN, 0);
        if (bsnx_is_own_bmp(path)) remove(path);
    }
    for (int y = 2020; y <= 2110; y++) {             /* every year the app could have prepared */
        if (keep_count && y >= keep_from && y < keep_from + keep_count) continue;
        hol_picture_path(path, sizeof path, dir, HOL_NEWYEAR, y);
        if (bsnx_is_own_bmp(path)) remove(path);
    }
    if (!keep_count) rmdir(dir);                     /* stays if somebody else's files are in it */
}

const char *hol_apply(const hol_cfg *c, int year, int month, int day, const char *auto_dir, const char *out_path) {
    char src[300];
    if (!c->enabled) return "holidays are off";
    if (!out_path || !out_path[0]) return "invalid output path";
    hol_picture_path(src, sizeof src, auto_dir, hol_season(c, month, day), hol_newyear_year(year, month));
    if (!bsnx_file_exists(src)) hol_picture_path(src, sizeof src, auto_dir, HOL_NONE, 0);
    if (!bsnx_file_exists(src)) return "no ready pictures, open the app and save";
    if (bsnx_file_exists(out_path)) {
        if (!bsnx_is_own_bmp(out_path)) return "boot logo was replaced by hand, left as is";
        if (bsnx_same_file(src, out_path)) return "already up to date";
    }
    return bsnx_copy_file(src, out_path) ? "could not write the boot logo" : "boot logo changed";
}
