#include "config.h"
#include <stdlib.h>
#include <string.h>

const char BSNX_DEFAULT_CONFIG[] =
"# BGH config. Lines starting with # are ignored. Remove the # to use a line.\n"
"# Firmware version, memory, internal storage and SD size are read from the console automatically.\n"
"# Layout: classic = Award-style BIOS screen with the Energy Star logo, colour themes and holidays\n"
"#         ami     = AMIBIOS-style screen with colour themes (holidays, serial, free lines and\n"
"#                   the side logo do not apply there)\n"
"# layout = classic        (classic | ami)\n"
"# Put 'cfw' first: it sets the name + copyright text, later lines can still override them.\n"
"\n"
"# cfw = atmosphere        (atmosphere | reinx | rajnx | sxos)\n"
"# name = Atmosphere\n"
"# holder = Team ReSwitched\n"
"# year = 2018             (default: 2018)\n"
"# version =               (Atmosphere version is shown after the name; set a text here to change it, leave empty to hide)\n"
"# product = Nintendo Switch   (default: Nintendo Switch / Lite / OLED, from the console)\n"
"# cpu = Nvidia Tegra X1+ SoC  (default: from the console model)\n"
"# cpu_speed = 1.02GHz     (default: current CPU clock from the system)\n"
"# cpu_count = 4           (ami only)\n"
"# ami_energystar = 1      (ami only: Energy Star logo in the top right corner)\n"
"# logo = energystar       (classic only: none | energystar | energystar_atmosphere | atmosphere)\n"
"# monitor = vga           (vga | vga_mono | green | amber | inverse | blue; classic only: halloween | newyear)\n"
"# Your own colours for monitor = blue: a VGA colour name (light_red, brown, cyan...) or #RRGGBB\n"
"# color = light_cyan\n"
"# highlight = yellow\n"
"# background = blue\n"
"# logo_color = white\n"
"\n"
"# Holiday pictures switch by themselves (Holiday pictures in the app). Classic layout only. Dates are MM-DD..MM-DD.\n"
"# holidays = off\n"
"# halloween_dates = 10-24..11-01\n"
"# newyear_dates = 12-20..01-10\n"
"\n"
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
"# Free text lines under the detect lines (up to 4, classic layout only) and the console serial number:\n"
"# show_serial = 1\n"
"# line1 = Owner : Player\n"
"# line2 = Press DEL to enter SETUP\n"
"# emmc = 64G\n"
"# sd = 512G\n"
"\n"
"# Where to write the picture (a logo not made by BGH is kept as .bak, .bak2 ...):\n"
"# output = sdmc:/bootloader/bootlogo.bmp\n";

static void logf_add(char *log, size_t sz, const char *msg, const char *a) {
    if (!log || !sz) return;
    size_t n = strlen(log);
    if (n + 1 < sz) snprintf(log + n, sz - n, "%s%s\n", msg, a ? a : "");
}

static void sset(char *dst, size_t n, const char *src) {
    if (!dst || !n) return;
    strncpy(dst, src, n - 1);
    dst[n - 1] = 0;
}

static int is_printable_ascii(const char *s) {
    for (; *s; s++) {
        unsigned char c = (unsigned char)*s;
        if (c < 0x20 || c >= 0x7F) return 0;
    }
    return 1;
}

static int is_free_text_key(const char *k) {
    return !strcmp(k, "output") || !strcmp(k, "line1") || !strcmp(k, "line2") ||
           !strcmp(k, "line3") || !strcmp(k, "line4");
}

