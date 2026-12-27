#include "render.h"
#include "font437.h"
#include "sprites.h"
#include "holiday_art.h"
#include "ami_logo.h"
#include <stdlib.h>
#include <string.h>

#define VGA_LIGHT_GRAY 0xFFAAAAAAu   /* text attribute 07h on a real VGA card */
#define VGA_LIGHT_RED  0xFFFF5555u   /* VGA 0Ch light red (AMI logo triangle) */
#define WHITE          0xFFFFFFFFu
#define BLACK          0xFF000000u

typedef struct {
    uint32_t base;
    int vga_logo;
    int cut_x, cut_y;                /* cut_x != 0: text at y >= cut_y stops before column cut_x */
} render_ctx;

/* ---------- little helpers ---------- */
static void sset(char *dst, size_t n, const char *src) {
    if (!dst || !n) return;
    strncpy(dst, src, n - 1);
    dst[n - 1] = 0;
}

void bsnx_info_defaults(bsnx_info *i) {
    memset(i, 0, sizeof *i);
    bsnx_apply_cfw_preset(i, "atmosphere");
    i->layout = BSNX_LAYOUT_CLASSIC;
    sset(i->copyright_year, sizeof i->copyright_year, "2018");
    sset(i->product,     sizeof i->product,     "Nintendo Switch");
    sset(i->cpu,         sizeof i->cpu,         "Nvidia Tegra X1 SoC");
    sset(i->secondary_master, sizeof i->secondary_master, "None");
    sset(i->secondary_slave,  sizeof i->secondary_slave,  "None");
    sset(i->firmware,    sizeof i->firmware,    "8.0.1");
    sset(i->cpu_speed,   sizeof i->cpu_speed,   "1.02GHz");
    i->cpu_mhz = 1020;
    sset(i->cpu_count,   sizeof i->cpu_count,   "4");
    sset(i->memory_test, sizeof i->memory_test, "65920K OK");
    sset(i->emmc,        sizeof i->emmc,        "32G");
    sset(i->sd,          sizeof i->sd,          "128G");
    i->side_logo    = BSNX_LOGO_ENERGY_STAR;
    i->hold_enabled = 1;
    sset(i->hold_key,    sizeof i->hold_key,    "VOL DOWN");
    sset(i->hold_timing, sizeof i->hold_timing, "on boot");
    sset(i->bootloader,  sizeof i->bootloader,  "Hekate");
    i->text_color = VGA_LIGHT_GRAY;
    i->custom_text       = BSNX_BLUE_TEXT;
    i->custom_highlight  = BSNX_BLUE_HI;
    i->custom_background = BSNX_BLUE_BG;
    i->custom_logo       = BSNX_BLUE_LOGO;
    i->vga_logo = 1;
    hol_defaults(&i->holidays);
}

