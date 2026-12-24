/*
 * bootscreen-vga-hekate - Switch homebrew (libnx).
 * C port of the bootscreennx web generator (KnivezOfficial/bootscreennx, MIT).
 * Reads everything it can from the console (model, firmware, real eMMC / SD size, RAM, Atmosphere version,
 * emuMMC type, clock), renders the old-school BIOS screen and writes it as a Hekate bootlogo.
 */
#include <switch.h>
#include <stdarg.h>
#include <stdio.h>
#include <string.h>
#include <time.h>
#include <sys/stat.h>
#include <sys/statvfs.h>
#include <unistd.h>

#include "render.h"
#include "config.h"

#define CONFIG_DIR   "sdmc:/config/bootscreen-vga-hekate"
#define CONFIG_PATH  CONFIG_DIR "/config.ini"
#define DEFAULT_OUT  "sdmc:/bootloader/bootlogo.bmp"

#ifndef BSNX_VERSION            /* set from APP_VERSION in the Makefile */
#define BSNX_VERSION "1.1.0"
#endif

static uint32_t g_fb[BSNX_W * BSNX_H];   /* 3.5 MB, lives in .bss */

/* append to the on-screen "detected" report */
static void rep(char *report, size_t rsz, const char *fmt, ...) {
    size_t n = strlen(report);
    if (n + 1 >= rsz) return;
    va_list ap; va_start(ap, fmt);
    vsnprintf(report + n, rsz - n, fmt, ap);
    va_end(ap);
}

/* "nominal" size label like the web tool's drop-downs: smallest standard size that is >= real size.
 * Real capacity is always below the marketing number (a "128GB" card is ~119 GiB). */
static void size_label(unsigned long long bytes, char *out, size_t n) {
    static const struct { unsigned gib; const char *label; } T[] = {
        {8, "8G"}, {16, "16G"}, {32, "32G"}, {64, "64G"}, {128, "128G"}, {200, "200G"},
        {256, "256G"}, {400, "400G"}, {512, "512G"}, {1024, "1T"}, {2048, "2T"},
    };
    double gib = (double)bytes / 1073741824.0;
    for (size_t i = 0; i < sizeof T / sizeof T[0]; i++)
        if (gib <= (double)T[i].gib) { snprintf(out, n, "%s", T[i].label); return; }
    snprintf(out, n, "%.0fG", gib);
}

static int dir_exists(const char *p) { struct stat st; return stat(p, &st) == 0 && S_ISDIR(st.st_mode); }
static int file_exists(const char *p) { struct stat st; return stat(p, &st) == 0; }

/* Total DRAM the system manages = sum of the four physical memory pools. Rounded up to a standard size. */
static int probe_memory(bsnx_info *info, char *report, size_t rsz) {
    u64 total = 0;
    for (u64 pool = PhysicalMemorySystemInfo_Application; pool <= PhysicalMemorySystemInfo_SystemUnsafe; pool++) {
        u64 v = 0;
        if (R_FAILED(svcGetSystemInfo(&v, SystemInfoType_TotalPhysicalMemorySize, INVALID_HANDLE, pool))) return 0;
        total += v;
    }
    if (total == 0) return 0;
    static const unsigned STD_GIB[] = {2, 3, 4, 6, 8, 12, 16};
    double gib = (double)total / 1073741824.0;
    unsigned nominal = 0;
    for (size_t i = 0; i < sizeof STD_GIB / sizeof STD_GIB[0]; i++)
        if (gib <= (double)STD_GIB[i]) { nominal = STD_GIB[i]; break; }
    if (!nominal) return 0;
    snprintf(info->memory_test, sizeof info->memory_test, "%uK OK", nominal * 1048576u);
    rep(report, rsz, "  memory        : %u GiB (%.2f GiB seen by the system)\n", nominal, gib);
    return 1;
}

/* Current date from the console clock for bios_id (ignored if the clock is obviously unset). */
static int probe_date(bsnx_info *info, char *report, size_t rsz) {
    time_t t = time(NULL);
    struct tm *tm = localtime(&t);
    if (!tm) return 0;
    int year = tm->tm_year + 1900;
    if (year < 2017 || year > 2099) return 0;      /* Switch launched in 2017 */
    snprintf(info->build_date, sizeof info->build_date, "%02u/%02u/%02u",
             (unsigned)(tm->tm_mon + 1) % 100u, (unsigned)tm->tm_mday % 100u, (unsigned)year % 100u);
    rep(report, rsz, "  date          : %s\n", info->build_date);
    return 1;
}

