#include "render.h"
#include "font437.h"
#include "sprites.h"
#include "holiday_art.h"
#include <stdlib.h>
#include <string.h>

#define VGA_LIGHT_GRAY 0xFFAAAAAAu   /* text attribute 07h on a real VGA card */
static uint32_t g_base = VGA_LIGHT_GRAY;
static int g_vga_logo = 1;
static int g_cut_x = 0;              /* 0 = no limit; else text at y >= 496 stops before this column */
#define WHITE 0xFFFFFFFFu
#define BLACK 0xFF000000u

/* ---------- little helpers ---------- */
static void sset(char *dst, size_t n, const char *src) { strncpy(dst, src, n - 1); dst[n - 1] = 0; }

void bsnx_info_defaults(bsnx_info *i) {
    memset(i, 0, sizeof *i);
    bsnx_apply_cfw_preset(i, "atmosphere");
    sset(i->copyright_year, sizeof i->copyright_year, "2018");
    sset(i->product,     sizeof i->product,     "Nintendo Switch");
    sset(i->cpu,         sizeof i->cpu,         "Nvidia Tegra X1 SoC");
    sset(i->secondary_master, sizeof i->secondary_master, "None");
    sset(i->secondary_slave,  sizeof i->secondary_slave,  "None");
    sset(i->firmware,    sizeof i->firmware,    "8.0.1");
    sset(i->memory_test, sizeof i->memory_test, "65920K OK");
    sset(i->emmc,        sizeof i->emmc,        "32G");
    sset(i->sd,          sizeof i->sd,          "128G");
    i->side_logo    = BSNX_LOGO_ENERGY_STAR;
    i->hold_enabled = 1;
    sset(i->hold_key,    sizeof i->hold_key,    "VOL DOWN");
    sset(i->hold_timing, sizeof i->hold_timing, "on boot");
    sset(i->bootloader,  sizeof i->bootloader,  "Hekate");
    i->text_color = VGA_LIGHT_GRAY;
    i->custom_text = i->custom_logo = VGA_LIGHT_GRAY;
    i->custom_highlight = WHITE;
    i->custom_background = BLACK;
    i->vga_logo = 1;
    hol_defaults(&i->holidays);
}

void bsnx_compose_lines(bsnx_info *i) {
    int mm, dd, yy;
    if (!i->newyear_year && sscanf(i->build_date, "%d/%d/%d", &mm, &dd, &yy) == 3)
        i->newyear_year = hol_newyear_year(2000 + yy, mm);
    if (!i->board_line_set) {
        if (i->model_code[0]) snprintf(i->board_line, sizeof i->board_line, "Nintendo %s BIOS Revision %s", i->model_code, i->firmware);
        else i->board_line[0] = 0;
    }
    if (!i->bios_id_set) {
        i->bios_id[0] = 0;
        if (i->model_code[0] || i->soc_code[0]) {
            char model[16], *m = model;
            for (const char *c = i->model_code; *c && m < model + sizeof model - 1; c++) if (*c != '-') *m++ = *c;
            *m = 0;
            const char *parts[4] = { i->build_date, i->soc_code, model, i->firmware };
            size_t n = 0;
            for (int k = 0; k < 4; k++) {
                if (!parts[k][0]) continue;
                n += snprintf(i->bios_id + n, sizeof i->bios_id - n, "%s%s", n ? "-" : "", parts[k]);
                if (n >= sizeof i->bios_id) { n = sizeof i->bios_id - 1; break; }
            }
            snprintf(i->bios_id + n, sizeof i->bios_id - n, "-00");
        }
    }
}

int bsnx_apply_cfw_preset(bsnx_info *i, const char *cfw) {
    const char *name, *holder;
    if      (!strcmp(cfw, "atmosphere")) { name = "Atmosphere"; holder = "Team ReSwitched"; }
    else if (!strcmp(cfw, "reinx"))      { name = "ReiNX";      holder = "Rei"; }
    else if (!strcmp(cfw, "rajnx"))      { name = "RajNX";      holder = "rajkosto"; }
    else if (!strcmp(cfw, "sxos"))       { name = "SX OS";      holder = "Team Xecuter"; }
    else return -1;
    sset(i->cfw_name, sizeof i->cfw_name, name);
    sset(i->copyright_holder, sizeof i->copyright_holder, holder);
    if (strcmp(cfw, "atmosphere") != 0) i->cfw_version[0] = 0;
    return 0;
}

