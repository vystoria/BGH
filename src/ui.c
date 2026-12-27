#include "ui.h"
#include "font437.h"
#include <ctype.h>
#include <string.h>

#define BLUE   0xFF0000AAu
#define GRAY   0xFFAAAAAAu
#define YELLOW 0xFFFFFF55u
#define WHITE_ 0xFFFFFFFFu
#define RED    0xFFAA0000u
#define BLACK_ 0xFF000000u
#define DIM    0xFF555555u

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
    if (info->layout == BSNX_LAYOUT_AMI) return;   /* AMI layout: no holiday pictures */
    if (info->holidays.enabled && out->monitor >= BSNX_MONITOR_HALLOWEEN) out->monitor = BSNX_MONITOR_VGA;
    int season = HOL_NONE;
    if ((s->row == UI_HOLIDAYS || s->row == UI_SAVE) && info->holidays.enabled && s->year)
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
    char title[80];
    snprintf(title, sizeof title, "CMOS Setup Utility - Copyright (C) 1984-1998 Award Software");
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

/* Console report, config.ini problems and the last result, from row y down. */
static void log_text(const ui_state *s, uint32_t *fb, int y, uint32_t body, uint32_t warn) {
    if (s->report) y = draw_lines(fb, 32, y, 544, s->report, body, 76);
    if (s->log && *s->log) {
        y = draw_lines(fb, 32, y, 544, "config.ini problems:", warn, 76);
        draw_lines(fb, 32, y, 544, s->log, warn, 76);
    }
    if (s->status && *s->status) draw_lines(fb, 32, 576, 608, s->status, warn, 76);
}