/* Atmosphere: exosphere answers config item 65000 (API version) and 65007 (emuMMC type). */
static int probe_atmosphere(char *ver, size_t vn, int *emummc_type) {
    *emummc_type = -1;
    ver[0] = 0;
    if (R_FAILED(splInitialize())) return 0;
    u64 v = 0, t = 0;
    int is_ams = R_SUCCEEDED(splGetConfig((SplConfigItem)65000, &v));
    if (is_ams) {
        snprintf(ver, vn, "%u.%u.%u", (unsigned)((v >> 56) & 0xFF), (unsigned)((v >> 48) & 0xFF), (unsigned)((v >> 40) & 0xFF));
        if (R_SUCCEEDED(splGetConfig((SplConfigItem)65007, &t))) *emummc_type = (int)t;   /* 0 none, 1 partition, 2 file */
    }
    splExit();
    return is_ams;
}

typedef struct { const char *product; const char *soc; const char *chip; const char *emmc; const char *code; const char *soc_code; } ModelInfo;

static ModelInfo model_info(SetSysProductModel m, int *known) {
    *known = 1;
    switch (m) {
        case SetSysProductModel_Nx:     return (ModelInfo){ "Nintendo Switch",       "Nvidia Tegra X1 SoC",  "Erista",  "32G", "HAC-001",    "T210"    };
        case SetSysProductModel_Copper: return (ModelInfo){ "Nintendo Switch",       "Nvidia Tegra X1 SoC",  "Erista",  "32G", "",           "T210"    };
        case SetSysProductModel_Iowa:   return (ModelInfo){ "Nintendo Switch",       "Nvidia Tegra X1+ SoC", "Mariko",  "32G", "HAC-001-01", "T210B01" };
        case SetSysProductModel_Hoag:   return (ModelInfo){ "Nintendo Switch Lite",  "Nvidia Tegra X1+ SoC", "Mariko",  "32G", "HDH-001",    "T210B01" };
        case SetSysProductModel_Calcio: return (ModelInfo){ "Nintendo Switch",       "Nvidia Tegra X1+ SoC", "Mariko",  "32G", "",           "T210B01" };
        case SetSysProductModel_Aula:   return (ModelInfo){ "Nintendo Switch OLED",  "Nvidia Tegra X1+ SoC", "Mariko",  "64G", "HEG-001",    "T210B01" };
        default: *known = 0;            return (ModelInfo){ "Nintendo Switch",       "Nvidia Tegra X1 SoC",  "?",       "32G", "",           ""        };
    }
}

