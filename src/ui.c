#include "ui.h"
#include "font437.h"
#include <ctype.h>
#include <string.h>

#ifndef BSNX_VERSION
#define BSNX_VERSION "1.3.1"
#endif

#define BLUE   0xFF0000AAu
#define GRAY   0xFFAAAAAAu
#define YELLOW 0xFFFFFF55u
#define WHITE_ 0xFFFFFFFFu
#define RED    0xFFAA0000u
#define BLACK_ 0xFF000000u

static void rect(uint32_t *fb, int x, int y, int w, int h, uint32_t c) {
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
static void frame(uint32_t *fb, int x, int y, int w, int h) {
    rect(fb, x, y, w, 2, GRAY); rect(fb, x, y + h - 2, w, 2, GRAY);
    rect(fb, x, y, 2, h, GRAY); rect(fb, x + w - 2, y, 2, h, GRAY);
}
/* 16x32 cells, at most max characters, stops at a newline */
static void text(uint32_t *fb, int x, int y, const char *s, uint32_t c, int max) {
    if (!s || y >= BSNX_H || y + 32 <= 0) return;
    for (int n = 0; *s && *s != '\n' && n < max; s++, n++) {
        int gx = x + n * 16;
        if (gx >= BSNX_W) break;
        int fast = (gx >= 0 && y >= 0 && gx + 16 <= BSNX_W && y + 32 <= BSNX_H);
        const uint16_t *glyph = FONT437[(unsigned char)*s];
        for (int r = 0; r < 16; r++) {
            uint16_t bits = glyph[r];
            if (!bits) continue;
            if (fast) {
                uint32_t *r0 = &fb[(size_t)(y + r * 2) * BSNX_W + gx];
                uint32_t *r1 = r0 + BSNX_W;
                for (int k = 0; k < 8; k++) {
                    if (!(bits & (0x100u >> k))) continue;
                    r0[k * 2] = c; r0[k * 2 + 1] = c;
                    r1[k * 2] = c; r1[k * 2 + 1] = c;
                }
            } else {
                for (int k = 0; k < 8; k++)
                    if (bits & (0x100u >> k)) rect(fb, gx + k * 2, y + r * 2, 2, 2, c);
            }
        }
    }
}

void ui_preview_info(const bsnx_info *info, const ui_state *s, bsnx_info *out) {
    *out = *info;
    if (info->layout == BSNX_LAYOUT_AMI) return;   /* AMI layout: fixed palette, no classic themes */
    int season = HOL_NONE;
    if (s->row == UI_HALLOWEEN) season = HOL_HALLOWEEN;
    else if (s->row == UI_NEWYEAR) season = HOL_NEWYEAR;
    else if ((s->row == UI_HOLIDAYS || s->row == UI_SAVE) && info->holidays.enabled && s->year)
        season = hol_season(&info->holidays, s->month, s->day);
    if (season == HOL_HALLOWEEN) out->monitor = BSNX_MONITOR_HALLOWEEN;
    if (season == HOL_NEWYEAR)   out->monitor = BSNX_MONITOR_NEWYEAR;
    if (s->year) out->newyear_year = hol_newyear_year(s->year, s->month);
}

static const char *season_name(int season, const bsnx_info *info, char *buf, size_t n) {
    if (season == HOL_HALLOWEEN) return "HALLOWEEN";
    if (season == HOL_NEWYEAR)   return "NEW YEAR";
    int recoloured = info->monitor == BSNX_MONITOR_BLUE &&
        (info->custom_text != BSNX_BLUE_TEXT || info->custom_highlight != BSNX_BLUE_HI ||
         info->custom_background != BSNX_BLUE_BG || info->custom_logo != BSNX_BLUE_LOGO);
    snprintf(buf, n, "%s", recoloured ? "custom" : bsnx_monitor_name(info->monitor));
    for (char *p = buf; *p; p++) *p = (char)toupper((unsigned char)*p);
    return buf;
}

/* first day after today with a different picture */
static int next_change(const hol_cfg *c, int y, int *m, int *d) {
    if (*m < 1 || *m > 12) return -1;
    int now = hol_season(c, *m, *d);
    for (int i = 0; i < 366; i++) {
        int leap = (y % 4 == 0 && y % 100 != 0) || y % 400 == 0;
        int len = *m == 2 ? 28 + leap : (*m == 4 || *m == 6 || *m == 9 || *m == 11) ? 30 : 31;
        if (++*d > len) { *d = 1; if (++*m > 12) { *m = 1; y++; } }
        int season = hol_season(c, *m, *d);
        if (season != now) return season;
    }
    return -1;
}

static void bars(uint32_t *fb, const char *hints) {
    char title[64];
    snprintf(title, sizeof title, "BGH SETUP UTILITY  v%s", BSNX_VERSION);
    int tx = (BSNX_W - (int)strlen(title) * 16) / 2;
    rect(fb, 0, 0, BSNX_W, 32, GRAY);
    text(fb, tx < 0 ? 0 : tx, 0, title, BLUE, 80);
    rect(fb, 0, 672, BSNX_W, 32, GRAY);
    text(fb, 16, 672, hints, BLUE, 79);
}

static int draw_lines(uint32_t *fb, int x, int y, int max_y, const char *s, uint32_t c, int max_cols) {
    for (const char *p = s; p && *p && y <= max_y; y += 32) {
        text(fb, x, y, p, c, max_cols);
        p += strcspn(p, "\n");
        if (*p) p++;
    }
    return y;
}

static void info_page(const ui_state *s, uint32_t *fb) {
    bars(fb, "B / Y Back");
    int y = 64;
    const char *parts[2] = { s->report, s->log };
    for (int i = 0; i < 2; i++) {
        if (!parts[i] || !*parts[i]) continue;
        if (i) { text(fb, 32, y, "config.ini problems:", YELLOW, 76); y += 32; }
        y = draw_lines(fb, 32, y, 576, parts[i], WHITE_, 76);
    }
    if (s->status && *s->status) draw_lines(fb, 32, 608, 640, s->status, YELLOW, 76);
}

static int pic_same(const bsnx_info *a, const bsnx_info *b) {
    return a->layout == b->layout &&
           a->show_serial == b->show_serial &&
           a->text_color == b->text_color &&
           a->vga_logo == b->vga_logo &&
           a->monitor == b->monitor &&
           a->custom_text == b->custom_text &&
           a->custom_highlight == b->custom_highlight &&
           a->custom_background == b->custom_background &&
           a->custom_logo == b->custom_logo &&
           a->newyear_year == b->newyear_year &&
           a->side_logo == b->side_logo &&
           a->hold_enabled == b->hold_enabled &&
           !strcmp(a->cfw_name, b->cfw_name) &&
           !strcmp(a->cfw_version, b->cfw_version) &&
           !strcmp(a->copyright_holder, b->copyright_holder) &&
           !strcmp(a->copyright_year, b->copyright_year) &&
           !strcmp(a->product, b->product) &&
           !strcmp(a->firmware, b->firmware) &&
           !strcmp(a->cpu, b->cpu) &&
           !strcmp(a->cpu_speed, b->cpu_speed) &&
           !strcmp(a->cpu_count, b->cpu_count) &&
           !strcmp(a->memory_test, b->memory_test) &&
           !strcmp(a->emmc, b->emmc) &&
           !strcmp(a->sd, b->sd) &&
           !strcmp(a->secondary_master, b->secondary_master) &&
           !strcmp(a->secondary_slave, b->secondary_slave) &&
           !strcmp(a->serial, b->serial) &&
           !strcmp(a->extra[0], b->extra[0]) &&
           !strcmp(a->extra[1], b->extra[1]) &&
           !strcmp(a->extra[2], b->extra[2]) &&
           !strcmp(a->extra[3], b->extra[3]) &&
           !strcmp(a->board_line, b->board_line) &&
           !strcmp(a->bios_id, b->bios_id) &&
           !strcmp(a->hold_key, b->hold_key) &&
           !strcmp(a->hold_timing, b->hold_timing) &&
           !strcmp(a->bootloader, b->bootloader);
}

/* The boot picture at 0.45x (576x324) with its top left corner at px, py. */
static void draw_preview(uint32_t *fb, uint32_t *scratch, const bsnx_info *pic, int px, int py) {
    /* cache rendered preview so moving cursor between rows with the same preview is instant */
    static bsnx_info g_last_pic;
    static const uint32_t *g_last_scratch;
    static int g_cache_valid;
    if (!g_cache_valid || g_last_scratch != scratch || !pic_same(&g_last_pic, pic)) {
        bsnx_render(pic, scratch);
        g_last_pic = *pic;
        g_last_scratch = scratch;
        g_cache_valid = 1;
    }

    /* 0.45x nearest-neighbour downscale with precomputed source X table */
    static uint16_t sx[576];
    static int sx_init;
    if (!sx_init) {
        for (int x = 0; x < 576; x++) sx[x] = (uint16_t)(x * 20 / 9);
        sx_init = 1;
    }
    for (int y = 0; y < 324; y++) {
        const uint32_t *src_row = &scratch[(size_t)(y * 20 / 9) * BSNX_W];
        uint32_t *dst_row = &fb[(size_t)(py + y) * BSNX_W + px];
        for (int x = 0; x < 576; x++) dst_row[x] = src_row[sx[x]];
    }
}

/* ---------- input ---------- */
/* The AMI layout has no serial number and no holiday rows. */
static int row_visible(int layout, int r) {
    return layout != BSNX_LAYOUT_AMI || r == UI_LAYOUT || r == UI_STYLE || r == UI_HINT || r == UI_SAVE;
}

void ui_change(bsnx_info *info, ui_state *s, int step, int move) {
    if (move) do s->row = (s->row + UI_ROWS + move) % UI_ROWS; while (!row_visible(info->layout, s->row));
    if (!step || s->row > UI_HOLIDAYS) return;
    const int n = BSNX_MONITOR_HALLOWEEN;      /* everyday styles come before the holiday ones */
    if (s->row == UI_LAYOUT)        info->layout = info->layout == BSNX_LAYOUT_AMI ? BSNX_LAYOUT_CLASSIC : BSNX_LAYOUT_AMI;
    else if (s->row == UI_STYLE)    info->monitor = info->monitor >= n ? 0 : (info->monitor + n + step) % n;
    else if (s->row == UI_HINT)     info->hold_enabled = !info->hold_enabled;
    else if (s->row == UI_SERIAL)   info->show_serial = !info->show_serial;
    else                            info->holidays.enabled = !info->holidays.enabled;
    s->dirty = 1;
}

/* ---------- AMI layout: Aptio Setup Utility style menu ---------- */
static void centered(uint32_t *fb, int y, const char *s, uint32_t c) {
    int x = (BSNX_W - (int)strlen(s) * 16) / 2;
    text(fb, x < 0 ? 0 : x, y, s, c, 80);
}

static void ami_field(uint32_t *fb, int y, const char *label, const char *value, uint32_t c) {
    text(fb, 32, y, label, c, 18);
    text(fb, 336, y, value, c, 21);
}

/* a setting: [value], or < value > while selected, as left/right changes it */
static void ami_option(uint32_t *fb, int y, const char *label, const char *value, int selected) {
    char buf[32];
    snprintf(buf, sizeof buf, selected ? "< %s >" : "[%s]", value);
    ami_field(fb, y, label, buf, selected ? WHITE_ : BLUE);
}

static void ami_popup(uint32_t *fb, const char *question) {
    rect(fb, 320, 256, 640, 192, BLUE);
    frame(fb, 328, 264, 624, 176);
    centered(fb, 288, question, WHITE_);
    rect(fb, 432, 368, 160, 32, GRAY);
    text(fb, 448, 368, "A: Yes", BLUE, 8);
    text(fb, 720, 368, "B: No", WHITE_, 8);
}

static void ami_draw(const bsnx_info *info, const ui_state *s, uint32_t *fb, uint32_t *scratch) {
    char buf[96], theme[24];

    rect(fb, 0, 0, BSNX_W, BSNX_H, GRAY);
    rect(fb, 0, 0, BSNX_W, 64, BLUE);
    snprintf(buf, sizeof buf, "Aptio Setup Utility - Copyright (C) %.8s American Megatrends, Inc.", info->copyright_year);
    centered(fb, 0, buf, WHITE_);
    if (!s->info_page) rect(fb, 32, 32, 96, 32, GRAY);
    text(fb, 48, 32, "Main", s->info_page ? GRAY : BLUE, 4);
    rect(fb, 0, 688 - 8, BSNX_W, 40, BLUE);
    snprintf(buf, sizeof buf, "Version %s. Copyright (C) %.8s American Megatrends, Inc.", BSNX_VERSION, info->copyright_year);
    centered(fb, 684, buf, WHITE_);
    rect(fb, 8, 72, BSNX_W - 16, 2, BLUE);
    rect(fb, 8, 670, BSNX_W - 16, 2, BLUE);
    rect(fb, 8, 72, 2, 600, BLUE);
    rect(fb, BSNX_W - 10, 72, 2, 600, BLUE);

    if (s->info_page) {
        int y = 96;
        text(fb, 32, y, "System Log", BLACK_, 40); y += 48;
        if (s->report) y = draw_lines(fb, 32, y, 528, s->report, BLUE, 76);
        if (s->log && *s->log) y = draw_lines(fb, 32, y, 544, s->log, RED, 76);
        if (s->status && *s->status) draw_lines(fb, 32, 576, 608, s->status, RED, 76);
        text(fb, 32, 638, "B / Y: Back", BLUE, 40);
        return;
    }
    rect(fb, 680, 72, 2, 600, BLUE);

    const char *help = "Write config.ini and the boot\npicture.";
    if (s->row == UI_LAYOUT)     help = "Classic (Award) or AMI POST\nboot picture and menu style.";
    else if (s->row == UI_STYLE) help = "Colors of the boot picture.\nShared with the Classic layout.";
    else if (s->row == UI_HINT)  help = "Show the \"Hold ... to enter\"\nline on the boot picture.";

    text(fb, 32, 88, "Boot Settings", BLACK_, 30);
    ami_option(fb, 120, "Layout", "AMI POST", s->row == UI_LAYOUT);
    ami_option(fb, 152, "Color Theme", info->monitor < BSNX_MONITOR_HALLOWEEN
               ? season_name(HOL_NONE, info, theme, sizeof theme) : "VGA", s->row == UI_STYLE);
    ami_option(fb, 184, "Boot Hint", info->hold_enabled ? "Enabled" : "Disabled", s->row == UI_HINT);
    text(fb, 32, 232, "> Save and Apply", s->row == UI_SAVE ? WHITE_ : BLUE, 30);

    text(fb, 32, 296, "System Information", BLACK_, 30);
    ami_field(fb, 328, "Firmware Version", info->firmware, BLACK_);
    snprintf(buf, sizeof buf, "%s %s", info->cfw_name, info->cfw_version);
    ami_field(fb, 360, "CFW", buf, BLACK_);
    snprintf(buf, sizeof buf, "%s %s",
             strncmp(info->product, "Nintendo ", 9) ? info->product : info->product + 9, info->model_code);
    ami_field(fb, 392, "Platform", buf, BLACK_);
    ami_field(fb, 424, "Processor", info->cpu, BLACK_);
    snprintf(buf, sizeof buf, "%s / %s", info->cpu_speed, info->cpu_count);
    ami_field(fb, 456, "Speed / Count", buf, BLACK_);
    ami_field(fb, 488, "Total Memory", info->memory_test, BLACK_);
    ami_field(fb, 520, "Internal Storage", info->emmc, BLACK_);
    ami_field(fb, 552, "SD Card", info->sd, BLACK_);
    ami_field(fb, 584, "emuMMC", info->secondary_master, BLACK_);
    if (s->year) snprintf(buf, sizeof buf, "[%02d/%02d/%04d]", s->month, s->day, s->year);
    else snprintf(buf, sizeof buf, "[Not set]");
    ami_field(fb, 616, "System Date", buf, BLACK_);

    bsnx_info pic;
    ui_preview_info(info, s, &pic);
    draw_preview(fb, scratch, &pic, 693, 80);
    rect(fb, 680, 412, 592, 2, BLUE);
    draw_lines(fb, 704, 424, 456, help, BLUE, 35);
    rect(fb, 680, 496, 592, 2, BLUE);
    /* CP437: 0x18 0x19 = up/down arrows, 0x1B 0x1A = left/right */
    draw_lines(fb, 704, 508, 572, "\x18\x19: Select Item\nA: Save & Apply\nY: System Log", BLUE, 18);
    draw_lines(fb, 1008, 508, 572, "\x1B\x1A: Change Value\nX: Full Preview\n+: Exit", BLUE, 16);

    if (s->dirty) text(fb, 704, 632, "* changes are not saved", RED, 35);
    else if (s->status) text(fb, 704, 632, s->status, BLUE, 35);

    if (s->ask_exit)      ami_popup(fb, "Quit without saving?");
}

void ui_draw(const bsnx_info *info, const ui_state *s, uint32_t *fb, uint32_t *scratch) {
    if (info->layout == BSNX_LAYOUT_AMI) { ami_draw(info, s, fb, scratch); return; }
    rect(fb, 0, 0, BSNX_W, BSNX_H, BLUE);
    if (s->info_page) { info_page(s, fb); return; }
    bars(fb, s->ask_exit ? "Discard changes?   A Yes   B No"
                         : "UP/DOWN Select  LEFT/RIGHT Change  A Save  X Preview  Y Info  + Exit");
    frame(fb, 8, 48, 610, 576); frame(fb, 632, 48, 642, 386); frame(fb, 632, 464, 642, 160);

    static const int ROW_Y[UI_ROWS] = { 96, 176, 208, 240, 320, 352, 384, 544 };
    static const char *LABEL[UI_ROWS] = { "Layout", "Everyday style", "Boot hint", "Serial number",
                                          "Switch by date", "Halloween", "New Year", "> SAVE AND APPLY" };
    const hol_cfg *h = &info->holidays;
    char buf[64], name[24];
    text(fb, 48, 64, "LAYOUT", GRAY, 30);
    text(fb, 48, 144, "EVERY DAY", GRAY, 30);
    text(fb, 48, 288, "HOLIDAYS", GRAY, 30);
    rect(fb, 32, ROW_Y[s->row], 560, 32, RED);
    for (int r = 0; r < UI_ROWS; r++) {
        int off = !h->enabled && (r == UI_HALLOWEEN || r == UI_NEWYEAR);
        text(fb, 48, ROW_Y[r], LABEL[r], r == s->row ? WHITE_ : off ? GRAY : YELLOW, 30);
        if (r == UI_SAVE) continue;
        if (r == UI_LAYOUT)        snprintf(buf, sizeof buf, "< CLASSIC >");
        else if (r == UI_STYLE)    snprintf(buf, sizeof buf, "< %s >", season_name(HOL_NONE, info, name, sizeof name));
        else if (r == UI_HINT)     snprintf(buf, sizeof buf, "< %s >", info->hold_enabled ? "ON" : "OFF");
        else if (r == UI_SERIAL)   snprintf(buf, sizeof buf, "< %s >", info->show_serial ? "ON" : "OFF");
        else if (r == UI_HOLIDAYS) snprintf(buf, sizeof buf, "< %s >", h->enabled ? "ON" : "OFF");
        else {
            int a = r == UI_HALLOWEEN ? h->hw_from : h->ny_from, b = r == UI_HALLOWEEN ? h->hw_to : h->ny_to;
            snprintf(buf, sizeof buf, "%02d/%02d - %02d/%02d", a / 100, a % 100, b / 100, b % 100);
        }
        text(fb, 336, ROW_Y[r], buf, off ? GRAY : WHITE_, 16);
    }

    bsnx_info pic;
    ui_preview_info(info, s, &pic);

    draw_preview(fb, scratch, &pic, 664, 64);

    int season = pic.monitor == BSNX_MONITOR_HALLOWEEN ? HOL_HALLOWEEN
               : pic.monitor == BSNX_MONITOR_NEWYEAR ? HOL_NEWYEAR : HOL_NONE;
    snprintf(buf, sizeof buf, "PREVIEW: %s", season_name(season, &pic, name, sizeof name));
    text(fb, 672, 396, buf, YELLOW, 36);

    if (!s->year) text(fb, 672, 480, "Today      : clock not set", WHITE_, 36);
    else {
        int today = h->enabled ? hol_season(h, s->month, s->day) : HOL_NONE;
        snprintf(buf, sizeof buf, "Today %02d/%02d : %s", s->month, s->day, season_name(today, info, name, sizeof name));
        text(fb, 672, 480, buf, WHITE_, 36);
        int m = s->month, d = s->day, next = h->enabled ? next_change(h, s->year, &m, &d) : -1;
        if (next >= 0) {
            snprintf(buf, sizeof buf, "Next  %02d/%02d : %s", m, d, season_name(next, info, name, sizeof name));
            text(fb, 672, 512, buf, WHITE_, 36);
        }
    }
    snprintf(buf, sizeof buf, "Module      : %s", s->module ? s->module : "unknown");
    text(fb, 672, 544, buf, WHITE_, 36);
    if (s->dirty) text(fb, 672, 584, "* changes are not saved", YELLOW, 36);
    else if (s->status) text(fb, 672, 584, s->status, YELLOW, 36);
}
