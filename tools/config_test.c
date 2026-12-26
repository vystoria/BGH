/* Host test for src/config.c */
#include "../src/ui.h"
#include "../src/config.h"
#include <assert.h>
#include <string.h>
#include <stdlib.h>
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
    ui_change(&a, &u, 0, 1);  assert(u.row == UI_SAVE);
    ui_change(&a, &u, 0, 1);  assert(u.row == UI_LAYOUT);
    ui_change(&a, &u, 1, 0);  assert(a.layout == BSNX_LAYOUT_CLASSIC && u.row == UI_LAYOUT);
    ui_change(&a, &u, -1, 0); assert(a.layout == BSNX_LAYOUT_AMI);
    a.layout = BSNX_LAYOUT_CLASSIC; u.row = UI_HINT;
    ui_change(&a, &u, 0, 1);  assert(u.row == UI_SERIAL);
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
    puts("config_test OK");
    return 0;
}