void bsnx_compose_lines(bsnx_info *i) {
    int mm, dd, yy;
    if (!i->newyear_year && sscanf(i->build_date, "%d/%d/%d", &mm, &dd, &yy) == 3 && mm >= 1 && mm <= 12)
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
                int w = snprintf(i->bios_id + n, sizeof i->bios_id - n, "%s%s", n ? "-" : "", parts[k]);
                if (w < 0) break;
                n += (size_t)w;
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

static const char *const LAYOUTS[BSNX_LAYOUT_COUNT] = { "classic", "ami" };

int bsnx_layout_from_name(const char *n) {
    for (int i = 0; i < BSNX_LAYOUT_COUNT; i++)
        if (!strcmp(n, LAYOUTS[i])) return i;
    return -1;
}
const char *bsnx_layout_name(int l) { return LAYOUTS[l >= 0 && l < BSNX_LAYOUT_COUNT ? l : 0]; }

static const char *const MONITORS[BSNX_MONITOR_COUNT] = {
    "vga", "vga_mono", "green", "amber", "inverse", "blue", "halloween", "newyear" };

int bsnx_monitor_from_name(const char *n) {
    for (int i = 0; i < BSNX_MONITOR_COUNT; i++)
        if (!strcmp(n, MONITORS[i])) return i;
    if (!strcmp(n, "custom")) return BSNX_MONITOR_BLUE;   /* name used up to 1.2.1 */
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
        if (c == BLACK) continue;                     /* most of the screen, stays black */
        uint32_t y = (30u * ((c >> 16) & 255u) + 59u * ((c >> 8) & 255u) + 11u * (c & 255u) + 50u) / 100u;
        uint32_t r = (y * t[0] + 127u) / 255u;
        uint32_t g = (y * t[1] + 127u) / 255u;
        uint32_t b = (y * t[2] + 127u) / 255u;
        fb[i] = 0xFF000000u | (r << 16) | (g << 8) | b;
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
    int x0 = x < 0 ? 0 : x;
    int y0 = y < 0 ? 0 : y;
    int x1 = x + w > BSNX_W ? BSNX_W : x + w;
    int y1 = y + h > BSNX_H ? BSNX_H : y + h;
    if (x0 >= x1 || y0 >= y1) return;
    int rw = x1 - x0;
    for (int j = y0; j < y1; j++) {
        uint32_t *row = &fb[(size_t)j * BSNX_W + x0];
        for (int i = 0; i < rw; i++) row[i] = c;
    }
}

/* ctx.drawImage(sheet, sx,sy,sw,sh, dx,dy,dw,dh) with imageSmoothingEnabled=false:
 * nearest neighbour, sampling at the centre of each destination pixel. When that centre lands exactly
 * on a source pixel border, Chromium (float maths) picks the lower pixel - hence (num-1)/den, not num/den. */
static void draw_sprite(const render_ctx *ctx, uint32_t *fb, int sx, int sy, int sw, int sh, int dx, int dy, int dw, int dh) {
    int i0 = dx < 0 ? -dx : 0;
    int j0 = dy < 0 ? -dy : 0;
    int i1 = dx + dw > BSNX_W ? BSNX_W - dx : dw;
    int j1 = dy + dh > BSNX_H ? BSNX_H - dy : dh;
    if (i0 >= i1 || j0 >= j1 || dw <= 0 || dh <= 0) return;

    uint16_t scol[320];                        /* source column of every destination column */
    if (dw > (int)(sizeof scol / sizeof scol[0])) return;
    for (int i = i0; i < i1; i++) scol[i] = (uint16_t)(sx + (int)(((2L * i + 1) * sw - 1) / (2L * dw)));

    for (int j = j0; j < j1; j++) {
        int srow = sy + (int)(((2L * j + 1) * sh - 1) / (2L * dh));
        const uint8_t *src_row = &SPRITES_RGBA[(size_t)srow * SPRITES_W * 4];
        uint32_t *dst_row = &fb[(size_t)(dy + j) * BSNX_W + dx];
        for (int i = i0; i < i1; i++) {
            const uint8_t *p = &src_row[(size_t)scol[i] * 4];
            uint32_t r = p[0], g = p[1], b = p[2];     /* the sheet is fully opaque */
            if (ctx->vga_logo) {   /* the logos use pure 8-bit primaries; a VGA text-mode screen only has the bright 16-colour versions */
                if      (r == 0x00 && g == 0x00 && b == 0xFF) { r = 0x55; g = 0x55; b = 0xFF; }   /* bright blue   (09h) */
                else if (r == 0xFF && g == 0xFF && b == 0x00) { r = 0xFF; g = 0xFF; b = 0x55; }   /* bright yellow (0Eh) */
                else if (r == 0x00 && g == 0xFF && b == 0x00) { r = 0x55; g = 0xFF; b = 0x55; }   /* bright green  (0Ah) */
            }
            dst_row[i] = 0xFF000000u | (r << 16) | (g << 8) | b;
        }
    }
}

static void draw_energy_star(const render_ctx *ctx, uint32_t *fb) {
    draw_sprite(ctx, fb, 0, 0, 133, 84, 966, 16, 266, 168);
    fill_rect(fb, 1040, 36, 50, 60, BLACK);                /* hide the blue man inside the logo */
}

/* One glyph at 32px = every font pixel becomes 2x2. Glyph box is 9x16 font pixels -> 18x32 px, top-aligned at y. */
static void draw_glyph(uint32_t *fb, int x, int y, unsigned char ch, uint32_t color) {
    if (x >= BSNX_W || y >= BSNX_H || x + 18 <= 0 || y + 32 <= 0) return;
    int fast = (x >= 0 && y >= 0 && x + 18 <= BSNX_W && y + 32 <= BSNX_H);
    for (int row = 0; row < 16; row++) {
        uint16_t bits = FONT437[ch][row];
        if (!bits) continue;
        if (fast) {
            uint32_t *r0 = &fb[(size_t)(y + row * 2) * BSNX_W + x];
            uint32_t *r1 = r0 + BSNX_W;
            for (int col = 0; col < 9; col++) {
                if (!(bits & (0x100u >> col))) continue;
                r0[col * 2] = color; r0[col * 2 + 1] = color;
                r1[col * 2] = color; r1[col * 2 + 1] = color;
            }
        } else {
            for (int col = 0; col < 9; col++) {
                if (!(bits & (0x100u >> col))) continue;
                fill_rect(fb, x + col * 2, y + row * 2, 2, 2, color);
            }
        }
    }
}

/* Mirror of drawText() in core.js: 16 px per character, '_' flips white<->base colour and takes no space. */
static void draw_text(const render_ctx *ctx, uint32_t *fb, const char *text, int x, int y) {
    uint32_t base = ctx->base, cur = ctx->base;
    int pos = 0;
    for (const unsigned char *p = (const unsigned char *)text; *p; p++) {
        if (*p == '_') { cur = (cur == WHITE) ? base : WHITE; continue; }
        if (ctx->cut_x && y >= ctx->cut_y && x + pos * 16 + 18 > ctx->cut_x) break;
        if (x + pos * 16 >= BSNX_W) break;
        draw_glyph(fb, x + pos * 16, y, *p, cur);
        pos++;
    }
}

static void draw_textf(const render_ctx *ctx, uint32_t *fb, int x, int y, const char *a, const char *b, const char *c) {
    char line[160];
    snprintf(line, sizeof line, "%s%s%s", a, b, c);
    draw_text(ctx, fb, line, x, y);
}

/* ---------- colour themes and holiday pictures ---------- */
/* repaint the finished VGA picture: background, text, highlights, logos */
static void apply_theme(uint32_t *fb, const bsnx_info *in, uint32_t normal) {   /* normal = text colour drawn */
    uint32_t bg = BLACK, text, hi, logo;
    switch (in->monitor) {
        case BSNX_MONITOR_INVERSE:   bg = VGA_LIGHT_GRAY; text = BLACK; hi = WHITE; logo = BLACK; break;
        case BSNX_MONITOR_HALLOWEEN: text = 0xFFAA5500u; hi = 0xFFFFFF55u; logo = 0xFFFF55FFu; break;
        case BSNX_MONITOR_NEWYEAR:   text = 0xFF00AAAAu; hi = WHITE;       logo = 0xFFFF5555u; break;
        case BSNX_MONITOR_BLUE:    bg = in->custom_background; text = in->custom_text;
                                     hi = in->custom_highlight;  logo = in->custom_logo; break;
        default: return;
    }
    for (int i = 0; i < BSNX_W * BSNX_H; i++) {
        uint32_t c = fb[i];
        fb[i] = c == BLACK ? bg : c == normal ? text : c == WHITE ? hi : logo;
    }
}

/* art is painted on empty background only, so it never covers the text */
static void draw_art(uint32_t *fb, const holiday_run *runs, size_t n, const uint32_t *palette) {
    for (size_t k = 0; k < n; k++) {
        if (runs[k].y >= BSNX_H || runs[k].x >= BSNX_W) continue;
        int len = runs[k].len;
        if (runs[k].x + len > BSNX_W) len = BSNX_W - runs[k].x;
        uint32_t *d = &fb[(size_t)runs[k].y * BSNX_W + runs[k].x];
        uint32_t col = palette[runs[k].color];
        for (int i = 0; i < len; i++)
            if (d[i] == BLACK) d[i] = col;
    }
}

/* big 5x7 digits, 10 px per cell, four of them at (960, 270) */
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
                    fill_rect(fb, 960 + 65 * k + 10 * c, 270 + 10 * r, 10, 10, 0xFFFFFF55u);
}

