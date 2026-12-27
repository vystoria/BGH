/*
 * BGH : pure-C renderer (no libnx / no libc beyond stdio+string+stdlib).
 * C port of the bootscreennx web generator (KnivezOfficial/bootscreennx, MIT):
 * draws the same "old school BIOS" screen as its assets/js/core.js and writes it
 * as a Hekate bootlogo (32-bit BMP, rotated 90 deg CCW).
 */
#pragma once
#include <stdint.h>
#include <stdio.h>
#include "holiday.h"
#include "files.h"

#define BSNX_W 1280
#define BSNX_H 720

enum { BSNX_LOGO_NONE = 0, BSNX_LOGO_ENERGY_STAR, BSNX_LOGO_ENERGY_STAR_ATMOSPHERE, BSNX_LOGO_ATMOSPHERE };

/* Layout: classic = Award-style POST with Energy Star logo, VGA themes and holiday pictures;
 * ami = AMIBIOS-style POST screen. It takes the colour themes and an optional Energy Star logo, but no
 * holiday pictures, side logo, serial number or free lines. */
enum { BSNX_LAYOUT_CLASSIC = 0, BSNX_LAYOUT_AMI, BSNX_LAYOUT_COUNT };

/* Picture style: colour VGA, monochrome VGA, green (P39) or amber (P3) phosphor, inverse, own colours,
 * or one of the holiday pictures (classic layout only; the AMI layout takes the colour themes). */
enum { BSNX_MONITOR_VGA = 0, BSNX_MONITOR_VGA_MONO, BSNX_MONITOR_GREEN, BSNX_MONITOR_AMBER,
       BSNX_MONITOR_INVERSE, BSNX_MONITOR_BLUE, BSNX_MONITOR_HALLOWEEN, BSNX_MONITOR_NEWYEAR, BSNX_MONITOR_COUNT };

/* holiday art starts here; text lines next to it are cut at this column */
#define BSNX_ART_X 650

/* Every string is drawn exactly as given. '_' toggles white/gray like in the web tool. */
typedef struct {
    int layout;               /* BSNX_LAYOUT_CLASSIC or BSNX_LAYOUT_AMI                          */
    char cfw_name[48];        /* "Atmosphere"                       (line 1, top-left) */
    char cfw_version[24];     /* "1.9.5" -> line 1 becomes "Atmosphere 1.9.5"; empty = not shown        */
    char copyright_holder[48];/* "Team ReSwitched"                   (line 2)           */
    char copyright_year[8];   /* "2018"                                                  */
    char product[40];         /* "Nintendo Switch" / "... Lite" / "... OLED" -> "<product> (ver 8.0.1)" */
    char firmware[24];        /* "8.0.1"                                                 */
    char cpu[48];             /* "Nvidia Tegra X1 SoC"          -> "... CPU at 1020MHz"   */
    char cpu_speed[16];       /* "1.02GHz", read from the system (AMI layout)           */
    unsigned cpu_mhz;         /* the same clock in MHz (classic layout)                   */
    int  web_text;            /* test/cli only: the bootscreennx lines, for compare.py   */
    char cpu_count[8];        /* "4" CPU cores (AMI layout)                             */
    char memory_test[24];     /* "65920K OK"                                             */
    int  memory_set;          /* config.ini gave memory_test: every layout shows it as is */
    char emmc[16];            /* "32G" / "No"   -> "... 32G Internal Storage"           */
    char sd[16];              /* "128G" / "Unknown" / "No" -> "... 128G SD Card"        */
    char secondary_master[48];/* "None" or e.g. "emuMMC (partition)"                     */
    char secondary_slave[48]; /* "None"                                                  */
    int  show_serial;         /* draw "Serial Number : ..." under the detect lines       */
    char serial[24];
    char extra[4][64];        /* up to 4 free text lines under the detect lines (empty = skipped) */
    uint32_t text_color;      /* 0xAARRGGBB of normal text. Default = VGA light gray (attribute 07h) */
    char model_code[16];      /* "HAC-001-01" / "HDH-001" / "HEG-001"                    */
    char soc_code[12];        /* "T210" (Erista) / "T210B01" (Mariko)                    */
    char build_date[12];      /* "MM/DD/YY" of the moment the picture is made            */
    char board_line[72];      /* "Nintendo HEG-001 BIOS Revision 23.5.0", drawn under the copyright line; empty = skipped */
    char bios_id[72];         /* "12/10/26-T210B01-HEG001-23.5.0-00", bottom line Award style; empty = skipped */
    int  vga_logo;            /* 1 = recolour the pure #0000FF/#FFFF00/#00FF00 pixels of the logos to VGA bright blue/yellow/green */
    int  board_line_set, bios_id_set;   /* set when config.ini gave a value: compose() then leaves it alone */
    int  monitor;             /* BSNX_MONITOR_*                                          */
    uint32_t custom_text, custom_highlight, custom_background, custom_logo;   /* for monitor = blue */
    int  newyear_year;        /* big number on the New Year picture; 0 = not shown, compose() takes it from build_date */
    hol_cfg holidays;         /* automatic holiday pictures                              */
    int  side_logo;           /* BSNX_LOGO_*                                             */
    int  ami_energystar;      /* AMI layout: Energy Star logo in the top right corner    */
    int  hold_enabled;        /* draw the "Hold ... to enter ..." line                   */
    char hold_key[24];        /* "VOL DOWN"                                              */
    char hold_timing[16];     /* "on boot" / "now"                                       */
    char bootloader[24];      /* "Hekate"                                                */
} bsnx_info;