static const char *const MONITORS[BSNX_MONITOR_COUNT] = {
    "vga", "vga_mono", "green", "amber", "inverse", "custom", "halloween", "newyear" };

int bsnx_monitor_from_name(const char *n) {
    for (int i = 0; i < BSNX_MONITOR_COUNT; i++)
        if (!strcmp(n, MONITORS[i])) return i;
    return -1;
}
const char *bsnx_monitor_name(int m) { return MONITORS[m >= 0 && m < BSNX_MONITOR_COUNT ? m : 0]; }

/* Brightness = 30% red + 59% green + 11% blue (VGA gray-scale summing), then tinted like the tube. */
static void apply_monitor(uint32_t *fb, int monitor) {
    static const uint8_t TINT[BSNX_MONITOR_AMBER + 1][3] = {
        {255, 255, 255}, {255, 255, 255}, {0, 255, 140}, {255, 176, 0},
    };
    if (monitor < BSNX_MONITOR_VGA_MONO || monitor > BSNX_MONITOR_AMBER) return;
    const uint8_t *t = TINT[monitor];
    for (int i = 0; i < BSNX_W * BSNX_H; i++) {
        uint32_t c = fb[i];
        uint32_t y = (30 * ((c >> 16) & 255) + 59 * ((c >> 8) & 255) + 11 * (c & 255) + 50) / 100;
        fb[i] = 0xFF000000u | (y * t[0] + 127) / 255 << 16 | (y * t[1] + 127) / 255 << 8 | (y * t[2] + 127) / 255;
    }
}

/* the 16 colours of the default VGA palette */
int bsnx_color_from_name(const char *n, uint32_t *out) {
    static const struct { const char *name; uint32_t rgb; } VGA[16] = {
        {"black", 0x000000}, {"blue", 0x0000AA}, {"green", 0x00AA00}, {"cyan", 0x00AAAA},
        {"red", 0xAA0000}, {"magenta", 0xAA00AA}, {"brown", 0xAA5500}, {"light_gray", 0xAAAAAA},
        {"dark_gray", 0x555555}, {"light_blue", 0x5555FF}, {"light_green", 0x55FF55}, {"light_cyan", 0x55FFFF},
        {"light_red", 0xFF5555}, {"light_magenta", 0xFF55FF}, {"yellow", 0xFFFF55}, {"white", 0xFFFFFF},
    };
    for (int i = 0; i < 16; i++)
        if (!strcmp(n, VGA[i].name)) { *out = 0xFF000000u | VGA[i].rgb; return 0; }
    if (n[0] != '#' || strlen(n) != 7 || strspn(n + 1, "0123456789abcdefABCDEF") != 6) return -1;
    *out = 0xFF000000u | (uint32_t)strtoul(n + 1, NULL, 16);
    return 0;
}

int bsnx_logo_from_name(const char *n) {
    if (!strcmp(n, "none"))                  return BSNX_LOGO_NONE;
    if (!strcmp(n, "energystar"))            return BSNX_LOGO_ENERGY_STAR;
    if (!strcmp(n, "energystar_atmosphere")) return BSNX_LOGO_ENERGY_STAR_ATMOSPHERE;
    if (!strcmp(n, "atmosphere"))            return BSNX_LOGO_ATMOSPHERE;
    return -1;
}

/* ---------- drawing primitives (mirror of the canvas calls in core.js) ---------- */
static void fill_rect(uint32_t *fb, int x, int y, int w, int h, uint32_t c) {
    for (int j = y; j < y + h; j++) for (int i = x; i < x + w; i++)
        if (i >= 0 && i < BSNX_W && j >= 0 && j < BSNX_H) fb[j * BSNX_W + i] = c;
}

/* ctx.drawImage(sheet, sx,sy,sw,sh, dx,dy,dw,dh) with imageSmoothingEnabled=false:
 * nearest neighbour, sampling at the centre of each destination pixel. When that centre lands exactly
 * on a source pixel border, Chromium (float maths) picks the lower pixel - hence (num-1)/den, not num/den. */