void bsnx_ami_memory(const bsnx_info *in, char *out, size_t n) {
    char *end;
    unsigned long kb = strtoul(in->memory_test, &end, 10);
    if (!in->memory_set && end != in->memory_test && !strcmp(end, "K OK") && kb && kb % 1024 == 0)
        snprintf(out, n, "%luMB OK", kb / 1024);
    else
        snprintf(out, n, "%s", in->memory_test);
}

/* ---------- AMI POST-style layout ---------- */
/* The second layout: official AMI logo and POST lines in FONT437. It takes the colour theme
 * (monitor) and an optional Energy Star logo, but no holiday pictures, serial number or free lines. */
static void draw_ami_logo(uint32_t *fb, int x, int y, uint32_t triangle, uint32_t wordmark) {
    for (int row = 0; row < AMI_LOGO_H; row++) {
        for (uint16_t k = AMI_LOGO_ROW[row]; k < AMI_LOGO_ROW[row + 1]; k++) {
            uint32_t v = AMI_LOGO_RUNS[k];
            int len = (int)((v >> 9) & 0x1FFu);
            fill_rect(fb, x + (int)(v & 0x1FFu), y + row, len, 1, (v & (1u << 18)) ? triangle : wordmark);
        }
    }
}

static void render_ami(const bsnx_info *in, uint32_t *fb) {
    render_ctx ctx = { .base = VGA_LIGHT_GRAY, .vga_logo = in->vga_logo };
    char line[200];
    const int X = 24;

    draw_ami_logo(fb, X, 16, VGA_LIGHT_RED, WHITE);
    if (in->ami_energystar) {
        draw_energy_star(&ctx, fb);
        ctx.cut_x = 960;                       /* the two lines beside the logo stop before it */
    }

    /* the order of an AMIBIOS POST: core banner, board + ACPI revision, CPU */
    snprintf(line, sizeof line, "AMIBIOS(C)%s American Megatrends, Inc.", in->copyright_year);
    draw_text(&ctx, fb, line, X, 136);

    if (in->board_line_set) snprintf(line, sizeof line, "%s", in->board_line);
    else if (in->model_code[0]) snprintf(line, sizeof line, "Nintendo %s ACPI BIOS Revision %s", in->model_code, in->firmware);
    else snprintf(line, sizeof line, "%s ACPI BIOS Revision %s", in->product, in->firmware);
    if (line[0]) draw_text(&ctx, fb, line, X, 168);
    ctx.cut_x = 0;

    snprintf(line, sizeof line, "CPU : %s", in->cpu);
    draw_text(&ctx, fb, line, X, 200);
    snprintf(line, sizeof line, " Speed : %s Count : %s", in->cpu_speed, in->cpu_count);
    draw_text(&ctx, fb, line, X, 232);

    if (in->hold_enabled) {
        snprintf(line, sizeof line, "Hold _%s_ %s to enter _%s_.", in->hold_key, in->hold_timing, in->bootloader);
        draw_text(&ctx, fb, line, X, 280);
    }

    /* the CFW signs on like an add-on ROM */
    snprintf(line, sizeof line, "%s%s%s Copyright (C) %s, %s", in->cfw_name, in->cfw_version[0] ? " " : "",
             in->cfw_version, in->copyright_year, in->copyright_holder);
    draw_text(&ctx, fb, line, X, 328);

    draw_text(&ctx, fb, "Checking NVRAM..", X, 376);
    draw_text(&ctx, fb, "Initializing USB Controllers .. Done.", X, 408);
    bsnx_ami_memory(in, line, sizeof line);
    draw_text(&ctx, fb, line, X, 440);

    snprintf(line, sizeof line, "Auto-Detecting Primary Master   .. %s Internal Storage", in->emmc);
    draw_text(&ctx, fb, line, X, 488);
    snprintf(line, sizeof line, "Auto-Detecting Primary Slave    .. %s SD Card", in->sd);
    draw_text(&ctx, fb, line, X, 520);
    snprintf(line, sizeof line, "Auto-Detecting Secondary Master .. %s", in->secondary_master);
    draw_text(&ctx, fb, line, X, 552);
    snprintf(line, sizeof line, "Auto-Detecting Secondary Slave  .. %s", in->secondary_slave);
    draw_text(&ctx, fb, line, X, 584);

    if (in->bios_id[0]) draw_text(&ctx, fb, in->bios_id, X, 648);

    apply_monitor(fb, in->monitor);
    if (in->monitor == BSNX_MONITOR_INVERSE || in->monitor == BSNX_MONITOR_BLUE) {
        apply_theme(fb, in, VGA_LIGHT_GRAY);
        /* one colour for the whole logo, like the classic side logos */
        uint32_t c = in->monitor == BSNX_MONITOR_BLUE ? in->custom_logo : BLACK;
        draw_ami_logo(fb, X, 16, c, c);
    }
}