/* Fill everything that can be read from the console; the report shows where each value came from. */
static void probe_system(bsnx_info *info, char *report, size_t rsz) {
    report[0] = 0;

    /* --- model, firmware, serial --- */
    ModelInfo mi = model_info(SetSysProductModel_Invalid, &(int){0});
    int model_known = 0;
    if (R_SUCCEEDED(setsysInitialize())) {
        SetSysFirmwareVersion fw;
        if (R_SUCCEEDED(setsysGetFirmwareVersion(&fw))) {
            snprintf(info->firmware, sizeof info->firmware, "%u.%u.%u", fw.major, fw.minor, fw.micro);
            rep(report, rsz, "  firmware      : %s\n", info->firmware);
        } else rep(report, rsz, "  firmware      : could not read (using %s)\n", info->firmware);

        SetSysProductModel pm;
        if (R_SUCCEEDED(setsysGetProductModel(&pm))) {
            mi = model_info(pm, &model_known);
            if (model_known) {
                snprintf(info->product, sizeof info->product, "%s", mi.product);
                snprintf(info->cpu, sizeof info->cpu, "%s", mi.soc);
                snprintf(info->model_code, sizeof info->model_code, "%s", mi.code);
                snprintf(info->soc_code, sizeof info->soc_code, "%s", mi.soc_code);
                rep(report, rsz, "  model         : %s %s (%s, %s)\n", mi.product, mi.code, mi.chip, mi.soc_code);
            } else rep(report, rsz, "  model         : unknown (id %d)\n", (int)pm);
        } else rep(report, rsz, "  model         : could not read\n");

        SetSysSerialNumber sn;
        if (R_SUCCEEDED(setsysGetSerialNumber(&sn))) {
            snprintf(info->serial, sizeof info->serial, "%.*s", (int)sizeof sn.number, sn.number);
            info->serial[sizeof info->serial - 1] = 0;
        }
        setsysExit();
    } else rep(report, rsz, "  firmware      : setsys failed (using %s)\n", info->firmware);

    /* --- Atmosphere / emuMMC --- */
    char amsver[24]; int emu = -1;
    int is_ams = probe_atmosphere(amsver, sizeof amsver, &emu);

    /* --- internal storage: eMMC ExtCSD -> system partition (only on sysMMC) -> by model --- */
    int have_emmc = 0;
    uint8_t ext[512];
    FsDeviceOperator dev;
    int dev_ok = R_SUCCEEDED(fsOpenDeviceOperator(&dev));
    if (dev_ok) {
        if (R_SUCCEEDED(fsDeviceOperatorGetMmcExtendedCsd(&dev, ext, sizeof ext, sizeof ext))) {
            unsigned long long sectors = (unsigned long long)ext[212] | (unsigned long long)ext[213] << 8 |
                                         (unsigned long long)ext[214] << 16 | (unsigned long long)ext[215] << 24;
            unsigned long long bytes = sectors * 512ULL;
            if (bytes >= 4ULL * 1073741824ULL && bytes <= 2048ULL * 1073741824ULL) {   /* plausible eMMC size */
                size_label(bytes, info->emmc, sizeof info->emmc);
                rep(report, rsz, "  internal      : %s (eMMC reports %.1f GiB)\n", info->emmc, bytes / 1073741824.0);
                have_emmc = 1;
            }
        }
    }
    if (!have_emmc && emu == 0) {   /* running on sysMMC: the user partition is the real one */
        s64 total = 0;
        if (R_SUCCEEDED(nsInitialize())) {
            if (R_SUCCEEDED(nsGetTotalSpaceSize(NcmStorageId_BuiltInUser, &total)) && total > 0) {
                size_label((unsigned long long)total, info->emmc, sizeof info->emmc);
                rep(report, rsz, "  internal      : %s (user partition %.1f GiB)\n", info->emmc, total / 1073741824.0);
                have_emmc = 1;
            }
            nsExit();
        }
    }
    if (!have_emmc) {
        snprintf(info->emmc, sizeof info->emmc, "%s", mi.emmc);
        rep(report, rsz, "  internal      : %s (guessed from model - set emmc= if wrong)\n", info->emmc);
    }

    /* --- SD card: whole card (not just the FAT partition) -> statvfs fallback --- */
    int have_sd = 0;
    if (dev_ok) {
        s64 sdsz = 0;
        if (R_SUCCEEDED(fsDeviceOperatorGetSdCardUserAreaSize(&dev, &sdsz)) && sdsz > 0) {
            size_label((unsigned long long)sdsz, info->sd, sizeof info->sd);
            rep(report, rsz, "  SD card       : %s (card reports %.1f GiB)\n", info->sd, sdsz / 1073741824.0);
            have_sd = 1;
        }
    }
    if (dev_ok) fsDeviceOperatorClose(&dev);
    if (!have_sd) {
        struct statvfs sv;
        if (statvfs("sdmc:/", &sv) == 0 && sv.f_blocks > 0) {
            unsigned long long bytes = (unsigned long long)sv.f_blocks * sv.f_frsize;
            size_label(bytes, info->sd, sizeof info->sd);
            rep(report, rsz, "  SD card       : %s (FAT partition %.1f GiB - may be too small, set sd= if wrong)\n", info->sd, bytes / 1073741824.0);
        } else rep(report, rsz, "  SD card       : could not read (using %s)\n", info->sd);
    }

    /* --- memory, date --- */
    snprintf(info->memory_test, sizeof info->memory_test, "4194304K OK");   /* fallback: 4 GiB, what nearly every Switch has */
    if (!probe_memory(info, report, rsz)) rep(report, rsz, "  memory        : could not read (using %s)\n", info->memory_test);
    if (!probe_date(info, report, rsz))   rep(report, rsz, "  date          : clock not set\n");

    /* --- CFW --- */
    const char *cfw = "atmosphere";
    if (is_ams) cfw = "atmosphere";
    else if (dir_exists("sdmc:/ReiNX")) cfw = "reinx";
    else if (dir_exists("sdmc:/sxos"))  cfw = "sxos";
    bsnx_apply_cfw_preset(info, cfw);
    if (is_ams) snprintf(info->cfw_version, sizeof info->cfw_version, "%s", amsver);
    rep(report, rsz, "  CFW           : %s%s%s\n", info->cfw_name, is_ams ? " " : "", is_ams ? amsver : "");

    /* --- emuMMC as the "secondary master" line --- */
    if (emu == 1)      snprintf(info->secondary_master, sizeof info->secondary_master, "emuMMC (partition)");
    else if (emu == 2) snprintf(info->secondary_master, sizeof info->secondary_master, "emuMMC (file)");
    else if (emu > 2)  snprintf(info->secondary_master, sizeof info->secondary_master, "emuMMC");
    rep(report, rsz, "  emuMMC        : %s\n", emu < 0 ? "unknown" : emu == 0 ? "not used" : info->secondary_master);
}