static void draw_sprite(uint32_t *fb, int sx, int sy, int sw, int sh, int dx, int dy, int dw, int dh) {
    for (int j = 0; j < dh; j++) {
        int srow = sy + (int)(((2L * j + 1) * sh - 1) / (2L * dh));
        for (int i = 0; i < dw; i++) {
            int scol = sx + (int)(((2L * i + 1) * sw - 1) / (2L * dw));
            const uint8_t *p = &SPRITES_RGBA[((size_t)srow * SPRITES_W + scol) * 4];
            uint32_t a = p[3], r = p[0], g = p[1], b = p[2];
            if (g_vga_logo) {   /* the logos use pure 8-bit primaries; a VGA text-mode screen only has the bright 16-colour versions */
                if      (r == 0x00 && g == 0x00 && b == 0xFF) { r = 0x55; g = 0x55; b = 0xFF; }   /* bright blue   (09h) */
                else if (r == 0xFF && g == 0xFF && b == 0x00) { r = 0xFF; g = 0xFF; b = 0x55; }   /* bright yellow (0Eh) */
                else if (r == 0x00 && g == 0xFF && b == 0x00) { r = 0x55; g = 0xFF; b = 0x55; }   /* bright green  (0Ah) */
            }
            int X = dx + i, Y = dy + j;
            if (X < 0 || X >= BSNX_W || Y < 0 || Y >= BSNX_H) continue;
            uint32_t *d = &fb[Y * BSNX_W + X];
            if (a == 255) { *d = 0xFF000000u | r << 16 | g << 8 | b; }
            else if (a) { /* source-over (only matters if the sheet ever gets transparency) */
                uint32_t dr = (*d >> 16) & 255, dg = (*d >> 8) & 255, db = *d & 255;
                dr = (r * a + dr * (255 - a) + 127) / 255; dg = (g * a + dg * (255 - a) + 127) / 255; db = (b * a + db * (255 - a) + 127) / 255;
                *d = 0xFF000000u | dr << 16 | dg << 8 | db;
            }
        }
    }
}

/* One glyph at 32px = every font pixel becomes 2x2. Glyph box is 9x16 font pixels -> 18x32 px, top-aligned at y. */
static void draw_glyph(uint32_t *fb, int x, int y, unsigned char ch, uint32_t color) {
    for (int row = 0; row < 16; row++) {
        uint16_t bits = FONT437[ch][row];
        if (!bits) continue;
        for (int col = 0; col < 9; col++) {
            if (!(bits & (0x100 >> col))) continue;
            fill_rect(fb, x + col * 2, y + row * 2, 2, 2, color);
        }
    }
}

/* Mirror of drawText() in core.js: 16 px per character, '_' flips white<->base colour and takes no space. */
static void draw_text(uint32_t *fb, const char *text, int x, int y) {
    uint32_t base = g_base, cur = g_base;
    int pos = 0;
    for (const unsigned char *p = (const unsigned char *)text; *p; p++) {
        if (*p == '_') { cur = (cur == WHITE) ? base : WHITE; continue; }
        if (g_cut_x && y >= 496 && x + pos * 16 + 18 > g_cut_x) break;
        draw_glyph(fb, x + pos * 16, y, *p, cur);
        pos++;
    }
}

static void draw_textf(uint32_t *fb, int x, int y, const char *a, const char *b, const char *c) {
    char line[160];
    snprintf(line, sizeof line, "%s%s%s", a, b, c);
    draw_text(fb, line, x, y);
}

/* ---------- colour themes and holiday pictures ---------- */
/* repaint the finished VGA picture: background, text, highlights, logos */
static void apply_theme(uint32_t *fb, const bsnx_info *in) {
    uint32_t bg = BLACK, text, hi, logo;
    switch (in->monitor) {
        case BSNX_MONITOR_INVERSE:   bg = VGA_LIGHT_GRAY; text = BLACK; hi = WHITE; logo = BLACK; break;
        case BSNX_MONITOR_HALLOWEEN: text = 0xFFAA5500u; hi = 0xFFFFFF55u; logo = 0xFFFF55FFu; break;
        case BSNX_MONITOR_NEWYEAR:   text = 0xFF00AAAAu; hi = WHITE;       logo = 0xFFFF5555u; break;
        case BSNX_MONITOR_CUSTOM:    bg = in->custom_background; text = in->custom_text;
                                     hi = in->custom_highlight;  logo = in->custom_logo; break;
        default: return;
    }
    uint32_t normal = in->text_color ? in->text_color : VGA_LIGHT_GRAY;
    for (int i = 0; i < BSNX_W * BSNX_H; i++) {
        uint32_t c = fb[i];
        fb[i] = c == BLACK ? bg : c == normal ? text : c == WHITE ? hi : logo;
    }
}