/* ---------- the screen ---------- */
/* The POST text of an Award Modular BIOS 4.51PG. */
static void render_award_lines(const render_ctx *ctx, const bsnx_info *in, uint32_t *fb) {
    char line[200], cpu[48];
    /* cut_x is set for the holiday pictures: they take the logo's place, and the garland needs the room */
    draw_text(ctx, fb, ctx->cut_x ? "Award Modular BIOS v4.51PG" : "Award Modular BIOS v4.51PG, An Energy Star Ally", 64, 16);
    draw_text(ctx, fb, "Copyright (C) 1984-98, Award Software, Inc.", 64, 48);
    if (in->board_line[0]) draw_text(ctx, fb, in->board_line, 32, 96);
    snprintf(line, sizeof line, "%s (ver %s)", in->product, in->firmware);
    draw_text(ctx, fb, line, 32, 128);

    /* "PENTIUM-S CPU at 133MHz"; a cpu text from config.ini that has its own " at " stays as is */
    snprintf(cpu, sizeof cpu, "%s", in->cpu);
    size_t n = strlen(cpu);
    if (n > 4 && !strcmp(cpu + n - 4, " SoC")) cpu[n - 4] = 0;
    if (strstr(in->cpu, " at ")) snprintf(line, sizeof line, "%s", in->cpu);
    else snprintf(line, sizeof line, "%s CPU at %uMHz", cpu, in->cpu_mhz);
    draw_text(ctx, fb, line, 32, 192);
    draw_textf(ctx, fb, 32, 224, "Memory Test :  ", in->memory_test, "");

    draw_text(ctx, fb, "Award Plug and Play BIOS Extension v1.0A", 32, 288);
    snprintf(line, sizeof line, "%s%s%s Copyright (C) %s, %s", in->cfw_name, in->cfw_version[0] ? " " : "",
             in->cfw_version, in->copyright_year, in->copyright_holder);
    draw_text(ctx, fb, line, 32, 320);
    draw_textf(ctx, fb, 64, 352, "Detecting IDE Primary Master      ... ", in->emmc, " Internal Storage");
    draw_textf(ctx, fb, 64, 384, "Detecting IDE Primary Slave       ... ", in->sd,   " SD Card");
    draw_textf(ctx, fb, 64, 416, "Detecting IDE Secondary Master    ... ", in->secondary_master, "");
    draw_textf(ctx, fb, 64, 448, "Detecting IDE Secondary Slave     ... ", in->secondary_slave, "");
}