/* Fills in the web tool's defaults (Atmosphere, 8.0.1, 32G, 128G, Energy Star, Hold VOL DOWN on boot to enter Hekate). */
void bsnx_info_defaults(bsnx_info *i);
/* cfw: "atmosphere" | "reinx" | "rajnx" | "sxos" -> sets cfw_name + copyright_holder. Returns 0 on success, -1 if unknown. */
int  bsnx_apply_cfw_preset(bsnx_info *i, const char *cfw);
/* "none" | "energystar" | "energystar_atmosphere" | "atmosphere" -> BSNX_LOGO_*, or -1 */
int  bsnx_logo_from_name(const char *name);
/* "classic" | "ami" -> BSNX_LAYOUT_*, or -1 */
int  bsnx_layout_from_name(const char *name);
const char *bsnx_layout_name(int layout);
/* Colours of the blue theme; config.ini can replace them. */
#define BSNX_BLUE_TEXT 0xFF55FFFFu
#define BSNX_BLUE_HI   0xFFFFFF55u
#define BSNX_BLUE_BG   0xFF0000AAu
#define BSNX_BLUE_LOGO 0xFFFFFFFFu

/* "vga" | "vga_mono" | "green" | "amber" | "inverse" | "blue" (old name: "custom") | "halloween" | "newyear" -> BSNX_MONITOR_*, or -1 */
int  bsnx_monitor_from_name(const char *name);
const char *bsnx_monitor_name(int monitor);
/* One of the 16 VGA colour names or "#RRGGBB" -> 0xAARRGGBB in *out. Returns 0, or -1 if not a colour. */
int  bsnx_color_from_name(const char *name, uint32_t *out);

/* Builds board_line and bios_id from model_code / soc_code / build_date / firmware (unless set from config). */
void bsnx_compose_lines(bsnx_info *i);

/* Memory line of the AMI layout: AMIBIOS counts in MB, so a detected "4194304K OK" reads "4096MB OK". */
void bsnx_ami_memory(const bsnx_info *info, char *out, size_t n);

/* Draw the unrotated 1280x720 picture. fb must hold BSNX_W*BSNX_H pixels, format 0xAARRGGBB. */
void bsnx_render(const bsnx_info *info, uint32_t *fb);

/* Write fb as Hekate bootlogo: rotated 90 deg CCW (=> 720x1280), 32-bit BGRA, bottom-up, 54-byte header.
 * Uses a 45 KB tiled strip buffer when available (falls back to 2.8 KB stack row). Returns 0 on success. */
int  bsnx_write_bootlogo_bmp(FILE *f, const uint32_t *fb);
/* 1 if the file at path already holds exactly what the function above would write. */
int  bsnx_bootlogo_matches(const char *path, const uint32_t *fb);