/* art is painted on empty background only, so it never covers the text */
static void draw_art(uint32_t *fb, const holiday_run *runs, size_t n, const uint32_t *palette) {
    for (size_t k = 0; k < n; k++) {
        uint32_t *d = &fb[(size_t)runs[k].y * BSNX_W + runs[k].x];
        for (int i = 0; i < runs[k].len; i++)
            if (d[i] == BLACK) d[i] = palette[runs[k].color];
    }
}

/* big 5x7 digits, 10 px per cell, four of them at (960, 290) */
static void draw_year(uint32_t *fb, int year) {
    static const uint8_t DIGITS[10][7] = {
        {31,17,17,17,17,17,31}, { 4,12, 4, 4, 4, 4,31}, {31, 1, 1,31,16,16,31}, {31, 1, 1,31, 1, 1,31},
        {17,17,17,31, 1, 1, 1}, {31,16,16,31, 1, 1,31}, {31,16,16,31,17,17,31}, {31, 1, 1, 2, 4, 4, 4},
        {31,17,17,31,17,17,31}, {31,17,17,31, 1, 1,31},
    };
    if (year < 2000 || year > 2999) return;
    for (int k = 3, v = year; k >= 0; k--, v /= 10)
        for (int r = 0; r < 7; r++)
            for (int c = 0; c < 5; c++)
                if (DIGITS[v % 10][r] & (16 >> c))
                    fill_rect(fb, 960 + 65 * k + 10 * c, 290 + 10 * r, 10, 10, 0xFFFFFF55u);
}

/* ---------- the screen ---------- */
void bsnx_render(const bsnx_info *in, uint32_t *fb) {
    char line[200];
    g_base = in->text_color ? in->text_color : VGA_LIGHT_GRAY;
    g_vga_logo = in->vga_logo;
    fill_rect(fb, 0, 0, BSNX_W, BSNX_H, BLACK);
    int holiday = in->monitor == BSNX_MONITOR_HALLOWEEN || in->monitor == BSNX_MONITOR_NEWYEAR;
    g_cut_x = holiday ? BSNX_ART_X : 0;

    draw_sprite(fb, 40, 10, 21, 29, 8, 16, 42, 58);               /* little blue man */
    switch (holiday ? BSNX_LOGO_NONE : in->side_logo) {   /* the holiday picture takes the logo's place */
        case BSNX_LOGO_ENERGY_STAR:
            draw_sprite(fb, 0, 0, 133, 84, 966, 16, 266, 168);
            fill_rect(fb, 1040, 36, 50, 60, BLACK);                /* hide the blue man inside the logo */
            break;
        case BSNX_LOGO_ENERGY_STAR_ATMOSPHERE:
            draw_sprite(fb, 0, 84, 133, 84, 966, 16, 266, 168);
            break;
        case BSNX_LOGO_ATMOSPHERE:
            draw_sprite(fb, 30, 168, 101, 84, 1100, 16, 151, 134);
            break;
        default: break;
    }

    if (in->cfw_version[0]) snprintf(line, sizeof line, "%s %s", in->cfw_name, in->cfw_version);
    else                    snprintf(line, sizeof line, "%s", in->cfw_name);
    draw_text(fb, line, 64, 16);
    snprintf(line, sizeof line, "Copyright (C) %s, %s", in->copyright_year, in->copyright_holder);
    draw_text(fb, line, 64, 48);
    if (in->board_line[0]) draw_text(fb, in->board_line, 32, 96);

    snprintf(line, sizeof line, "%s (ver %s)", in->product, in->firmware);
    draw_text (fb, line, 32, 160);
    draw_textf(fb, 32, 224, "Main Processor    :   ", in->cpu, "");
    draw_textf(fb, 32, 256, "Memory Test       :   ", in->memory_test, "");

    draw_text (fb, "Plug and Play BIOS Extension, v1.0A", 32, 320);
    draw_textf(fb, 64, 352, "Detecting Primary Master      ... ", in->emmc, " Internal Storage");
    draw_textf(fb, 64, 384, "Detecting Primary Slave       ... ", in->sd,   " SD Card");
    draw_textf(fb, 64, 416, "Detecting Secondary Master    ... ", in->secondary_master, "");
    draw_textf(fb, 64, 448, "Detecting Secondary Slave     ... ", in->secondary_slave, "");

    {   /* optional extra lines: serial number, then the free lines from config */
        int y = 512;
        int max_y = (in->hold_enabled && in->bios_id[0]) ? BSNX_H - 72
                  : (in->hold_enabled || in->bios_id[0]) ? BSNX_H - 40
                  : BSNX_H;
        if (in->show_serial && in->serial[0] && y + 32 <= max_y) {
            draw_textf(fb, 32, y, "Serial Number     :   ", in->serial, "");
            y += 32;
        }
        for (int k = 0; k < 4; k++) {
            if (in->extra[k][0] && y + 32 <= max_y) { draw_text(fb, in->extra[k], 32, y); y += 32; }
        }
    }

    /* bottom: Hold line (at y=680 like the web tool; one row higher when the Award-style ID line is shown below it) */
    if (in->hold_enabled) {
        snprintf(line, sizeof line, "Hold _%s_ %s to enter _%s_.", in->hold_key, in->hold_timing, in->bootloader);
        draw_text(fb, line, 16, in->bios_id[0] ? BSNX_H - 72 : BSNX_H - 40);
    }
    if (in->bios_id[0]) draw_text(fb, in->bios_id, 16, BSNX_H - 40);

    apply_monitor(fb, in->monitor);
    apply_theme(fb, in);
    if (in->monitor == BSNX_MONITOR_HALLOWEEN)
        draw_art(fb, HALLOWEEN_RUNS, sizeof HALLOWEEN_RUNS / sizeof HALLOWEEN_RUNS[0], HALLOWEEN_PALETTE);
    if (in->monitor == BSNX_MONITOR_NEWYEAR) {
        draw_year(fb, in->newyear_year);
        draw_art(fb, NEWYEAR_RUNS, sizeof NEWYEAR_RUNS / sizeof NEWYEAR_RUNS[0], NEWYEAR_PALETTE);
    }
}