/* The lines of the bootscreennx web page, so test/compare.py can still check the renderer against it. */
static void render_web_lines(const render_ctx *ctx, const bsnx_info *in, uint32_t *fb) {
    char line[200];
    snprintf(line, sizeof line, "%s%s%s", in->cfw_name, in->cfw_version[0] ? " " : "", in->cfw_version);
    draw_text(ctx, fb, line, 64, 16);
    snprintf(line, sizeof line, "Copyright (C) %s, %s", in->copyright_year, in->copyright_holder);
    draw_text(ctx, fb, line, 64, 48);
    if (in->board_line[0]) draw_text(ctx, fb, in->board_line, 32, 96);
    snprintf(line, sizeof line, "%s (ver %s)", in->product, in->firmware);
    draw_text(ctx, fb, line, 32, 160);
    draw_textf(ctx, fb, 32, 224, "Main Processor    :   ", in->cpu, "");
    draw_textf(ctx, fb, 32, 256, "Memory Test       :   ", in->memory_test, "");
    draw_text(ctx, fb, "Plug and Play BIOS Extension, v1.0A", 32, 320);
    draw_textf(ctx, fb, 64, 352, "Detecting Primary Master      ... ", in->emmc, " Internal Storage");
    draw_textf(ctx, fb, 64, 384, "Detecting Primary Slave       ... ", in->sd,   " SD Card");
    draw_textf(ctx, fb, 64, 416, "Detecting Secondary Master    ... ", in->secondary_master, "");
    draw_textf(ctx, fb, 64, 448, "Detecting Secondary Slave     ... ", in->secondary_slave, "");
}