static int write_default_config(void) {
    mkdir("sdmc:/config", 0777);
    mkdir(CONFIG_DIR, 0777);
    FILE *f = fopen(CONFIG_PATH, "w");
    if (!f) return -1;
    fputs(BSNX_DEFAULT_CONFIG, f);
    fclose(f);
    return 0;
}

/* mkdir -p for the folder part of a sdmc:/... path (hekate's /bootloader may not exist yet) */
static void mkdir_parents(const char *path) {
    char buf[300];
    snprintf(buf, sizeof buf, "%s", path);
    for (char *p = buf + 1; *p; p++)
        if (*p == '/') { *p = 0; mkdir(buf, 0777); *p = '/'; }
}

/* tmp file -> keep the very first original as .bak -> swap in the new one */
static int generate(const bsnx_info *info, const char *out, char *msg, size_t msz) {
    char tmp[300], bak[300], old[300];
    snprintf(tmp, sizeof tmp, "%s.tmp", out);
    snprintf(bak, sizeof bak, "%s.bak", out);
    snprintf(old, sizeof old, "%s.old", out);

    bsnx_render(info, g_fb);

    mkdir_parents(out);
    FILE *f = fopen(tmp, "wb");
    if (!f) { snprintf(msg, msz, "cannot create %s (does the folder exist?)", tmp); return -1; }
    setvbuf(f, NULL, _IOFBF, 64 * 1024);
    int rc = bsnx_write_bootlogo_bmp(f, g_fb);
    if (fclose(f) != 0) rc = -1;
    if (rc) { remove(tmp); snprintf(msg, msz, "write failed (SD full or write-protected?)"); return -1; }

    if (file_exists(out) && !file_exists(bak) && !bsnx_is_own_bmp(out)) {
        if (rename(out, bak) != 0) { remove(tmp); snprintf(msg, msz, "could not back up the old file"); return -1; }
    }
    /* FAT cannot rename over an existing file: park the current one, put the new one in place, drop the parked copy */
    remove(old);
    if (file_exists(out) && rename(out, old) != 0) { remove(tmp); snprintf(msg, msz, "could not replace the old file"); return -1; }
    if (rename(tmp, out) != 0) {
        if (file_exists(old)) rename(old, out);          /* put the previous picture back */
        snprintf(msg, msz, "could not move the new file into place (%s kept)", tmp);
        return -1;
    }
    remove(old);
    snprintf(msg, msz, "OK -> %s", out);
    return 0;
}

/* Full-screen preview (the picture is exactly the handheld screen size). L/R change the monitor, B goes back.
 * Returns 0 if the system asked the app to close, 1 otherwise; *failed is set if the screen could not be opened. */
