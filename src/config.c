#include "config.h"
#include <string.h>
#include <ctype.h>

const char BSNX_DEFAULT_CONFIG[] =
"# bootscreen-vga-hekate config. Lines starting with # are ignored. Remove the # to use a line.\n"
"# Firmware version, memory, internal storage and SD size are read from the console automatically.\n"
"# Put 'cfw' first: it sets the name + copyright text, later lines can still override them.\n"
"\n"
"# cfw = atmosphere        (atmosphere | reinx | rajnx | sxos)\n"
"# name = Atmosphere\n"
"# holder = Team ReSwitched\n"
"# year = 2018             (default: 2018)\n"
"# version =               (Atmosphere version is shown after the name; set a text here to change it, leave empty to hide)\n"
"# product = Nintendo Switch   (default: Nintendo Switch / Lite / OLED, from the console)\n"
"# cpu = Nvidia Tegra X1+ SoC  (default: from the console model)\n"
"# logo = energystar       (none | energystar | energystar_atmosphere | atmosphere)\n"
"# monitor = vga           (vga | vga_mono | green | amber)\n"
"hold = 1\n"
"hold_key = VOL DOWN\n"
"hold_timing = on boot     (on boot | now)\n"
"bootloader = Hekate\n"
"# memory = 4194304K OK    (default: read from the console)\n"
"\n"
"# Override the automatic values only if they are wrong for you:\n"
"# firmware = 21.0.0\n"
"# board_line = Nintendo HEG-001 BIOS Revision 23.5.0   (default: built from model + firmware; empty = hide)\n"
"# bios_id = 12/10/26-T210B01-HEG001-23.5.0-00           (Award-style line at the very bottom; empty = hide)\n"
"# secondary_master = None   (default: emuMMC (partition) / emuMMC (file) / None)\n"
"# secondary_slave = None\n"
"\n"
"# Free text lines under the detect lines (up to 4) and the console serial number:\n"
"# show_serial = 1\n"
"# line1 = Owner : Umar\n"
"# line2 = Press DEL to enter SETUP\n"
"# emmc = 64G\n"
"# sd = 512G\n"
"\n"
"# Where to write the picture (the old file is saved once as .bak):\n"
"# output = sdmc:/bootloader/bootlogo.bmp\n";

static void logf_add(char *log, size_t sz, const char *msg, const char *a) {
    size_t n = strlen(log);
    if (n + 1 < sz) snprintf(log + n, sz - n, "%s%s\n", msg, a ? a : "");
}
static char *trim(char *s) {
    while (isspace((unsigned char)*s)) s++;
    char *e = s + strlen(s);
    while (e > s && isspace((unsigned char)e[-1])) *--e = 0;
    return s;
}
static void sset(char *dst, size_t n, const char *src) { strncpy(dst, src, n - 1); dst[n - 1] = 0; }

/* 1/yes/true/on -> 1, 0/no/false/off -> 0, anything else -> -1 */
static int parse_bool(const char *v) {
    if (!strcmp(v, "1") || !strcmp(v, "yes") || !strcmp(v, "true") || !strcmp(v, "on")) return 1;
    if (!strcmp(v, "0") || !strcmp(v, "no") || !strcmp(v, "false") || !strcmp(v, "off")) return 0;
    return -1;
}
static int is_ascii(const char *s) {
    for (; *s; s++) if ((unsigned char)*s >= 0x80) return 0;
    return 1;
}

int bsnx_config_apply(FILE *f, bsnx_info *in, char *out_path, size_t out_sz, char *log, size_t log_sz) {
    char line[256]; int problems = 0, first = 1;
    if (log_sz) log[0] = 0;
    while (fgets(line, sizeof line, f)) {
        char *s = line;
        if (first && !strncmp(s, "\xEF\xBB\xBF", 3)) s += 3;   /* UTF-8 BOM added by some editors */
        first = 0;
        s = trim(s);
        if (!*s || *s == '#' || *s == ';') continue;
        char *eq = strchr(s, '=');
        if (!eq) { logf_add(log, log_sz, "line without '=': ", s); problems++; continue; }
        *eq = 0;
        char *k = trim(s), *v = trim(eq + 1);
        /* allow a trailing "(...)" hint copied from the template, e.g. "on boot     (on boot | now)" */
        char *hint = strstr(v, "  ("); if (hint) { *hint = 0; v = trim(v); }
        /* "version =   (long hint)" uncommented from the template means an empty value */
        if (!strcmp(k, "version") && v[0] == '(') v = "";
        if (strcmp(k, "output") && !is_ascii(v)) { logf_add(log, log_sz, "only Latin characters can be drawn: ", k); problems++; continue; }

        #define IS(x) (strcmp(k, x) == 0)
        #define SET(field) sset(in->field, sizeof in->field, v)
        if      (IS("cfw"))         { if (bsnx_apply_cfw_preset(in, v)) { logf_add(log, log_sz, "unknown cfw: ", v); problems++; } }
        else if (IS("name"))        SET(cfw_name);
        else if (IS("holder"))      SET(copyright_holder);
        else if (IS("year"))        SET(copyright_year);
        else if (IS("logo"))        { int l = bsnx_logo_from_name(v); if (l < 0) { logf_add(log, log_sz, "unknown logo: ", v); problems++; } else in->side_logo = l; }
        else if (IS("monitor"))     { int mon = bsnx_monitor_from_name(v); if (mon < 0) { logf_add(log, log_sz, "unknown monitor: ", v); problems++; } else in->monitor = mon; }
        else if (IS("hold")) { int b = parse_bool(v); if (b < 0) { logf_add(log, log_sz, "use 1 or 0 for: ", k); problems++; } else in->hold_enabled = b; }
        else if (IS("hold_key"))    SET(hold_key);
        else if (IS("hold_timing")) SET(hold_timing);
        else if (IS("bootloader"))  SET(bootloader);
        else if (IS("memory"))      SET(memory_test);
        else if (IS("version"))     SET(cfw_version);
        else if (IS("product"))     SET(product);
        else if (IS("cpu"))         SET(cpu);
        else if (IS("secondary_master")) SET(secondary_master);
        else if (IS("secondary_slave"))  SET(secondary_slave);
        else if (IS("show_serial")) { int b = parse_bool(v); if (b < 0) { logf_add(log, log_sz, "use 1 or 0 for: ", k); problems++; } else in->show_serial = b; }
        else if (IS("board_line"))  { SET(board_line); in->board_line_set = 1; }
        else if (IS("bios_id"))     { SET(bios_id);    in->bios_id_set = 1; }
        else if (IS("line1"))       SET(extra[0]);
        else if (IS("line2"))       SET(extra[1]);
        else if (IS("line3"))       SET(extra[2]);
        else if (IS("line4"))       SET(extra[3]);
        else if (IS("firmware"))    SET(firmware);
        else if (IS("emmc"))        SET(emmc);
        else if (IS("sd"))          SET(sd);
        else if (IS("output"))      sset(out_path, out_sz, v);
        else { logf_add(log, log_sz, "unknown key: ", k); problems++; }
    }
    return problems;
}
