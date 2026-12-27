/* Host test for src/config.c */
#include "../src/ui.h"
#include "../src/config.h"
#include "../src/files.h"
#include <assert.h>
#include <string.h>
#include <stdlib.h>
static void put(const char *p, const char *s) {
    FILE *f = fopen(p, "wb"); assert(f); fputs(s, f); assert(!fclose(f));
}
static const char *get(const char *p) {
    static char b[4096];
    FILE *f = fopen(p, "rb"); assert(f);
    b[fread(b, 1, sizeof b - 1, f)] = 0; fclose(f);
    return b;
}
/* writes 'in', sets the delay, expects exactly 'want' and the untouched original in the backup */
static void set_check(const char *in, int sec, const char *want) {
    put("h.ini", in);
    assert(!bsnx_hekate_set_delay("h.ini", "h.memo", sec));
    assert(!strcmp(get("h.ini"), want));
    assert(!strcmp(get("h.ini.bgh.bak"), in));
    bsnx_hekate h; bsnx_hekate_read("h.ini", &h);
    assert(h.state == BSNX_HK_OK && h.delay == sec);
    remove("h.ini"); remove("h.ini.bgh.bak"); remove("h.memo");
}
static void hekate_tests(void) {
    bsnx_hekate h;
    /* replace, keep everything else */
    set_check("[config]\nautoboot=1\nbootwait=0\nbacklight=100\n\n[CFW]\nfss0=a\n", 3,
              "[config]\nautoboot=1\nbootwait=3\nbacklight=100\n\n[CFW]\nfss0=a\n");
    set_check("[config]\r\nbootwait=12\r\nautoboot=0\r\n", 5, "[config]\r\nbootwait=5\r\nautoboot=0\r\n");
    set_check("[config]\nbootwait=1", 6, "[config]\nbootwait=6");
    set_check("[config]\nbootwait=4\nbootwait=1\n", 6, "[config]\nbootwait=6\nbootwait=6\n");
    /* missing key: inserted right after the header */
    set_check("[config]\nautoboot=1\n", 5, "[config]\nbootwait=5\nautoboot=1\n");
    set_check("[config]\r\nautoboot=1\r\n", 5, "[config]\r\nbootwait=5\r\nautoboot=1\r\n");
    set_check("[config]", 4, "[config]\nbootwait=4\n");
    /* hekate stops reading a section at an empty line or comment: what follows does not count */
    set_check("[config]\nautoboot=1\n\nbootwait=1\n", 5, "[config]\nbootwait=5\nautoboot=1\n\nbootwait=1\n");
    set_check("[config]\n#note\nbootwait=1\n", 5, "[config]\nbootwait=5\n#note\nbootwait=1\n");
    /* the auto boot entry's own bootwait wins in hekate, so it is changed too; others are not */
    set_check("[config]\nautoboot=2\nbootwait=3\n\n[A]\nbootwait=1\n\n{-}\n[B]\nbootwait=0\n", 5,
              "[config]\nautoboot=2\nbootwait=5\n\n[A]\nbootwait=1\n\n{-}\n[B]\nbootwait=5\n");
    set_check("[config]\nautoboot=1\nautoboot_list=1\nbootwait=3\n[A]\nbootwait=1\n", 4,
              "[config]\nautoboot=1\nautoboot_list=1\nbootwait=4\n[A]\nbootwait=1\n");

    set_check("[config]\nbootwait=4\nbootwait\n", 5, "[config]\nbootwait=5\nbootwait=5\n");

    /* what hekate would really do */
    static const struct { const char *ini; int delay, autoboot; } R[] = {
        {"[config]\nautoboot=1\n", 3, 1},                 /* no key: hekate's default */
        {"[config]\nbootwait = 9\n", 3, 0},               /* a space before '=' hides the key */
        {"[config]\nbootwait=99\n", 3, 0},                /* above 20: hekate falls back to 3 */
        {"[config]\nbootwait=-1\n", 3, 0},
        {"[config]\nbootwait=0\n", 0, 0},
        {"[config]\nautoboot=1\nbootwait=5\n[A]\nbootwait=2\n", 2, 1},
    };
    for (size_t i = 0; i < sizeof R / sizeof R[0]; i++) {
        put("h.ini", R[i].ini);
        bsnx_hekate_read("h.ini", &h);
        assert(h.state == BSNX_HK_OK && h.delay == R[i].delay && h.autoboot == R[i].autoboot);
    }

    /* never written: out of range, no [config], BOM, binary file */
    put("h.ini", "[config]\nbootwait=5\n");
    static const int NO[] = {-1, 1, 2, 7, 20, 21};
    for (size_t i = 0; i < sizeof NO / sizeof NO[0]; i++) assert(bsnx_hekate_set_delay("h.ini", "h.memo", NO[i]));
    assert(!strcmp(get("h.ini"), "[config]\nbootwait=5\n"));
    assert(!bsnx_hekate_set_delay("h.ini", "h.memo", 5));               /* same value: no write, no memo */
    assert(!bsnx_file_exists("h.ini.bgh.bak") && !bsnx_file_exists("h.memo"));
    static const char *BAD[] = { "", "[CFW]\nfss0=a\n", " [config]\n", "\xEF\xBB\xBF[config]\nbootwait=1\n" };
    for (size_t i = 0; i < sizeof BAD / sizeof BAD[0]; i++) {
        put("h.ini", BAD[i]);
        bsnx_hekate_read("h.ini", &h);
        assert(h.state == BSNX_HK_NO_CONFIG && bsnx_hekate_set_delay("h.ini", "h.memo", 5) && !strcmp(get("h.ini"), BAD[i]));
    }
    FILE *f = fopen("h.ini", "wb"); assert(f); fwrite("[config]\n\0x\n", 1, 12, f); fclose(f);
    bsnx_hekate_read("h.ini", &h);
    assert(h.state == BSNX_HK_UNREADABLE && bsnx_hekate_set_delay("h.ini", "h.memo", 5));
    remove("h.ini");
    bsnx_hekate_read("h.ini", &h);
    assert(h.state == BSNX_HK_NO_FILE && bsnx_hekate_set_delay("h.ini", "h.memo", 5) && !bsnx_file_exists("h.ini"));

    /* a write cut off between the renames is undone, an existing file is never replaced */
    put("h.ini.bgh.old", "[config]\n");
    bsnx_recover("h.ini");
    assert(!strcmp(get("h.ini"), "[config]\n") && !bsnx_file_exists("h.ini.bgh.old"));
    put("h.ini.bgh.old", "stale");
    bsnx_recover("h.ini");
    assert(!strcmp(get("h.ini"), "[config]\n"));
    remove("h.ini.bgh.old");
    /* a backup the user made by hand survives a write */
    put("h.ini", "[config]\nbootwait=3\n"); put("h.ini.old", "mine\n");
    assert(!bsnx_hekate_set_delay("h.ini", "h.memo", 5));
    assert(!strcmp(get("h.ini.old"), "mine\n"));
    remove("h.ini.bgh.bak"); remove("h.memo");
    /* "1.02 GHz" must not become 1 MHz */
    static const struct { const char *v; unsigned mhz; } CPU[] = {
        {"1.02GHz", 1020}, {"1.02 GHz", 1020}, {"1.78ghz", 1780}, {"1785 MHz", 1785} };
    for (size_t i = 0; i < sizeof CPU / sizeof CPU[0]; i++) {
        char line[64], out[64] = "", log[256];
        snprintf(line, sizeof line, "cpu_speed = %s\n", CPU[i].v);
        put("cpu.ini", line);
        bsnx_info in; bsnx_info_defaults(&in);
        FILE *f = fopen("cpu.ini", "r");
        assert(f && !bsnx_config_apply(f, &in, out, sizeof out, log, sizeof log) && in.cpu_mhz == CPU[i].mhz);
        fclose(f);
    }
    remove("cpu.ini"); remove("h.ini"); remove("h.ini.old");

    /* undo: back to the value from before the first change, 0 included */
    int sec = -1;
    put("h.ini", "[config]\nautoboot=1\nbootwait=0\n");
    assert(!bsnx_hekate_restore_delay("h.ini", "h.memo", &sec));         /* nothing was changed yet */
    assert(!bsnx_hekate_set_delay("h.ini", "h.memo", 4) && !bsnx_hekate_set_delay("h.ini", "h.memo", 6));
    assert(bsnx_hekate_restore_delay("h.ini", "h.memo", &sec) == 1 && sec == 0);
    assert(!strcmp(get("h.ini"), "[config]\nautoboot=1\nbootwait=0\n") && !bsnx_file_exists("h.memo"));
    /* changed in hekate since: that choice stays */
    assert(!bsnx_hekate_set_delay("h.ini", "h.memo", 4));
    put("h.ini", "[config]\nbootwait=2\n");
    assert(!bsnx_hekate_restore_delay("h.ini", "h.memo", &sec) && !strcmp(get("h.ini"), "[config]\nbootwait=2\n"));
    /* ... and a later change from the app goes back to it, not to the older one */
    put("h.memo", "before=0\nset=4\n");
    assert(!bsnx_hekate_set_delay("h.ini", "h.memo", 3));
    assert(bsnx_hekate_restore_delay("h.ini", "h.memo", &sec) == 1 && sec == 2);
    /* no way to note the old value: nothing is changed */
    put("h.ini", "[config]\nbootwait=1\n");
    assert(bsnx_hekate_set_delay("h.ini", "no-such-dir/memo", 3) && !strcmp(get("h.ini"), "[config]\nbootwait=1\n"));
    remove("h.ini"); remove("h.ini.bgh.bak"); remove("h.memo");

    /* the values offered (3..6), and the way back to what the file had */
    /* "no delay" from Restore: 0 is written, and a later undo still brings the first delay back */
    put("h.ini", "[config]\nautoboot=1\nbootwait=3\n");
    remove("h.memo");
    assert(!bsnx_hekate_set_delay("h.ini", "h.memo", 5) && !bsnx_hekate_set_delay("h.ini", "h.memo", 0));
    assert(!strcmp(get("h.ini"), "[config]\nautoboot=1\nbootwait=0\n"));
    assert(bsnx_hekate_restore_delay("h.ini", "h.memo", &sec) == 1 && sec == 3);

    assert(bsnx_delay_step(3, 3, 1) == 4 && bsnx_delay_step(3, 3, -1) == 6 && bsnx_delay_step(6, 3, 1) == 3);
    assert(bsnx_delay_step(0, 0, 1) == 3 && bsnx_delay_step(3, 0, -1) == 0 && bsnx_delay_step(6, 0, 1) == 0);
    assert(bsnx_delay_step(6, 10, 1) == 10 && bsnx_delay_step(10, 10, 1) == 3 && bsnx_delay_step(10, 10, -1) == 6);

    /* old logo: the newest backup returns, our picture goes, a foreign one is never touched */
    static uint32_t fb[BSNX_W * BSNX_H];
    #define OURS() do { FILE *f = fopen("l.bmp", "wb"); assert(f && !bsnx_write_bootlogo_bmp(f, fb)); fclose(f); } while (0)
    assert(bsnx_restore_picture("l.bmp") == BSNX_RESTORE_NOTHING);
    OURS();
    assert(bsnx_restore_picture("l.bmp") == BSNX_RESTORE_REMOVED && !bsnx_file_exists("l.bmp"));
    put("l.bmp", "first");
    assert(bsnx_restore_picture("l.bmp") == BSNX_RESTORE_FOREIGN && !strcmp(get("l.bmp"), "first"));
    assert(!bsnx_keep_foreign("l.bmp"));
    put("l.bmp", "second");
    assert(!bsnx_keep_foreign("l.bmp"));
    OURS();
    assert(bsnx_restore_picture("l.bmp") == BSNX_RESTORE_OLD);
    assert(!strcmp(get("l.bmp"), "second") && !bsnx_file_exists("l.bmp.bak2") && !strcmp(get("l.bmp.bak"), "first"));
    /* a gap left by the user does not make an old backup look like the newest */
    rename("l.bmp.bak", "l.bmp.bak3");
    put("l.bmp", "third");
    assert(!bsnx_keep_foreign("l.bmp") && bsnx_file_exists("l.bmp.bak4") && !bsnx_file_exists("l.bmp.bak"));
    assert(bsnx_restore_picture("l.bmp") == BSNX_RESTORE_OLD && !strcmp(get("l.bmp"), "third"));
    remove("l.bmp"); remove("l.bmp.bak3");
}