/* ---------- Hekate bootlogo BMP ---------- */
static void put16(uint8_t *p, uint16_t v) { p[0] = v; p[1] = v >> 8; }
static void put32(uint8_t *p, uint32_t v) { p[0] = v; p[1] = v >> 8; p[2] = v >> 16; p[3] = v >> 24; }

int bsnx_write_bootlogo_bmp(FILE *f, const uint32_t *fb) {
    enum { OW = BSNX_H, OH = BSNX_W };            /* rotated: 720 wide, 1280 tall */
    uint8_t hdr[54] = {0};
    uint32_t pix = (uint32_t)OW * OH * 4;
    hdr[0] = 'B'; hdr[1] = 'M';
    put32(hdr + 2, 54 + pix);
    memcpy(hdr + 6, "BSNX", 4);                   /* reserved bytes: marks a picture made by this app */
    put32(hdr + 10, 54);                          /* pixel data offset */
    put32(hdr + 14, 40);                          /* BITMAPINFOHEADER */
    put32(hdr + 18, OW);
    put32(hdr + 22, OH);                          /* positive = bottom-up (standard) */
    put16(hdr + 26, 1);
    put16(hdr + 28, 32);
    put32(hdr + 34, pix);
    put32(hdr + 38, 2835); put32(hdr + 42, 2835);
    if (fwrite(hdr, 1, sizeof hdr, f) != sizeof hdr) return -1;

    uint8_t row[OW * 4];
    /* 90 deg CCW: out(X,Y) = in(x = W-1-Y, y = X). File is bottom-up, so first written row is Y = OH-1. */
    for (int Y = OH - 1; Y >= 0; Y--) {
        int x = BSNX_W - 1 - Y;
        for (int X = 0; X < OW; X++) {
            uint32_t c = fb[X * BSNX_W + x];
            row[X * 4 + 0] = c;        /* B */
            row[X * 4 + 1] = c >> 8;   /* G */
            row[X * 4 + 2] = c >> 16;  /* R */
            row[X * 4 + 3] = 0xFF;     /* A */
        }
        if (fwrite(row, 1, sizeof row, f) != sizeof row) return -1;
    }
    return 0;
}