int bsnx_config_apply(FILE *f, bsnx_info *in, char *out_path, size_t out_sz, char *log, size_t log_sz) {
    char line[256], *k, *v; int problems = 0, r;
    if (log && log_sz) log[0] = 0;
    if (!f || !in) return 0;
    while ((r = hol_read_line(f, line, sizeof line)) != 0) {
        int kind = hol_split_kv(line, &k, &v);
        if (kind == 0) continue;                     /* a comment may be as long as it likes */
        if (r == 2) { logf_add(log, log_sz, "line is too long: ", k); problems++; continue; }
        if (kind < 0) { logf_add(log, log_sz, "line without '=': ", k); problems++; continue; }
        if (!is_free_text_key(k)) hol_strip_hint(v);
        /* "version =   (long hint)" uncommented from the template means an empty value */
        if (!strcmp(k, "version") && v[0] == '(') v = "";
        if (strcmp(k, "output") && !is_printable_ascii(v)) {
            logf_add(log, log_sz, "only printable Latin characters can be drawn: ", k);
            problems++;
            continue;
        }

        #define IS(x) (strcmp(k, x) == 0)
        #define SET(field) sset(in->field, sizeof in->field, v)
        if      (IS("cfw"))         { if (bsnx_apply_cfw_preset(in, v)) { logf_add(log, log_sz, "unknown cfw: ", v); problems++; } }
        else if (IS("layout"))      { int l = bsnx_layout_from_name(v); if (l < 0) { logf_add(log, log_sz, "unknown layout: ", v); problems++; } else in->layout = l; }
        else if (IS("name"))        SET(cfw_name);
        else if (IS("holder"))      SET(copyright_holder);
        else if (IS("year"))        SET(copyright_year);
        else if (IS("logo"))        { int l = bsnx_logo_from_name(v); if (l < 0) { logf_add(log, log_sz, "unknown logo: ", v); problems++; } else in->side_logo = l; }
        else if (IS("monitor"))     { int mon = bsnx_monitor_from_name(v); if (mon < 0) { logf_add(log, log_sz, "unknown monitor: ", v); problems++; } else in->monitor = mon; }
        else if (IS("color") || IS("highlight") || IS("background") || IS("logo_color")) {
            uint32_t *dst = IS("color") ? &in->custom_text : IS("highlight") ? &in->custom_highlight
                          : IS("background") ? &in->custom_background : &in->custom_logo;
            if (bsnx_color_from_name(v, dst)) { logf_add(log, log_sz, "unknown color: ", v); problems++; }
        }
        else if (IS("holidays") || IS("halloween_dates") || IS("newyear_dates")) {
            if (hol_set_key(&in->holidays, k, v) < 0) { logf_add(log, log_sz, "bad value for: ", k); problems++; }
        }
        else if (IS("hold")) { int b = hol_parse_bool(v); if (b < 0) { logf_add(log, log_sz, "use 1 or 0 for: ", k); problems++; } else in->hold_enabled = b; }
        else if (IS("hold_key"))    SET(hold_key);
        else if (IS("hold_timing")) SET(hold_timing);
        else if (IS("bootloader"))  SET(bootloader);
        else if (IS("memory"))      { SET(memory_test); in->memory_set = 1; }
        else if (IS("version"))     SET(cfw_version);
        else if (IS("product"))     SET(product);
        else if (IS("cpu"))         SET(cpu);
        else if (IS("cpu_speed"))   {
            SET(cpu_speed);
            char *unit;                                    /* "1.02GHz" or "133MHz" */
            double x = strtod(v, &unit);
            while (*unit == ' ') unit++;                    /* "1.02 GHz" */
            int ghz = *unit == 'G' || *unit == 'g';
            if (x > 0 && x < 100000) in->cpu_mhz = (unsigned)(ghz ? x * 1000 + 0.5 : x + 0.5);
        }
        else if (IS("cpu_count"))   SET(cpu_count);
        else if (IS("secondary_master")) SET(secondary_master);
        else if (IS("secondary_slave"))  SET(secondary_slave);
        else if (IS("ami_energystar")) { int b = hol_parse_bool(v); if (b < 0) { logf_add(log, log_sz, "use 1 or 0 for: ", k); problems++; } else in->ami_energystar = b; }
        else if (IS("show_serial")) { int b = hol_parse_bool(v); if (b < 0) { logf_add(log, log_sz, "use 1 or 0 for: ", k); problems++; } else in->show_serial = b; }
        else if (IS("board_line"))  { SET(board_line); in->board_line_set = 1; }
        else if (IS("bios_id"))     { SET(bios_id);    in->bios_id_set = 1; }
        else if (IS("line1"))       SET(extra[0]);
        else if (IS("line2"))       SET(extra[1]);
        else if (IS("line3"))       SET(extra[2]);
        else if (IS("line4"))       SET(extra[3]);
        else if (IS("firmware"))    SET(firmware);
        else if (IS("emmc"))        SET(emmc);
        else if (IS("sd"))          SET(sd);
        else if (IS("output")) {
            size_t len = strlen(v);
            if (!len || v[len - 1] == '/') { logf_add(log, log_sz, "invalid output path: ", v); problems++; }
            else sset(out_path, out_sz, v);
        }
        else { logf_add(log, log_sz, "unknown key: ", k); problems++; }
    }
    return problems;
}

/* Rewrites the file in a single atomic pass for all given key/value pairs:
 * the first active line of each key is replaced, duplicates are dropped,
 * and missing keys are appended at the end. */
int bsnx_config_set_many(const char *path, const bsnx_config_kv *pairs, size_t count) {
    if (!path || (!pairs && count)) return -1;
    if (count == 0) return 0;

    char tmp[320], line[256], *k, *v;
    int w = snprintf(tmp, sizeof tmp, "%s.tmp", path);
    if (w < 0 || (size_t)w >= sizeof tmp) return -1;

    unsigned char *done = (unsigned char *)calloc(count, 1);
    if (!done) return -1;

    FILE *in = fopen(path, "rb");
    if (!in) { free(done); return -1; }
    FILE *out = fopen(tmp, "wb");
    if (!out) { fclose(in); free(done); return -1; }

    int c, at_line_start = 1;
    for (;;) {
        /* copy line by line without a length limit: only the start of a line is inspected */
        size_t n = 0;
        while (n + 1 < sizeof line && (c = fgetc(in)) != EOF) {
            line[n++] = (char)c;
            if (c == '\n') break;
        }
        if (!n) break;
        line[n] = 0;
        int complete = line[n - 1] == '\n';
        int matched = 0;
        if (at_line_start) {
            char copy[256];
            memcpy(copy, line, n + 1);
            if (hol_split_kv(copy, &k, &v) == 1) {
                for (size_t i = 0; i < count; i++) {
                    if (!strcmp(k, pairs[i].key)) {
                        if (!done[i]) fprintf(out, "%s = %s\n", pairs[i].key, pairs[i].value);
                        done[i] = 1;
                        matched = 1;
                        break;
                    }
                }
            }
        }
        if (matched) {
            while (!complete && (c = fgetc(in)) != EOF && c != '\n') {}
            at_line_start = 1;
            continue;
        }
        fwrite(line, 1, n, out);
        at_line_start = complete;
    }

    int need_nl = !at_line_start;
    for (size_t i = 0; i < count; i++) {
        if (!done[i]) {
            fprintf(out, "%s%s = %s\n", need_nl ? "\n" : "", pairs[i].key, pairs[i].value);
            need_nl = 0;
        }
    }
    free(done);

    int bad = ferror(in) || ferror(out);
    fclose(in);
    if (fclose(out) != 0) bad = 1;
    if (!bad && bsnx_replace_file(tmp, path) == 0) return 0;
    remove(tmp);
    return -1;
}