static int preview(bsnx_info *info, PadState *pad, int *failed) {
    int running = 1;
    consoleExit(NULL);

    Framebuffer fb;
    *failed = R_FAILED(framebufferCreate(&fb, nwindowGetDefault(), BSNX_W, BSNX_H, PIXEL_FORMAT_RGBA_8888, 2));
    if (!*failed) {
        *failed = R_FAILED(framebufferMakeLinear(&fb));
        int redraw = 1;
        while (!*failed && (running = appletMainLoop())) {
            padUpdate(pad);
            u64 down = padGetButtonsDown(pad);
            if (down & HidNpadButton_B) break;
            if (down & (HidNpadButton_R | HidNpadButton_AnyRight)) { info->monitor = (info->monitor + 1) % BSNX_MONITOR_COUNT; redraw = 1; }
            if (down & (HidNpadButton_L | HidNpadButton_AnyLeft))  { info->monitor = (info->monitor + BSNX_MONITOR_COUNT - 1) % BSNX_MONITOR_COUNT; redraw = 1; }
            if (redraw) { bsnx_render(info, g_fb); redraw = 0; }

            u32 stride;
            u8 *dst = (u8 *)framebufferBegin(&fb, &stride);
            for (int y = 0; y < BSNX_H; y++) {
                u32 *row = (u32 *)(dst + (size_t)y * stride);
                for (int x = 0; x < BSNX_W; x++) {
                    uint32_t c = g_fb[y * BSNX_W + x];              /* 0xAARRGGBB -> screen RGBA */
                    row[x] = RGBA8_MAXALPHA((c >> 16) & 255, (c >> 8) & 255, c & 255);
                }
            }
            framebufferEnd(&fb);
        }
        framebufferClose(&fb);
    }

    consoleInit(NULL);
    return running;
}

int main(int argc, char **argv) {
    (void)argc; (void)argv;
    consoleInit(NULL);
    padConfigureInput(1, HidNpadStyleSet_NpadStandard);
    PadState pad;
    padInitializeDefault(&pad);

    bsnx_info info;
    bsnx_info_defaults(&info);
    char report[1536], log[512], out[256], status[400] = "";
    snprintf(out, sizeof out, "%s", DEFAULT_OUT);

    probe_system(&info, report, sizeof report);

    int problems = 0, made_default = 0;
    if (!file_exists(CONFIG_PATH)) { made_default = (write_default_config() == 0); }
    FILE *cf = fopen(CONFIG_PATH, "r");
    log[0] = 0;
    if (cf) { problems = bsnx_config_apply(cf, &info, out, sizeof out, log, sizeof log); fclose(cf); }
    bsnx_compose_lines(&info);

    int done = 0;
    while (appletMainLoop() && !done) {
        consoleClear();
        printf("bootscreen-vga-hekate " BSNX_VERSION "\n\n");
        printf("Detected from this console:\n%s\n", report);
        printf("Will draw:\n  %s%s%s / Copyright (C) %s, %s\n  %s (ver %s) / %s\n  memory %s, internal %s, SD %s, secondary: %s\n  board: %s\n  id   : %s\n  monitor: %s\n  output: %s\n",
               info.cfw_name, info.cfw_version[0] ? " " : "", info.cfw_version, info.copyright_year, info.copyright_holder,
               info.product, info.firmware, info.cpu, info.memory_test, info.emmc, info.sd, info.secondary_master,
               info.board_line[0] ? info.board_line : "(none)", info.bios_id[0] ? info.bios_id : "(none)", bsnx_monitor_name(info.monitor), out);
        if (made_default) printf("Created default config: %s\n", CONFIG_PATH);
        else if (!cf)     printf("Could not read %s\n", CONFIG_PATH);
        if (problems)     printf("Config problems:\n%s\n", log);
        printf("\nhekate: Options > Auto Boot > your usual entry, Boot time delay = 3 (otherwise the logo only flashes).\n");
        printf("\n[A] generate bootlogo     [X] preview (L/R monitor, B back)     [+] exit\n\n%s\n", status);
        consoleUpdate(NULL);

        /* wait for a button */
        int pressed = 0;
        while (appletMainLoop() && !pressed) {
            padUpdate(&pad);
            u64 down = padGetButtonsDown(&pad);
            if (down & HidNpadButton_Plus) { done = 1; pressed = 1; }
            else if (down & HidNpadButton_X) {
                int failed = 0;
                if (!preview(&info, &pad, &failed)) done = 1;
                snprintf(status, sizeof status, failed ? "Could not open the preview" : "");
                pressed = 1;
            }
            else if (down & HidNpadButton_A) {
                snprintf(status, sizeof status, "Working...");
                printf("\n%s\n", status); consoleUpdate(NULL);
                generate(&info, out, status, sizeof status);
                pressed = 1;
            }
            consoleUpdate(NULL);
        }
    }

    consoleExit(NULL);
    return 0;
}