void bsnx_render(const bsnx_info *in, uint32_t *fb) {
    char line[200];
    int holiday = in->monitor == BSNX_MONITOR_HALLOWEEN || in->monitor == BSNX_MONITOR_NEWYEAR;
    render_ctx ctx = {
        .base = in->text_color ? in->text_color : VGA_LIGHT_GRAY,
        .vga_logo = in->vga_logo,
        .cut_x = holiday ? BSNX_ART_X : 0,
        .cut_y = 496,                          /* where the holiday art reaches under the text */
    };

    fill_rect(fb, 0, 0, BSNX_W, BSNX_H, BLACK);
    if (in->layout == BSNX_LAYOUT_AMI) { render_ami(in, fb); return; }

    draw_sprite(&ctx, fb, 40, 10, 21, 29, 8, 16, 42, 58);          /* little blue man */
    switch (holiday ? BSNX_LOGO_NONE : in->side_logo) {   /* the holiday picture takes the logo's place */
        case BSNX_LOGO_ENERGY_STAR:
            draw_energy_star(&ctx, fb);
            break;
        case BSNX_LOGO_ENERGY_STAR_ATMOSPHERE:
            draw_sprite(&ctx, fb, 0, 84, 133, 84, 966, 16, 266, 168);
            break;
        case BSNX_LOGO_ATMOSPHERE:
            draw_sprite(&ctx, fb, 30, 168, 101, 84, 1100, 16, 151, 134);
            break;
        default: break;
    }

    if (in->web_text) render_web_lines(&ctx, in, fb);
    else              render_award_lines(&ctx, in, fb);

    {   /* optional extra lines: serial number, then the free lines from config */
        int y = 512;
        int max_y = (in->hold_enabled && in->bios_id[0]) ? BSNX_H - 72
                  : (in->hold_enabled || in->bios_id[0]) ? BSNX_H - 40
                  : BSNX_H;
        if (in->show_serial && in->serial[0] && y + 32 <= max_y) {
            draw_textf(&ctx, fb, 32, y, "Serial Number     :   ", in->serial, "");
            y += 32;
        }
        for (int k = 0; k < 4; k++) {
            if (in->extra[k][0] && y + 32 <= max_y) { draw_text(&ctx, fb, in->extra[k], 32, y); y += 32; }
        }
    }

    /* bottom: Hold line (at y=680 like the web tool; one row higher when the Award-style ID line is shown below it) */
    if (in->hold_enabled) {
        snprintf(line, sizeof line, "Hold _%s_ %s to enter _%s_.", in->hold_key, in->hold_timing, in->bootloader);
        draw_text(&ctx, fb, line, 16, in->bios_id[0] ? BSNX_H - 72 : BSNX_H - 40);
    }
    if (in->bios_id[0]) draw_text(&ctx, fb, in->bios_id, 16, BSNX_H - 40);

    apply_monitor(fb, in->monitor);
    apply_theme(fb, in, ctx.base);
    if (in->monitor == BSNX_MONITOR_HALLOWEEN)
        draw_art(fb, HALLOWEEN_RUNS, sizeof HALLOWEEN_RUNS / sizeof HALLOWEEN_RUNS[0], HALLOWEEN_PALETTE);
    if (in->monitor == BSNX_MONITOR_NEWYEAR) {
        draw_year(fb, in->newyear_year);
        draw_art(fb, NEWYEAR_RUNS, sizeof NEWYEAR_RUNS / sizeof NEWYEAR_RUNS[0], NEWYEAR_PALETTE);
    }
}

