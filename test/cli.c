/* Host-side test driver: renders with the same code the Switch app uses.
 *   bsnx_cli [key=value ...] --rgba out.rgba --bmp out.bmp
 * keys: see the list of strcmp() below */
#include "../src/render.h"
#include <stdlib.h>
#include <string.h>

static uint32_t fb[BSNX_W * BSNX_H];
static uint8_t rgba_row[BSNX_W * 4];

static void sset(char *dst, size_t n, const char *src) {
    if (!n) return;
    strncpy(dst, src, n - 1);
    dst[n - 1] = 0;
}

int main(int argc, char **argv) {
    bsnx_info in; bsnx_info_defaults(&in);
    const char *rgba = 0, *bmp = 0;
    for (int a = 1; a < argc; a++) {
        if (!strcmp(argv[a], "--rgba") && a + 1 < argc) { rgba = argv[++a]; continue; }
        if (!strcmp(argv[a], "--bmp")  && a + 1 < argc) { bmp  = argv[++a]; continue; }
        char *eq = strchr(argv[a], '='); if (!eq) return 2; *eq = 0; const char *k = argv[a], *v = eq + 1;
        #define S(field) sset(in.field, sizeof in.field, v)
        if      (!strcmp(k, "cfw"))        { if (bsnx_apply_cfw_preset(&in, v)) return 3; }
        else if (!strcmp(k, "layout"))     { int l = bsnx_layout_from_name(v); if (l < 0) return 3; in.layout = l; }
        else if (!strcmp(k, "firmware"))   S(firmware);
        else if (!strcmp(k, "emmc"))       S(emmc);
        else if (!strcmp(k, "sd"))         S(sd);
        else if (!strcmp(k, "logo"))       { int l = bsnx_logo_from_name(v); if (l < 0) return 3; in.side_logo = l; }
        else if (!strcmp(k, "web"))        in.web_text = atoi(v);
        else if (!strcmp(k, "ami_energystar")) in.ami_energystar = atoi(v);
        else if (!strcmp(k, "hold"))       in.hold_enabled = atoi(v);
        else if (!strcmp(k, "hold_key"))   S(hold_key);
        else if (!strcmp(k, "hold_timing"))S(hold_timing);
        else if (!strcmp(k, "bootloader")) S(bootloader);
        else if (!strcmp(k, "memory"))     S(memory_test);
        else if (!strcmp(k, "year"))       S(copyright_year);
        else if (!strcmp(k, "name"))       S(cfw_name);
        else if (!strcmp(k, "holder"))     S(copyright_holder);
        else if (!strcmp(k, "version"))    S(cfw_version);
        else if (!strcmp(k, "monitor"))    { int m = bsnx_monitor_from_name(v); if (m < 0) return 3; in.monitor = m; }
        else if (!strcmp(k, "newyear_year")) in.newyear_year = atoi(v);
        else if (!strcmp(k, "custom_color")) { if (bsnx_color_from_name(v, &in.custom_text)) return 3; }
        else if (!strcmp(k, "highlight"))  { if (bsnx_color_from_name(v, &in.custom_highlight)) return 3; }
        else if (!strcmp(k, "background")) { if (bsnx_color_from_name(v, &in.custom_background)) return 3; }
        else if (!strcmp(k, "logo_color")) { if (bsnx_color_from_name(v, &in.custom_logo)) return 3; }
        else if (!strcmp(k, "vga_logo"))   in.vga_logo = atoi(v);
        else if (!strcmp(k, "color"))      in.text_color = 0xFF000000u | (uint32_t)strtoul(v, 0, 16);
        else if (!strcmp(k, "model_code")) S(model_code);
        else if (!strcmp(k, "soc_code"))   S(soc_code);
        else if (!strcmp(k, "date"))       S(build_date);
        else if (!strcmp(k, "board_line")) { S(board_line); in.board_line_set = 1; }
        else if (!strcmp(k, "bios_id"))    { S(bios_id);    in.bios_id_set = 1; }
        else if (!strcmp(k, "product"))    S(product);
        else if (!strcmp(k, "cpu"))        S(cpu);
        else if (!strcmp(k, "sec_master")) S(secondary_master);
        else if (!strcmp(k, "sec_slave"))  S(secondary_slave);
        else if (!strcmp(k, "serial"))     { S(serial); in.show_serial = 1; }
        else if (!strcmp(k, "line1"))      S(extra[0]);
        else if (!strcmp(k, "line2"))      S(extra[1]);
        else if (!strcmp(k, "line3"))      S(extra[2]);
        else if (!strcmp(k, "line4"))      S(extra[3]);
        else return 4;
    }
    bsnx_compose_lines(&in);
    bsnx_render(&in, fb);
    if (rgba) {
        FILE *f = fopen(rgba, "wb");
        if (!f) return 5;
        int bad = 0;
        for (int y = 0; y < BSNX_H; y++) {
            const uint32_t *src = &fb[(size_t)y * BSNX_W];
            for (int x = 0; x < BSNX_W; x++) {
                uint32_t c = src[x];
                rgba_row[x * 4 + 0] = (uint8_t)(c >> 16);
                rgba_row[x * 4 + 1] = (uint8_t)(c >> 8);
                rgba_row[x * 4 + 2] = (uint8_t)c;
                rgba_row[x * 4 + 3] = 255;
            }
            if (fwrite(rgba_row, 1, sizeof rgba_row, f) != sizeof rgba_row) { bad = 1; break; }
        }
        if (fclose(f) != 0 || bad) return 5;
    }
    if (bmp) {
        FILE *f = fopen(bmp, "wb");
        if (!f) return 5;
        int rc = bsnx_write_bootlogo_bmp(f, fb);
        if (fclose(f) != 0 || rc) return 5;
    }
    return 0;
}