int main(void) {
    char out[256] = "sdmc:/bootloader/bootlogo.bmp", log[512];
    bsnx_info a, b;

    /* 1. The shipped default config must change nothing (incl. the "(on boot | now)" hint). */
    bsnx_info_defaults(&a); bsnx_info_defaults(&b);
    FILE *f = fmemopen((void *)BSNX_DEFAULT_CONFIG, strlen(BSNX_DEFAULT_CONFIG), "r");
    int p = bsnx_config_apply(f, &a, out, sizeof out, log, sizeof log); fclose(f);
    assert(p == 0);
    assert(memcmp(&a, &b, sizeof a) == 0);
    assert(!strcmp(out, "sdmc:/bootloader/bootlogo.bmp"));

    /* 2. Overrides, order dependence, comments, spaces, bad lines. */
    const char *txt =
        "# comment\n; also comment\n\n"
        "cfw = sxos\n  name =  My_BIOS_x \nhold = 0\nlogo=atmosphere\nemmc = 64G\nsd=512G\nfirmware=21.0.0\n"
        "output = sdmc:/switch/x.bmp\nbogus=1\nlogo = nope\nnoequals\ncfw=zzz\n";
    bsnx_info_defaults(&a);
    f = fmemopen((void *)txt, strlen(txt), "r");
    p = bsnx_config_apply(f, &a, out, sizeof out, log, sizeof log); fclose(f);
    assert(p == 4);
    assert(!strcmp(a.copyright_holder, "Team Xecuter"));
    assert(!strcmp(a.cfw_name, "My_BIOS_x"));
    assert(a.hold_enabled == 0 && a.side_logo == BSNX_LOGO_ATMOSPHERE);
    assert(!strcmp(a.emmc, "64G") && !strcmp(a.sd, "512G") && !strcmp(a.firmware, "21.0.0"));
    assert(!strcmp(out, "sdmc:/switch/x.bmp"));
    assert(strstr(log, "unknown key: bogus") && strstr(log, "unknown logo: nope") && strstr(log, "line without '='") && strstr(log, "unknown cfw: zzz"));
    /* 3. New personalisation keys */
    const char *t3 = "version = 1.9.5\nproduct = Nintendo Switch OLED\ncpu = Nvidia Tegra X1+ SoC\nsecondary_master = emuMMC (partition)\n"
                     "secondary_slave=USB\nshow_serial=1\nline1 = Owner : Player\nline4=last\n";
    bsnx_info_defaults(&a);
    f = fmemopen((void *)t3, strlen(t3), "r");
    p = bsnx_config_apply(f, &a, out, sizeof out, log, sizeof log); fclose(f);
    assert(p == 0);
    assert(!strcmp(a.cfw_version, "1.9.5") && !strcmp(a.product, "Nintendo Switch OLED") && !strcmp(a.cpu, "Nvidia Tegra X1+ SoC"));
    assert(!strcmp(a.secondary_master, "emuMMC (partition)") && !strcmp(a.secondary_slave, "USB"));
    assert(a.show_serial == 1 && !strcmp(a.extra[0], "Owner : Player") && !strcmp(a.extra[3], "last") && a.extra[1][0] == 0);
    /* 4. board_line / bios_id: composed from data, config wins, empty hides */
    bsnx_info_defaults(&a);
    snprintf(a.model_code, sizeof a.model_code, "HEG-001"); snprintf(a.soc_code, sizeof a.soc_code, "T210B01");
    snprintf(a.build_date, sizeof a.build_date, "12/10/26"); snprintf(a.firmware, sizeof a.firmware, "23.5.0");
    bsnx_compose_lines(&a);
    assert(!strcmp(a.board_line, "Nintendo HEG-001 BIOS Revision 23.5.0"));
    assert(!strcmp(a.bios_id, "12/10/26-T210B01-HEG001-23.5.0-00"));
    bsnx_info_defaults(&a);
    snprintf(a.model_code, sizeof a.model_code, "HEG-001"); snprintf(a.firmware, sizeof a.firmware, "23.5.0");
    const char *t4 = "board_line = Mine\nbios_id =\n";
    f = fmemopen((void *)t4, strlen(t4), "r");
    p = bsnx_config_apply(f, &a, out, sizeof out, log, sizeof log); fclose(f);
    bsnx_compose_lines(&a);
    assert(p == 0 && !strcmp(a.board_line, "Mine") && a.bios_id[0] == 0);
    bsnx_info_defaults(&a);
    bsnx_compose_lines(&a);
    assert(a.board_line[0] == 0 && a.bios_id[0] == 0);   /* no model data -> nothing drawn (keeps the classic look) */
    /* 5. Switching CFW away from atmosphere clears a probed cfw_version */
    bsnx_info_defaults(&a);
    snprintf(a.cfw_version, sizeof a.cfw_version, "1.12.2");
    bsnx_apply_cfw_preset(&a, "atmosphere");
    assert(!strcmp(a.cfw_version, "1.12.2"));
    bsnx_apply_cfw_preset(&a, "sxos");
    assert(a.cfw_version[0] == 0);
    /* 6. BOM, hint-only version, booleans, non-Latin text */
    const char *t6 = "\xEF\xBB\xBFhold = off\nversion =      (hint)\nshow_serial = on\n";
    bsnx_info_defaults(&a);
    f = fmemopen((void *)t6, strlen(t6), "r");
    p = bsnx_config_apply(f, &a, out, sizeof out, log, sizeof log); fclose(f);
    assert(p == 0 && a.hold_enabled == 0 && a.show_serial == 1 && a.cfw_version[0] == 0);
    const char *t7 = "hold = maybe\nline1 = \xD0\x9F\n";
    bsnx_info_defaults(&a);
    f = fmemopen((void *)t7, strlen(t7), "r");
    p = bsnx_config_apply(f, &a, out, sizeof out, log, sizeof log); fclose(f);
    assert(p == 2 && a.hold_enabled == 1 && a.extra[0][0] == 0);
    /* 7. Our own picture is recognised, a foreign one is not */
    static uint32_t fb[BSNX_W * BSNX_H], fb2[BSNX_W * BSNX_H];
    f = fopen("own.bmp", "wb"); assert(f && !bsnx_write_bootlogo_bmp(f, fb)); fclose(f);
    assert(bsnx_is_own_bmp("own.bmp"));
    f = fopen("own.bmp", "wb"); fputs("BM, some other picture", f); fclose(f);
    assert(!bsnx_is_own_bmp("own.bmp") && !bsnx_is_own_bmp("missing.bmp"));
    remove("own.bmp");
    /* 8. Monitors: names, config key, colours */
    const char *t8 = "monitor = amber\n";
    bsnx_info_defaults(&a);
    f = fmemopen((void *)t8, strlen(t8), "r");
    p = bsnx_config_apply(f, &a, out, sizeof out, log, sizeof log); fclose(f);
    assert(p == 0 && a.monitor == BSNX_MONITOR_AMBER && bsnx_monitor_from_name("cga") == -1);
    bsnx_render(&a, fb);
    for (int i = 0; i < BSNX_W * BSNX_H; i++) assert((fb[i] & 255) == 0);              /* amber has no blue */
    a.monitor = BSNX_MONITOR_GREEN; bsnx_render(&a, fb);
    for (int i = 0; i < BSNX_W * BSNX_H; i++) assert((fb[i] & 0x00FF0000u) == 0);      /* green has no red */
    a.monitor = BSNX_MONITOR_VGA_MONO; bsnx_render(&a, fb);
    for (int i = 0; i < BSNX_W * BSNX_H; i++) assert(((fb[i] >> 16) & 255) == (fb[i] & 255));
    /* 9. Layouts: classic is the default, ami parses, unknown is rejected, AMI ignores classic themes */
    bsnx_info_defaults(&a);
    assert(a.layout == BSNX_LAYOUT_CLASSIC && !strcmp(bsnx_layout_name(a.layout), "classic"));
    assert(bsnx_layout_from_name("nope") == -1 && bsnx_layout_from_name("ami") == BSNX_LAYOUT_AMI);
    const char *tbad = "layout = nope\n";
    f = fmemopen((void *)tbad, strlen(tbad), "r");
    p = bsnx_config_apply(f, &a, out, sizeof out, log, sizeof log); fclose(f);
    assert(p == 1 && a.layout == BSNX_LAYOUT_CLASSIC && strstr(log, "unknown layout: nope"));
    const char *t9 = "layout = ami\nmonitor = custom\ncolor = light_red\nhighlight = red\n"
                     "background = white\nlogo_color = red\nlogo = atmosphere\nholidays = on\n"
                     "show_serial = 1\nline1 = CLASSIC ONLY LINE\n";
    f = fmemopen((void *)t9, strlen(t9), "r");
    p = bsnx_config_apply(f, &a, out, sizeof out, log, sizeof log); fclose(f);
    assert(p == 0 && a.layout == BSNX_LAYOUT_AMI && !strcmp(bsnx_layout_name(a.layout), "ami"));
    snprintf(a.model_code, sizeof a.model_code, "HAC-001-01");
    snprintf(a.soc_code, sizeof a.soc_code, "T210B01");
    snprintf(a.build_date, sizeof a.build_date, "12/10/26");
    snprintf(a.firmware, sizeof a.firmware, "23.5.0");
    bsnx_compose_lines(&a);
    snprintf(a.serial, sizeof a.serial, "XAW00000000000");
    assert(a.monitor == BSNX_MONITOR_BLUE && !strcmp(bsnx_monitor_name(a.monitor), "blue"));  /* old name */
    a.monitor = BSNX_MONITOR_VGA;
    bsnx_render(&a, fb);
    for (int i = 0; i < BSNX_W * BSNX_H; i++)
        assert(fb[i] == 0xFF000000u || fb[i] == 0xFFAAAAAAu || fb[i] == 0xFFFFFFFFu || fb[i] == 0xFFFF5555u);
    bsnx_info ref = a;
    ref.monitor = BSNX_MONITOR_VGA;
    ref.side_logo = BSNX_LOGO_ENERGY_STAR;
    ref.holidays.enabled = 0;
    ref.show_serial = 0;
    ref.serial[0] = 0;
    ref.extra[0][0] = 0;
    bsnx_render(&ref, fb2);
    assert(!memcmp(fb, fb2, sizeof fb));   /* side logo, serial, free lines, holidays do not change AMI */
    for (int m = BSNX_MONITOR_VGA_MONO; m <= BSNX_MONITOR_BLUE; m++) {   /* colour themes do */
        ref.monitor = m; bsnx_render(&ref, fb2);
        assert(memcmp(fb, fb2, sizeof fb));
    }
    assert(fb2[0] == ref.custom_background);
    ref.monitor = BSNX_MONITOR_HALLOWEEN; bsnx_render(&ref, fb2);
    assert(!memcmp(fb, fb2, sizeof fb));
    /* 10. CPU speed/count: keys reach the AMI picture */
    bsnx_render(&a, fb);
    const char *t10 = "cpu_speed = 1.79GHz\ncpu_count = 3\n";
    f = fmemopen((void *)t10, strlen(t10), "r");
    p = bsnx_config_apply(f, &a, out, sizeof out, log, sizeof log); fclose(f);
    assert(p == 0 && !strcmp(a.cpu_speed, "1.79GHz") && !strcmp(a.cpu_count, "3"));
    bsnx_render(&a, fb2);
    assert(memcmp(fb, fb2, sizeof fb));
    /* 11. menu input: same d-pad logic in both layouts, AMI skips the classic-only rows */
    ui_state u = {0};
    a.layout = BSNX_LAYOUT_AMI; a.monitor = BSNX_MONITOR_BLUE;
    ui_change(&a, &u, 0, 1);  assert(u.row == UI_STYLE && !u.dirty);
    ui_change(&a, &u, 1, 0);  assert(a.monitor == BSNX_MONITOR_VGA && u.dirty);
    ui_change(&a, &u, -1, 0); assert(a.monitor == BSNX_MONITOR_BLUE);
    ui_change(&a, &u, 0, 1);  assert(u.row == UI_HINT);
    int star = a.ami_energystar;
    ui_change(&a, &u, 0, 1);  assert(u.row == UI_ESTAR);
    ui_change(&a, &u, 1, 0);  assert(a.ami_energystar == !star);
    ui_change(&a, &u, 0, 1);  assert(u.row == UI_DELAY);
    u.dirty = 0;
    ui_change(&a, &u, 1, 0);  assert(!u.dirty && !u.delay);      /* no hekate_ipl.ini: nothing to change */
    u.hk.state = BSNX_HK_OK; u.hk.delay = u.delay = 3;
    ui_change(&a, &u, 1, 0);  assert(u.delay == 4 && u.dirty);
    ui_change(&a, &u, -1, 0); assert(u.delay == 3);
    ui_change(&a, &u, 0, 1);  assert(u.row == UI_SAVE);
    ui_change(&a, &u, 0, 1);  assert(u.row == UI_RESTORE);
    u.dirty = 0;
    ui_change(&a, &u, 1, 0);  assert(!u.dirty);                  /* an action, not a setting */
    ui_change(&a, &u, 0, 1);  assert(u.row == UI_UPDATE);
    u.dirty = 0;
    assert(ui_press_a(&a, &u) == UI_ACT_UPDATE && !u.dirty);
    u.row = UI_SAVE;    assert(ui_press_a(&a, &u) == UI_ACT_SAVE && !u.dirty);
    u.row = UI_RESTORE; assert(ui_press_a(&a, &u) == UI_ACT_RESTORE && !u.dirty);
    u.row = UI_HINT;    { int hint = a.hold_enabled; assert(ui_press_a(&a, &u) == UI_ACT_NONE && a.hold_enabled == !hint && u.dirty); }
    u.row = UI_UPDATE;  u.dirty = 0;
    ui_change(&a, &u, 0, 1);  assert(u.row == UI_LAYOUT);
    ui_change(&a, &u, 1, 0);  assert(a.layout == BSNX_LAYOUT_CLASSIC && u.row == UI_LAYOUT);
    ui_change(&a, &u, -1, 0); assert(a.layout == BSNX_LAYOUT_AMI);
    a.layout = BSNX_LAYOUT_CLASSIC; u.row = UI_HINT;
    ui_change(&a, &u, 0, 1);  assert(u.row == UI_SERIAL);
    /* nothing to undo: Restore is skipped; a new install offers 3..6 seconds only */
    ui_state n = { .row = UI_SAVE, .no_restore = 1, .hk = { .state = BSNX_HK_OK, .delay = 0 }, .delay = 3 };
    ui_change(&a, &n, 0, 1);  assert(n.row == UI_UPDATE);
    ui_change(&a, &n, 0, -1); assert(n.row == UI_SAVE);
    n.row = UI_DELAY;
    ui_change(&a, &n, -1, 0); assert(n.delay == 6);
    ui_change(&a, &n, 1, 0);  assert(n.delay == 3);
    n.installed = 1;          /* installed: the value hekate has stays reachable */
    ui_change(&a, &n, -1, 0); assert(n.delay == 0);
    /* 12. AMI counts memory in MB, but keeps a text from config.ini as written */
    char mem[32];
    bsnx_info_defaults(&a);
    bsnx_ami_memory(&a, mem, sizeof mem); assert(!strcmp(mem, "65920K OK"));
    snprintf(a.memory_test, sizeof a.memory_test, "4194304K OK");
    bsnx_ami_memory(&a, mem, sizeof mem); assert(!strcmp(mem, "4096MB OK"));
    const char *t14 = "memory = 2097152K OK\n";
    f = fmemopen((void *)t14, strlen(t14), "r");
    p = bsnx_config_apply(f, &a, out, sizeof out, log, sizeof log); fclose(f);
    bsnx_ami_memory(&a, mem, sizeof mem); assert(p == 0 && !strcmp(mem, "2097152K OK"));
    /* 13. AMI Energy Star: off by default, drawn only in the top right corner, long lines stop before it */
    bsnx_info_defaults(&a); assert(!a.ami_energystar);
    a.layout = BSNX_LAYOUT_AMI;
    memset(a.copyright_holder, 'W', sizeof a.copyright_holder - 1);
    memset(a.board_line, 'W', sizeof a.board_line - 1); a.board_line_set = 1;
    bsnx_render(&a, fb);
    const char *t13 = "ami_energystar = 1\n";
    f = fmemopen((void *)t13, strlen(t13), "r");
    p = bsnx_config_apply(f, &a, out, sizeof out, log, sizeof log); fclose(f);
    assert(p == 0 && a.ami_energystar);
    bsnx_render(&a, fb2);
    assert(memcmp(fb, fb2, sizeof fb));
    for (int y = 0; y < BSNX_H; y++)
        for (int x = 0; x < BSNX_W; x++)
            if (x < 960 || y >= 200) assert(fb[y * BSNX_W + x] == fb2[y * BSNX_W + x] || (x + 18 > 960 && y >= 136));
    /* 14. the holiday module never replaces an AMI picture */
    f = fopen("m.ini", "w"); assert(f); fputs("holidays = on\nlayout = ami\n", f); fclose(f);
    hol_cfg hc; hol_load_config("m.ini", &hc, out, sizeof out);
    assert(!hc.enabled);
    f = fopen("m.ini", "w"); assert(f); fputs("holidays = on\nlayout = classic\n", f); fclose(f);
    hol_load_config("m.ini", &hc, out, sizeof out);
    assert(hc.enabled);
    remove("m.ini");
    /* cpu_speed also drives the classic "CPU at ...MHz" line */
    bsnx_info_defaults(&a); assert(a.cpu_mhz == 1020);
    const char *tm = "cpu_speed = 1.79GHz\n";
    f = fmemopen((void *)tm, strlen(tm), "r");
    p = bsnx_config_apply(f, &a, out, sizeof out, log, sizeof log); fclose(f);
    assert(p == 0 && a.cpu_mhz == 1790);
    tm = "cpu_speed = 133MHz\n";
    f = fmemopen((void *)tm, strlen(tm), "r");
    p = bsnx_config_apply(f, &a, out, sizeof out, log, sizeof log); fclose(f);
    assert(p == 0 && a.cpu_mhz == 133);
    hekate_tests();
    puts("config_test OK");
    return 0;
}
