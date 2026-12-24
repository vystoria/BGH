#include "ui.h"
#include "font437.h"
#include <ctype.h>
#include <string.h>

#define BLUE   0xFF0000AAu
#define GRAY   0xFFAAAAAAu
#define YELLOW 0xFFFFFF55u
#define WHITE_ 0xFFFFFFFFu
#define RED    0xFFAA0000u

static void rect(uint32_t *fb, int x, int y, int w, int h, uint32_t c) {
    for (int j = y; j < y + h; j++)
        for (int i = x; i < x + w; i++) fb[j * BSNX_W + i] = c;
}
static void frame(uint32_t *fb, int x, int y, int w, int h) {
    rect(fb, x, y, w, 2, GRAY); rect(fb, x, y + h - 2, w, 2, GRAY);
    rect(fb, x, y, 2, h, GRAY); rect(fb, x + w - 2, y, 2, h, GRAY);
}
/* 16x32 cells, at most max characters, stops at a newline */
static void text(uint32_t *fb, int x, int y, const char *s, uint32_t c, int max) {
    for (int n = 0; *s && *s != '\n' && n < max; s++, n++)
        for (int r = 0; r < 16; r++)
            for (int k = 0; k < 8; k++)
                if (FONT437[(unsigned char)*s][r] & (0x100 >> k)) rect(fb, x + n * 16 + k * 2, y + r * 2, 2, 2, c);
}

void ui_preview_info(const bsnx_info *info, const ui_state *s, bsnx_info *out) {
    *out = *info;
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
    snprintf(buf, n, "%s", bsnx_monitor_name(info->monitor));
    for (char *p = buf; *p; p++) *p = (char)toupper((unsigned char)*p);
    return buf;
}

/* first day after today with a different picture */
static int next_change(const hol_cfg *c, int y, int *m, int *d) {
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
    rect(fb, 0, 0, BSNX_W, 32, GRAY);
    text(fb, (BSNX_W - 23 * 16) / 2, 0, "BGH SETUP UTILITY  v1.2", BLUE, 80);
    rect(fb, 0, 672, BSNX_W, 32, GRAY);
    text(fb, 16, 672, hints, BLUE, 79);
}

static void info_page(const ui_state *s, uint32_t *fb) {
    bars(fb, "B Back");
    int y = 64;
    const char *parts[2] = { s->report, s->log };
    for (int i = 0; i < 2; i++) {
        if (!parts[i] || !*parts[i]) continue;
        if (i) { text(fb, 32, y, "config.ini problems:", YELLOW, 76); y += 32; }
        for (const char *p = parts[i]; *p && y <= 576; y += 32) {
            text(fb, 32, y, p, WHITE_, 76);
            p += strcspn(p, "\n");
            if (*p) p++;
        }
    }
    if (s->status) text(fb, 32, 624, s->status, YELLOW, 76);
}

void ui_draw(const bsnx_info *info, const ui_state *s, uint32_t *fb, uint32_t *scratch) {
    rect(fb, 0, 0, BSNX_W, BSNX_H, BLUE);
    if (s->info_page) { info_page(s, fb); return; }
    bars(fb, s->ask_exit ? "Discard changes?   A Yes   B No"
                         : "UP/DOWN Select  LEFT/RIGHT Change  A Save  X Preview  Y Info  + Exit");
    frame(fb, 8, 48, 610, 576); frame(fb, 632, 48, 642, 386); frame(fb, 632, 464, 642, 160);

    static const int ROW_Y[UI_ROWS] = { 96, 144, 192, 288, 320, 352, 544 };
    static const char *LABEL[UI_ROWS] = { "Everyday style", "Boot hint", "Serial number",
                                          "Switch by date", "Halloween", "New Year", "> SAVE AND APPLY" };
    const hol_cfg *h = &info->holidays;
    char buf[64], name[24];
    text(fb, 48, 64, "EVERY DAY", GRAY, 30);
    text(fb, 48, 256, "HOLIDAYS", GRAY, 30);
    rect(fb, 32, ROW_Y[s->row], 560, 32, RED);
    for (int r = 0; r < UI_ROWS; r++) {
        int off = !h->enabled && (r == UI_HALLOWEEN || r == UI_NEWYEAR);
        text(fb, 48, ROW_Y[r], LABEL[r], r == s->row ? WHITE_ : off ? GRAY : YELLOW, 30);
        if (r == UI_SAVE) continue;
        if (r == UI_STYLE)         snprintf(buf, sizeof buf, "< %s >", season_name(HOL_NONE, info, name, sizeof name));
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
    bsnx_render(&pic, scratch);
    for (int y = 0; y < 324; y++)                       /* 0.45x, nearest pixel */
        for (int x = 0; x < 576; x++)
            fb[(64 + y) * BSNX_W + 664 + x] = scratch[(y * 20 / 9) * BSNX_W + x * 20 / 9];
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
    snprintf(buf, sizeof buf, "Module      : %s", s->module);
    text(fb, 672, 544, buf, WHITE_, 36);
    if (s->dirty) text(fb, 672, 584, "* changes are not saved", YELLOW, 36);
    else if (s->status) text(fb, 672, 584, s->status, YELLOW, 36);
}
