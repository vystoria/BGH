/* Host test for the holiday dates, the file handling and what the module does on boot. */
#include "../src/config.h"
#include <assert.h>
#include <stdlib.h>
#include <string.h>
#include <sys/stat.h>
#include <unistd.h>

static uint32_t fb[BSNX_W * BSNX_H];

static void write_text(const char *p, const char *t) { FILE *f = fopen(p, "wb"); assert(f); fputs(t, f); fclose(f); }
static const char *read_text(const char *p) {
    static char b[4096]; FILE *f = fopen(p, "rb"); assert(f);
    size_t n = fread(b, 1, sizeof b - 1, f); b[n] = 0; fclose(f); return b;
}
static void write_bmp(const char *p, uint32_t colour) {
    for (int i = 0; i < BSNX_W * BSNX_H; i++) fb[i] = colour;
    FILE *f = fopen(p, "wb"); assert(f && !bsnx_write_bootlogo_bmp(f, fb)); fclose(f);
}

int main(void) {
    char dir[] = "holtestXXXXXX";
    assert(mkdtemp(dir) && !chdir(dir));

    /* 1. dates */
    hol_cfg c; hol_defaults(&c);
    assert(!c.enabled);
    assert(hol_season(&c, 10, 23) == HOL_NONE && hol_season(&c, 10, 24) == HOL_HALLOWEEN);
    assert(hol_season(&c, 11, 1) == HOL_HALLOWEEN && hol_season(&c, 11, 2) == HOL_NONE);
    assert(hol_season(&c, 12, 19) == HOL_NONE && hol_season(&c, 12, 20) == HOL_NEWYEAR);
    assert(hol_season(&c, 12, 31) == HOL_NEWYEAR && hol_season(&c, 1, 1) == HOL_NEWYEAR);
    assert(hol_season(&c, 1, 10) == HOL_NEWYEAR && hol_season(&c, 1, 11) == HOL_NONE);
    assert(hol_newyear_year(2026, 12) == 2027 && hol_newyear_year(2027, 1) == 2027);
    assert(hol_set_key(&c, "newyear_dates", "12-01..01-14") == 1 && c.ny_from == 1201 && c.ny_to == 114);
    assert(hol_set_key(&c, "newyear_dates", "13-01..01-14") == -1);
    assert(hol_set_key(&c, "halloween_dates", "10-32..11-01") == -1);
    assert(hol_set_key(&c, "halloween_dates", "soon") == -1);
    assert(hol_set_key(&c, "holidays", "on") == 1 && c.enabled);
    assert(hol_set_key(&c, "logo", "none") == 0);

    /* 2. saving a setting keeps everything else, including very long comments */
    char text[800] = "# "; memset(text + 2, 'x', 500); strcpy(text + 502, "\n# holidays = off\nmonitor = vga\nmonitor=green\nline1 = a");
    write_text("c.ini", text);
    const bsnx_config_kv set[] = { { "monitor", "amber" }, { "holidays", "on" } };
    assert(!bsnx_config_set_many("c.ini", set, 2));
    const char *got = read_text("c.ini");
    assert(strstr(got, "xxxx\n# holidays = off\nmonitor = amber\nline1 = a\nholidays = on\n"));
    assert(!strstr(got, "green"));

    /* 3. long lines: a comment is fine, a setting is one problem */
    bsnx_info a; bsnx_info_defaults(&a);
    char out[256] = "", log[512];
    FILE *f = fopen("c.ini", "r");
    assert(bsnx_config_apply(f, &a, out, sizeof out, log, sizeof log) == 0); fclose(f);
    assert(a.monitor == BSNX_MONITOR_AMBER && a.holidays.enabled);
    char longline[700] = "line2 = "; memset(longline + 8, 'y', 600); strcpy(longline + 608, "\nsd = 1T\n");
    write_text("l.ini", longline);
    f = fopen("l.ini", "r");
    assert(bsnx_config_apply(f, &a, out, sizeof out, log, sizeof log) == 1); fclose(f);
    assert(!strcmp(a.sd, "1T") && a.extra[1][0] == 0);

    /* 4. the module reads the same file */
    write_text("m.ini", "\xEF\xBB\xBFholidays = on\nnewyear_dates = 12-24..01-02   (hint)\noutput = sdmc:/x.bmp\n");
    hol_load_config("m.ini", &c, out, sizeof out);
    assert(c.enabled && c.ny_from == 1224 && c.ny_to == 102 && !strcmp(out, "sdmc:/x.bmp"));

    /* 5. no picture of the user's is ever thrown away */
    write_text("boot.bmp", "first own picture");
    assert(!bsnx_keep_foreign("boot.bmp") && !bsnx_file_exists("boot.bmp"));
    write_text("boot.bmp", "second own picture");
    assert(!bsnx_keep_foreign("boot.bmp"));
    assert(!strcmp(read_text("boot.bmp.bak"), "first own picture"));
    assert(!strcmp(read_text("boot.bmp.bak2"), "second own picture"));
    write_bmp("boot.bmp", 0xFF000000u);
    assert(!bsnx_keep_foreign("boot.bmp") && bsnx_file_exists("boot.bmp"));   /* ours: nothing to keep */

    /* 6. what happens on boot */
    assert(!mkdir("auto", 0777));
    write_bmp("auto/normal.bmp", 0xFF111111u);
    write_bmp("auto/halloween.bmp", 0xFF222222u);
    write_bmp("auto/newyear-2027.bmp", 0xFF333333u);
    hol_defaults(&c);
    assert(!strcmp(hol_apply(&c, 2026, 12, 24, "auto", "boot.bmp"), "holidays are off"));
    c.enabled = 1;
    assert(!strcmp(hol_apply(&c, 2026, 10, 31, "auto", "boot.bmp"), "boot logo changed"));
    assert(bsnx_same_file("boot.bmp", "auto/halloween.bmp"));
    assert(!strcmp(hol_apply(&c, 2026, 10, 31, "auto", "boot.bmp"), "already up to date"));
    hol_apply(&c, 2026, 12, 31, "auto", "boot.bmp");
    assert(bsnx_same_file("boot.bmp", "auto/newyear-2027.bmp"));
    assert(!strcmp(hol_apply(&c, 2027, 1, 1, "auto", "boot.bmp"), "already up to date"));
    hol_apply(&c, 2027, 1, 11, "auto", "boot.bmp");
    assert(bsnx_same_file("boot.bmp", "auto/normal.bmp"));
    hol_apply(&c, 2040, 12, 31, "auto", "boot.bmp");               /* no picture for that year -> normal */
    assert(bsnx_same_file("boot.bmp", "auto/normal.bmp"));
    write_text("boot.bmp", "put there by hand");
    hol_apply(&c, 2026, 10, 31, "auto", "boot.bmp");
    assert(!strcmp(read_text("boot.bmp"), "put there by hand"));
    remove("boot.bmp");
    hol_apply(&c, 2026, 10, 31, "auto", "boot.bmp");               /* missing -> written */
    assert(bsnx_same_file("boot.bmp", "auto/halloween.bmp"));
    assert(!bsnx_file_exists("boot.bmp.tmp") && !bsnx_file_exists("boot.bmp.bgh.old"));

    /* 7. every style renders; long lines do not run into the holiday pictures */
    for (int mode = 0; mode < BSNX_MONITOR_COUNT; mode++) {
        bsnx_info_defaults(&a); a.monitor = mode; a.newyear_year = 2030;
        assert(bsnx_monitor_from_name(bsnx_monitor_name(mode)) == mode);
        bsnx_render(&a, fb);
    }
    static uint32_t plain[BSNX_W * BSNX_H];
    bsnx_info_defaults(&a); a.monitor = BSNX_MONITOR_HALLOWEEN;
    bsnx_render(&a, fb); memcpy(plain, fb, sizeof fb);
    memset(a.extra[0], 'W', 63);
    bsnx_render(&a, fb);
    for (int y = 512; y < 544; y++) for (int x = BSNX_ART_X; x < BSNX_W; x++) assert(fb[y * BSNX_W + x] == plain[y * BSNX_W + x]);
    bsnx_info_defaults(&a); snprintf(a.build_date, sizeof a.build_date, "01/03/27"); bsnx_compose_lines(&a);
    assert(a.newyear_year == 2027);
    uint32_t col;
    assert(bsnx_color_from_name("orange", &col) == -1 && bsnx_color_from_name("#GG0000", &col) == -1);
    assert(!bsnx_color_from_name("#FF8800", &col) && col == 0xFFFF8800u);

    assert(!chdir("..") );
    char cmd[64]; snprintf(cmd, sizeof cmd, "rm -rf %s", dir); assert(!system(cmd));
    puts("holiday_test OK");
    return 0;
}