/* The boot picture at 0.45x (576x324) with its top left corner at px, py. */
static void draw_preview(uint32_t *fb, uint32_t *scratch, const bsnx_info *pic, int px, int py) {
    bsnx_render(pic, scratch);      /* redraws only follow a button press, no cache needed */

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

/* ---------- hekate boot delay ---------- */
static void delay_value(const ui_state *s, char *buf, size_t n) {
    if (s->hk.state == BSNX_HK_OK) snprintf(buf, n, "< %d sec >", s->delay);
    else snprintf(buf, n, "N/A");
}

/* two lines of 35 characters at most; the classic menu joins them into one */
static const char *delay_help(const ui_state *s) {
    if (s->hk.state == BSNX_HK_NO_FILE)   return "hekate_ipl.ini was not found in\nsd:/bootloader/.";
    if (s->hk.state == BSNX_HK_NO_CONFIG) return "hekate_ipl.ini has no [config]\nsection.";
    if (s->hk.state != BSNX_HK_OK)        return "hekate_ipl.ini cannot be read.";
    if (!s->hk.autoboot)          return "Auto Boot is off in hekate, so the\ndelay does nothing yet.";
    if (s->delay == 0)            return "No boot logo. Hold VOL- from power\non to open the hekate menu.";
    if (s->delay < BSNX_DELAY_MIN) return "Too short to see the logo and react.\nPick 3 sec or more.";
    if (s->hk.autoboot_list)      return "A bootwait= line in bootloader/ini\nwould override this delay.";
    if (!s->installed && s->delay != s->hk.delay) {
        static char buf[96];
        snprintf(buf, sizeof buf, "Install will set %d sec.\nhekate has %d sec now.", s->delay, s->hk.delay);
        return buf;
    }
    return "hekate waits this long on boot.\nVOL- meanwhile opens its menu.";
}

/* ---------- input ---------- */
/* AMI has no serial number and no holiday rows, classic has no AMI Energy Star row. */
static int row_visible(const ui_state *s, int layout, int r) {
    if (r == UI_RESTORE && s->no_restore) return 0;
    if (layout != BSNX_LAYOUT_AMI) return r != UI_ESTAR;
    return r == UI_LAYOUT || r == UI_STYLE || r == UI_HINT || r == UI_ESTAR || r >= UI_DELAY;
}

void ui_change(bsnx_info *info, ui_state *s, int step, int move) {
    if (move) do s->row = (s->row + UI_ROWS + move) % UI_ROWS; while (!row_visible(s, info->layout, s->row));
    if (!step) return;
    if (s->row == UI_DELAY) {
        if (s->hk.state != BSNX_HK_OK) return;
        /* a new install offers 3..6 only: less would hide the logo */
        s->delay = bsnx_delay_step(s->delay, s->installed ? s->hk.delay : BSNX_DELAY_MIN, step);
        s->dirty = 1;
        return;
    }
    if (s->row > UI_HOLIDAYS) return;
    const int n = BSNX_MONITOR_HALLOWEEN;      /* everyday styles come before the holiday ones */
    if (s->row == UI_LAYOUT)        info->layout = info->layout == BSNX_LAYOUT_AMI ? BSNX_LAYOUT_CLASSIC : BSNX_LAYOUT_AMI;
    else if (s->row == UI_STYLE)    info->monitor = info->monitor >= n ? 0 : (info->monitor + n + step) % n;
    else if (s->row == UI_HINT)     info->hold_enabled = !info->hold_enabled;
    else if (s->row == UI_ESTAR)    info->ami_energystar = !info->ami_energystar;
    else if (s->row == UI_SERIAL)   info->show_serial = !info->show_serial;
    else                            info->holidays.enabled = !info->holidays.enabled;
    s->dirty = 1;
}

int ui_press_a(bsnx_info *info, ui_state *s) {
    if (s->row == UI_SAVE)    return UI_ACT_SAVE;
    if (s->row == UI_RESTORE) return UI_ACT_RESTORE;
    if (s->row == UI_UPDATE)  return UI_ACT_UPDATE;
    ui_change(info, s, 1, 0);        /* nothing is written until SAVE */
    return UI_ACT_NONE;
}

void ui_draw_full(const bsnx_info *info, const ui_state *s, uint32_t *fb) {
    bsnx_info pic;
    ui_preview_info(info, s, &pic);
    int classic = info->layout != BSNX_LAYOUT_AMI;
    if (classic && s->full_view) {
        pic.monitor = s->full_view == 1 ? BSNX_MONITOR_HALLOWEEN : BSNX_MONITOR_NEWYEAR;
        if (s->year) pic.newyear_year = hol_newyear_year(s->year, s->month);
    }
    bsnx_render(&pic, fb);
    const char *hint = classic ? "\x1B\x1A: Holidays  B: Back" : "B: Back";
    int w = (int)strlen(hint) * 16 + 16;
    rect(fb, BSNX_W - 16 - w, BSNX_H - 40, w, 32, GRAY);
    text(fb, BSNX_W - 8 - w, BSNX_H - 40, hint, BLACK_, 30);
}

static void centered(uint32_t *fb, int y, const char *s, uint32_t c) {
    int x = (BSNX_W - (int)strcspn(s, "\n") * 16) / 2;
    text(fb, x < 0 ? 0 : x, y, s, c, 80);
}

static int line_count(const char *s) {
    int n = 1;
    for (; *s; s++) if (*s == '\n') n++;
    return n;
}

static int centered_lines(uint32_t *fb, int y, const char *s, uint32_t c) {
    for (; s; y += 32) {
        centered(fb, y, s, c);
        s = strchr(s, '\n');
        if (s) s++;
    }
    return y;
}

/* Restore has a third answer, if hekate_ipl.ini can be changed */
static int offers_no_delay(const ui_state *s) { return s->ask_restore && s->hk.state == BSNX_HK_OK; }

/* The open question or result, centered, in the colors of the layout. Draws nothing if there is none. */
static void popup(const ui_state *s, uint32_t *fb, uint32_t bg, uint32_t keys) {
    char buf[64];
    const char *head, *answers = "A: Yes    B: No";
    if (s->popup)            { head = s->popup; answers = "A: Reboot now    B: Later"; }
    else if (s->ask_restore) {
        head = "Bring back your old boot logo?";
        answers = offers_no_delay(s) ? "A: Yes\nY: Yes, and show no logo at all\nB: Cancel" : "A: Yes    B: Cancel";
    } else if (s->ask_update) {
        snprintf(buf, sizeof buf, "Update to %s?%s", s->new_version, s->dirty ? "\nUnsaved changes will be lost." : "");
        head = buf;
    } else if (s->ask_exit)  head = s->dirty ? "Quit without saving?" : "Quit BGH?";
    else return;
    int h = (line_count(head) + line_count(answers)) * 32 + 80, y = (BSNX_H - h) / 2;
    rect(fb, 256, y, 768, h, bg);
    frame(fb, 264, y + 8, 752, h - 16);
    y = centered_lines(fb, y + 32, head, WHITE_);
    centered_lines(fb, y + 16, answers, keys);
}

/* ---------- AMI layout: AMIBIOS8 "BIOS SETUP UTILITY" style menu ---------- */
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

static void ami_draw(const bsnx_info *info, const ui_state *s, uint32_t *fb, uint32_t *scratch) {
    char buf[96], theme[24];

    rect(fb, 0, 0, BSNX_W, BSNX_H, GRAY);
    rect(fb, 0, 0, BSNX_W, 64, BLUE);
    centered(fb, 0, "BIOS SETUP UTILITY", WHITE_);
    if (!s->info_page) rect(fb, 32, 32, 96, 32, GRAY);
    text(fb, 48, 32, "Main", s->info_page ? GRAY : BLUE, 4);
    rect(fb, 0, 688 - 8, BSNX_W, 40, BLUE);
    snprintf(buf, sizeof buf, "v%s (C)Copyright 1985-%.8s, American Megatrends, Inc.", BSNX_VERSION, info->copyright_year);
    centered(fb, 684, buf, WHITE_);
    rect(fb, 8, 72, BSNX_W - 16, 2, BLUE);
    rect(fb, 8, 670, BSNX_W - 16, 2, BLUE);
    rect(fb, 8, 72, 2, 600, BLUE);
    rect(fb, BSNX_W - 10, 72, 2, 600, BLUE);

    if (s->info_page) {
        text(fb, 32, 80, "System Info", BLACK_, 40);
        log_text(s, fb, 112, BLUE, RED);
        text(fb, 32, 638, "B / Y: Back", BLUE, 40);
        return;
    }
    rect(fb, 680, 72, 2, 600, BLUE);

    const char *help = s->installed ? "Write config.ini, the boot picture\nand the boot delay."
                                    : "Put the BGH picture on boot\nand set the boot delay.";
    if (s->row == UI_LAYOUT)     help = "Classic (Award) or AMI POST\nboot picture and menu style.";
    else if (s->row == UI_STYLE) help = "Colors of the boot picture.\nShared with the Classic layout.";
    else if (s->row == UI_ESTAR) help = "Energy Star logo in the top\nright corner.";
    else if (s->row == UI_HINT)  help = "Show the \"Hold ... to enter\"\nline on the boot picture.";
    else if (s->row == UI_DELAY) help = delay_help(s);
    else if (s->row == UI_RESTORE) help = "Remove BGH picture and module,\nbring back old logo and delay.";
    else if (s->row == UI_UPDATE) help = "Look for a newer BGH on GitHub\nand install it.";

    text(fb, 32, 80, "Boot Settings", BLACK_, 30);
    text(fb, 336, 80, s->installed ? "Logo: installed" : "Logo: NOT INSTALLED", s->installed ? BLACK_ : RED, 20);
    ami_option(fb, 112, "Layout", "AMI POST", s->row == UI_LAYOUT);
    ami_option(fb, 144, "Color Theme", info->monitor < BSNX_MONITOR_HALLOWEEN
               ? season_name(HOL_NONE, info, theme, sizeof theme) : "VGA", s->row == UI_STYLE);
    ami_option(fb, 176, "Boot Hint", info->hold_enabled ? "Enabled" : "Disabled", s->row == UI_HINT);
    ami_option(fb, 208, "Energy Star", info->ami_energystar ? "Enabled" : "Disabled", s->row == UI_ESTAR);
    if (s->hk.state == BSNX_HK_OK) {
        snprintf(buf, sizeof buf, "%d sec", s->delay);
        ami_option(fb, 240, "Boot Delay", buf, s->row == UI_DELAY);
    } else ami_field(fb, 240, "Boot Delay", "N/A", s->row == UI_DELAY ? WHITE_ : BLUE);
    text(fb, 32, 288, s->installed ? "> Save Changes" : "> Install Boot Logo", s->row == UI_SAVE ? WHITE_ : BLUE, 30);
    text(fb, 32, 320, "> Restore Old Logo", s->no_restore ? DIM : s->row == UI_RESTORE ? WHITE_ : BLUE, 30);
    text(fb, 32, 352, "> Check for Update", s->row == UI_UPDATE ? WHITE_ : BLUE, 30);

    rect(fb, 32, 412, 624, 2, BLUE);              /* system information below */
    snprintf(buf, sizeof buf, "%s %s",
             strncmp(info->product, "Nintendo ", 9) ? info->product : info->product + 9, info->model_code);
    ami_field(fb, 432, "Platform", buf, BLACK_);
    ami_field(fb, 464, "Firmware Version", info->firmware, BLACK_);
    snprintf(buf, sizeof buf, "%s %s", info->cfw_name, info->cfw_version);
    ami_field(fb, 496, "CFW", buf, BLACK_);
    ami_field(fb, 528, "emuMMC", info->secondary_master, BLACK_);

    bsnx_info pic;
    ui_preview_info(info, s, &pic);
    draw_preview(fb, scratch, &pic, 693, 80);
    rect(fb, 680, 412, 592, 2, BLUE);
    draw_lines(fb, 704, 424, 456, help, BLUE, 35);
    rect(fb, 680, 496, 592, 2, BLUE);
    /* CP437: 0x18 0x19 = up/down arrows, 0x1B 0x1A = left/right */
    draw_lines(fb, 704, 508, 572, "\x18\x19: Select Item\nA: Select\nY: Info", BLUE, 18);
    draw_lines(fb, 1008, 508, 572, "\x1B\x1A: Change Value\nX: Full Preview\nB/+: Exit", BLUE, 16);

    if (s->dirty) text(fb, 704, 632, "* changes are not saved", RED, 35);
    else if (s->status) text(fb, 704, 632, s->status, BLUE, 35);

    popup(s, fb, BLUE, WHITE_);
}

void ui_draw(const bsnx_info *info, const ui_state *s, uint32_t *fb, uint32_t *scratch) {
    if (info->layout == BSNX_LAYOUT_AMI) { ami_draw(info, s, fb, scratch); return; }
    rect(fb, 0, 0, BSNX_W, BSNX_H, BLUE);
    if (s->info_page) {
        bars(fb, "B / Y Back");
        log_text(s, fb, 64, WHITE_, YELLOW);
        return;
    }
    /* CP437: 0x18 0x19 = up/down arrows, 0x1B 0x1A = left/right */
    bars(fb, "\x18\x19:Select Item  \x1B\x1A:Change Value  A:Select  X:Preview  Y:Info  B/+:Quit");
    frame(fb, 8, 48, 610, 576); frame(fb, 632, 48, 642, 386); frame(fb, 632, 464, 642, 160);

    static const int ROW_Y[UI_ROWS] = { 112, 160, 208, 0, 256, 304, 352, 448, 496, 544 };
    const char *label[UI_ROWS] = { "Layout", "Color style", "Hekate hint", "", "Serial number",
                                   "Holiday pictures", "Boot delay",
                                   s->installed ? "> SAVE CHANGES" : "> INSTALL BOOT LOGO",
                                   "> RESTORE OLD LOGO", "> CHECK FOR UPDATE" };
    static const char *HELP[UI_ROWS] = {
        "Classic (Award) or AMI boot picture and menu style", "Color theme of the everyday boot picture",
        "Show the \"Hold ... to enter Hekate\" line on the boot picture", "",
        "Print the console serial number on the boot picture", "", "",
        "Write config.ini, the boot picture and the boot delay",
        "Remove BGH picture and module, bring back your old logo and boot delay",
        "Look for a newer BGH on GitHub and install it" };
    const hol_cfg *h = &info->holidays;
    char buf[96], name[24];
    snprintf(buf, sizeof buf, "BGH v%s", BSNX_VERSION);
    text(fb, 48, 64, buf, GRAY, 30);
    rect(fb, 32, ROW_Y[s->row], 560, 32, RED);
    for (int r = 0; r < UI_ROWS; r++) {
        if (r == UI_ESTAR) continue;
        int off = (r == UI_DELAY && s->hk.state != BSNX_HK_OK) || (r == UI_RESTORE && s->no_restore);
        text(fb, 48, ROW_Y[r], label[r], r == s->row ? WHITE_ : off ? GRAY : YELLOW, 30);
        if (r >= UI_SAVE) continue;
        if (r == UI_LAYOUT)        snprintf(buf, sizeof buf, "< CLASSIC >");
        else if (r == UI_STYLE)    snprintf(buf, sizeof buf, "< %s >", season_name(HOL_NONE, info, name, sizeof name));
        else if (r == UI_HINT)     snprintf(buf, sizeof buf, "< %s >", info->hold_enabled ? "Enabled" : "Disabled");
        else if (r == UI_SERIAL)   snprintf(buf, sizeof buf, "< %s >", info->show_serial ? "Enabled" : "Disabled");
        else if (r == UI_HOLIDAYS) snprintf(buf, sizeof buf, "< %s >", h->enabled ? "Enabled" : "Disabled");
        else                       delay_value(s, buf, sizeof buf);
        text(fb, 336, ROW_Y[r], buf, off ? GRAY : WHITE_, 16);
    }

    bsnx_info pic;
    ui_preview_info(info, s, &pic);

    draw_preview(fb, scratch, &pic, 664, 64);

    int season = pic.monitor == BSNX_MONITOR_HALLOWEEN ? HOL_HALLOWEEN
               : pic.monitor == BSNX_MONITOR_NEWYEAR ? HOL_NEWYEAR : HOL_NONE;
    snprintf(buf, sizeof buf, "PREVIEW: %s", season_name(season, &pic, name, sizeof name));
    text(fb, 672, 396, buf, YELLOW, 36);

    /* what is on the console right now */
    text(fb, 672, 480, s->installed ? "Boot logo: INSTALLED" : "Boot logo: NOT INSTALLED",
         s->installed ? WHITE_ : YELLOW, 36);
    if (!s->installed) text(fb, 672, 520, "Select INSTALL BOOT LOGO to add it", WHITE_, 36);
    else if (h->enabled && s->year) {
        snprintf(buf, sizeof buf, "Today %02d/%02d : %s", s->month, s->day,
                 season_name(hol_season(h, s->month, s->day), info, name, sizeof name));
        text(fb, 672, 520, buf, WHITE_, 36);
        int m = s->month, d = s->day, next = next_change(h, s->year, &m, &d);
        if (s->module && !strcmp(s->module, "reboot to start"))
            text(fb, 672, 552, "Holidays start after a reboot", WHITE_, 36);
        else if (next >= 0) {
            snprintf(buf, sizeof buf, "Next  %02d/%02d : %s", m, d, season_name(next, info, name, sizeof name));
            text(fb, 672, 552, buf, WHITE_, 36);
        }
    }
    if (s->dirty) text(fb, 672, 584, "* changes are not saved", YELLOW, 36);
    else if (s->status) text(fb, 672, 584, s->status, YELLOW, 36);

    char help[96];
    if (s->row == UI_HOLIDAYS)
        snprintf(help, sizeof help, "Halloween %02d/%02d-%02d/%02d, New Year %02d/%02d-%02d/%02d (set in config.ini)",
                 h->hw_from / 100, h->hw_from % 100, h->hw_to / 100, h->hw_to % 100,
                 h->ny_from / 100, h->ny_from % 100, h->ny_to / 100, h->ny_to % 100);
    else if (s->row == UI_SAVE && !s->installed)
        snprintf(help, sizeof help, "Put the BGH picture on boot and set the boot delay");
    else snprintf(help, sizeof help, "%s", s->row == UI_DELAY ? delay_help(s) : HELP[s->row]);
    for (char *p = help; *p; p++) if (*p == '\n') *p = ' ';
    centered(fb, 636, help, WHITE_);              /* item help at the bottom, as Award does */
    popup(s, fb, RED, YELLOW);
}