/* ---------- Hekate bootlogo BMP ---------- */
static void put16(uint8_t *p, uint16_t v) { p[0] = (uint8_t)v; p[1] = (uint8_t)(v >> 8); }
static void put32(uint8_t *p, uint32_t v) {
    p[0] = (uint8_t)v; p[1] = (uint8_t)(v >> 8);
    p[2] = (uint8_t)(v >> 16); p[3] = (uint8_t)(v >> 24);
}

/* Produces the file piece by piece; a non-zero result from sink stops it. */
static int bmp_emit(const uint32_t *fb, int (*sink)(FILE *, const uint8_t *, size_t), FILE *f) {
    enum { OW = BSNX_H, OH = BSNX_W, STRIP = 16 };  /* rotated: 720 wide, 1280 tall; 16-row cache strip */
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
    if (sink(f, hdr, sizeof hdr)) return -1;

    uint8_t row_fallback[OW * 4];
    uint8_t *strip = (uint8_t *)malloc((size_t)STRIP * OW * 4);
    uint8_t *buf = strip ? strip : row_fallback;
    int max_rows = strip ? STRIP : 1;
    int rc = 0;

    /* 90 deg CCW: out(X,Y) = in(x = W-1-Y, y = X). File is bottom-up, so first written row is Y = OH-1.
     * Reading `rows` consecutive horizontal pixels from each source row hits one 64-byte cache line
     * instead of suffering a 5120-byte stride cache miss on every pixel. */
    for (int Y = OH - 1; Y >= 0; Y -= max_rows) {
        int rows = (Y + 1 < max_rows) ? (Y + 1) : max_rows;
        int x0 = BSNX_W - 1 - Y;                  /* leftmost source column for this strip */
        for (int X = 0; X < OW; X++) {
            const uint32_t *src = &fb[(size_t)X * BSNX_W + x0];
            for (int r = 0; r < rows; r++) {
                uint32_t c = src[r];              /* x = x0 + r corresponds to Y - r */
                uint8_t *dst = buf + ((size_t)r * OW + X) * 4;
                dst[0] = (uint8_t)c;              /* B */
                dst[1] = (uint8_t)(c >> 8);       /* G */
                dst[2] = (uint8_t)(c >> 16);      /* R */
                dst[3] = 0xFF;                    /* A */
            }
        }
        size_t bytes = (size_t)rows * OW * 4;
        if (sink(f, buf, bytes)) { rc = -1; break; }
    }
    free(strip);
    return rc;
}

static int sink_write(FILE *f, const uint8_t *p, size_t n) { return fwrite(p, 1, n, f) != n; }

static int sink_compare(FILE *f, const uint8_t *p, size_t n) {
    uint8_t have[4096];
    while (n) {
        size_t c = n < sizeof have ? n : sizeof have;
        if (fread(have, 1, c, f) != c || memcmp(have, p, c)) return 1;
        p += c;
        n -= c;
    }
    return 0;
}

int bsnx_write_bootlogo_bmp(FILE *f, const uint32_t *fb) {
    return f && fb ? bmp_emit(fb, sink_write, f) : -1;
}

int bsnx_bootlogo_matches(const char *path, const uint32_t *fb) {
    FILE *f = path && fb ? fopen(path, "rb") : NULL;
    if (!f) return 0;
    setvbuf(f, NULL, _IOFBF, 64 * 1024);
    int same = !bmp_emit(fb, sink_compare, f) && fgetc(f) == EOF;
    fclose(f);
    return same;
}
