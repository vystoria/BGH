/*
 * BGH - Switch homebrew (libnx).
 * C port of the bootscreennx web generator (KnivezOfficial/bootscreennx, MIT).
 * Reads everything it can from the console (model, firmware, real eMMC / SD size, RAM, Atmosphere version,
 * emuMMC type, clock), renders the old-school BIOS screen and writes it as a Hekate bootlogo.
 * It can also set hekate's Boot time delay (src/hekate.c).
 * With holidays on it also prepares the holiday pictures and installs the small background module
 * (sysmodule/) that swaps them in by date.
 * On request it also updates itself from GitHub Releases (nx/update.c) and reboots (nx/reboot.c).
 */
#include <switch.h>
#include <stdarg.h>
#include <stdio.h>
#include <string.h>
#include <strings.h>
#include <time.h>
#include <sys/stat.h>
#include <sys/statvfs.h>
#include <unistd.h>

#include "render.h"
#include "config.h"
#include "ui.h"
#include "update.h"
#include "reboot.h"

#define MODULE_ID     "4200000000B007AE"                 /* must match sysmodule/config.json */
#define MODULE_DIR    "sdmc:/atmosphere/contents/" MODULE_ID
#define MODULE_EXEFS  MODULE_DIR "/exefs.nsp"
#define MODULE_FLAG   MODULE_DIR "/flags/boot2.flag"
#define MODULE_LOG    BSNX_APP_DIR "/module.log"
#define DELAY_MEMO    BSNX_APP_DIR "/boot_delay.txt"   /* what Restore brings the delay back to */
#define NEWYEAR_AHEAD 2                                  /* New Year pictures: this season and the next */

static uint32_t g_fb[BSNX_W * BSNX_H];        /* picture being written / screen */
static uint32_t g_scratch[BSNX_W * BSNX_H];   /* preview source */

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
        {256, "256G"}, {400, "400G"}, {512, "512G"}, {1024, "1T"}, {1536, "1.5T"}, {2048, "2T"},
    };
    double gib = (double)bytes / 1073741824.0;
    for (size_t i = 0; i < sizeof T / sizeof T[0]; i++)
        if (gib <= (double)T[i].gib) { snprintf(out, n, "%s", T[i].label); return; }
    snprintf(out, n, "%.0fG", gib);
}

static int dir_exists(const char *p) { struct stat st; return stat(p, &st) == 0 && S_ISDIR(st.st_mode); }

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

/* Current CPU clock: clkrst on firmware 8.0.0+, pcv before. The core count is not probed: the system
 * only reports the 3 cores an application may use, while every Switch SoC has 4. */
static void probe_cpu(bsnx_info *info, char *report, size_t rsz) {
    u32 hz = 0;
    if (hosversionAtLeast(8, 0, 0)) {
        if (R_SUCCEEDED(clkrstInitialize())) {
            ClkrstSession s;
            if (R_SUCCEEDED(clkrstOpenSession(&s, PcvModuleId_CpuBus, 3))) {
                if (R_FAILED(clkrstGetClockRate(&s, &hz))) hz = 0;
                clkrstCloseSession(&s);
            }
            clkrstExit();
        }
    } else if (R_SUCCEEDED(pcvInitialize())) {
        if (R_FAILED(pcvGetClockRate(PcvModule_CpuBus, &hz))) hz = 0;
        pcvExit();
    }
    if (hz >= 100000000u) {
        unsigned c = (hz + 5000000u) / 10000000u;   /* hundredths of GHz */
        snprintf(info->cpu_speed, sizeof info->cpu_speed, "%u.%02uGHz", c / 100u, c % 100u);
        info->cpu_mhz = (hz + 500000u) / 1000000u;
        rep(report, rsz, "  CPU clock     : %s\n", info->cpu_speed);
    } else rep(report, rsz, "  CPU clock     : could not read (using %s)\n", info->cpu_speed);
}

static int today(int *year, int *month, int *day) {
    time_t t = time(NULL);
    struct tm *tm = localtime(&t);
    if (!tm) return 0;
    int y = tm->tm_year + 1900;
    if (y < 2020 || y > 2099) return 0;                         /* clock not set or invalid */
    *year = y; *month = tm->tm_mon + 1; *day = tm->tm_mday;
    return 1;
}

/* Current date from the console clock for bios_id. */
static int probe_date(bsnx_info *info, char *report, size_t rsz) {
    int year, month, day;
    if (!today(&year, &month, &day)) return 0;
    snprintf(info->build_date, sizeof info->build_date, "%02u/%02u/%02u",
             (unsigned)month % 100u, (unsigned)day % 100u, (unsigned)year % 100u);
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
                rep(report, rsz, "  model         : %s%s%s (%s, %s)\n",
                    mi.product, mi.code[0] ? " " : "", mi.code, mi.chip, mi.soc_code);
            } else rep(report, rsz, "  model         : unknown (id %d)\n", (int)pm);
        } else rep(report, rsz, "  model         : could not read\n");

        SetSysSerialNumber sn;
        if (R_SUCCEEDED(setsysGetSerialNumber(&sn))) {
            snprintf(info->serial, sizeof info->serial, "%.*s", (int)sizeof sn.number, sn.number);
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

    probe_cpu(info, report, rsz);

    /* --- memory, date --- */
    snprintf(info->memory_test, sizeof info->memory_test, "4194304K OK");   /* fallback: 4 GiB, what nearly every Switch has */
    if (!probe_memory(info, report, rsz)) rep(report, rsz, "  memory        : could not read (using %s)\n", info->memory_test);
    if (!probe_date(info, report, rsz))   rep(report, rsz, "  date          : clock not set\n");

    /* --- CFW --- */
    const char *cfw = "atmosphere";
    if (!is_ams && dir_exists("sdmc:/ReiNX"))     cfw = "reinx";
    else if (!is_ams && dir_exists("sdmc:/sxos")) cfw = "sxos";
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
    mkdir(BSNX_APP_DIR, 0777);
    FILE *f = fopen(BSNX_CONFIG_PATH, "w");
    if (!f) return -1;
    int bad = (fputs(BSNX_DEFAULT_CONFIG, f) == EOF);
    if (fclose(f) != 0) bad = 1;
    return bad ? -1 : 0;
}

/* mkdir -p for the folder part of a sdmc:/... path (hekate's /bootloader may not exist yet) */
static void mkdir_parents(const char *path) {
    char buf[300];
    int w = snprintf(buf, sizeof buf, "%s", path);
    if (w < 0 || (size_t)w >= sizeof buf) return;
    char *start = strchr(buf, ':');
    start = (start && start[1] == '/') ? (start + 2) : (buf + 1);
    for (char *p = start; *p; p++)
        if (*p == '/') { *p = 0; mkdir(buf, 0777); *p = '/'; }
}

/* Renders into <path>.tmp and moves it over <path>.
 * on_screen: it replaces the boot logo, so a picture that is not ours is kept as .bak first. */
static int write_picture(const bsnx_info *info, const char *path, int on_screen, char *msg, size_t msz) {
    char tmp[300];
    int w = snprintf(tmp, sizeof tmp, "%s.tmp", path);
    if (w < 0 || (size_t)w >= sizeof tmp) {
        snprintf(msg, msz, "path is too long: %s", path);
        return -1;
    }
    bsnx_render(info, g_fb);
    if (bsnx_bootlogo_matches(path, g_fb)) return 0;   /* spare the SD card */
    mkdir_parents(path);
    FILE *f = fopen(tmp, "wb");
    if (!f) { snprintf(msg, msz, "cannot create %s (does the folder exist?)", tmp); return -1; }
    setvbuf(f, NULL, _IOFBF, 64 * 1024);
    int rc = bsnx_write_bootlogo_bmp(f, g_fb);
    if (fclose(f) != 0) rc = -1;
    if (rc) { remove(tmp); snprintf(msg, msz, "write failed (SD full or write-protected?)"); return -1; }
    if (on_screen && bsnx_keep_foreign(path)) { remove(tmp); snprintf(msg, msz, "could not back up the old file"); return -1; }
    if (bsnx_replace_file(tmp, path)) { remove(tmp); snprintf(msg, msz, "could not replace %s", path); return -1; }
    return 0;
}

/* Copies the already-rendered picture at src to out, keeping any foreign boot logo as .bak first. */
static int install_picture(const char *src, const char *out, char *msg, size_t msz) {
    if (bsnx_same_file(src, out)) return 0;
    mkdir_parents(out);
    if (bsnx_keep_foreign(out)) { snprintf(msg, msz, "could not back up the old file"); return -1; }
    if (bsnx_copy_file(src, out)) { snprintf(msg, msz, "could not copy picture to %s", out); return -1; }
    return 0;
}

/* Copies the module from inside the .nro to the Atmosphere folder (does not switch it on). */
static int module_copy(void) {
    if (!dir_exists("sdmc:/atmosphere")) return -1;
    if (R_FAILED(romfsInit())) return -1;
    mkdir("sdmc:/atmosphere/contents", 0777);
    mkdir(MODULE_DIR, 0777);
    mkdir(MODULE_DIR "/flags", 0777);
    int rc = 0, updated = 0;
    if (!bsnx_same_file("romfs:/exefs.nsp", MODULE_EXEFS)) {
        rc = bsnx_copy_file("romfs:/exefs.nsp", MODULE_EXEFS);
        updated = (rc == 0);
    }
    romfsExit();
    if (rc) return -1;

    if (updated || !bsnx_file_exists(MODULE_DIR "/toolbox.json")) {
        FILE *f = fopen(MODULE_DIR "/toolbox.json", "w");       /* name shown by module managers */
        if (f) { fputs("{ \"name\": \"BGH holidays\", \"tid\": \"" MODULE_ID "\", \"requires_reboot\": true }\n", f); fclose(f); }
    }
    return 0;
}

/* Up-to-date module files + boot2 flag. */
static int module_install(void) {
    if (module_copy()) return -1;
    if (!bsnx_file_exists(MODULE_FLAG)) {
        FILE *f = fopen(MODULE_FLAG, "w");
        if (!f) return -1;
        return fclose(f) ? -1 : 0;
    }
    return 0;
}

/* Puts the right picture on screen. With holidays on (classic layout only) it first prepares every
 * picture the module picks from. The AMI layout is always a single picture, so there
 * the holiday module is switched off and its log cleared even if holidays = on in config.ini.
 * Returns: 0 = OK, 1 = saved with warning, -1 = error. */
static int apply(const bsnx_info *base, const char *out, char *msg, size_t msz) {
    int year = 0, month = 0, day = 0, dated = today(&year, &month, &day);
    bsnx_info pic = *base;
    int classic = pic.layout == BSNX_LAYOUT_CLASSIC;
    if (dated) pic.newyear_year = hol_newyear_year(year, month);

    if (!classic || !base->holidays.enabled) {
        remove(MODULE_FLAG);
        remove(MODULE_LOG);   /* clear stale log so re-enabling truthfully says "reboot to start" */
        if (write_picture(&pic, out, 1, msg, msz)) return -1;
        hol_prune_pictures(BSNX_AUTO_DIR, 0, 0);
        snprintf(msg, msz, "Saved.");
        return 0;
    }

    char path[300], active[300];
    if (dated) hol_prune_pictures(BSNX_AUTO_DIR, hol_newyear_year(year, month), NEWYEAR_AHEAD);
    if (pic.monitor >= BSNX_MONITOR_HALLOWEEN) pic.monitor = BSNX_MONITOR_VGA;  /* switching by date: the everyday picture is not a holiday one */
    bsnx_info p = pic;
    hol_picture_path(path, sizeof path, BSNX_AUTO_DIR, HOL_NONE, 0);
    if (write_picture(&p, path, 0, msg, msz)) return -1;

    p.monitor = BSNX_MONITOR_HALLOWEEN;
    hol_picture_path(path, sizeof path, BSNX_AUTO_DIR, HOL_HALLOWEEN, 0);
    if (write_picture(&p, path, 0, msg, msz)) return -1;

    if (dated) {
        p.monitor = BSNX_MONITOR_NEWYEAR;
        int base_ny = hol_newyear_year(year, month);
        for (int k = 0; k < NEWYEAR_AHEAD; k++) {
            p.newyear_year = base_ny + k;
            hol_picture_path(path, sizeof path, BSNX_AUTO_DIR, HOL_NEWYEAR, p.newyear_year);
            if (write_picture(&p, path, 0, msg, msz)) return -1;
        }
    }

    /* copy the matching pre-rendered picture instead of rendering + rotating an 8th time */
    int season = dated ? hol_season(&base->holidays, month, day) : HOL_NONE;
    int ny_year = (season == HOL_NEWYEAR && dated) ? hol_newyear_year(year, month) : 0;
    hol_picture_path(active, sizeof active, BSNX_AUTO_DIR, season, ny_year);
    if (install_picture(active, out, msg, msz)) return -1;

    if (module_install()) {
        snprintf(msg, msz, "Saved, but module not installed.\nThe holiday module needs Atmosphere.");
        return 1;
    }
    if (!dated) {
        snprintf(msg, msz, "Saved, but the clock is not set.\nNew Year pictures were skipped. Reboot once to start the holiday module.");
        return 1;
    }
    /* no log yet: the module has not run since it was switched on */
    snprintf(msg, msz, bsnx_file_exists(MODULE_LOG) ? "Saved." : "Saved. Reboot to start module.");
    return 0;
}

/* settings made by the old name move to the new folder */
static void migrate_config(void) {
    if (!dir_exists(BSNX_APP_DIR) && dir_exists("sdmc:/config/bootscreen-vga-hekate"))
        rename("sdmc:/config/bootscreen-vga-hekate", BSNX_APP_DIR);
}

static const char *module_state(void) {
    if (!bsnx_file_exists(MODULE_FLAG) || !bsnx_file_exists(MODULE_EXEFS)) return "not installed";
    return bsnx_file_exists(MODULE_LOG) ? "installed" : "reboot to start";
}

/* what is on the SD card now; the menu shows it and greys out what makes no sense */
static void refresh_state(ui_state *ui, const char *out) {
    ui->installed = bsnx_is_own_bmp(out);
    ui->no_restore = !(ui->installed || bsnx_file_exists(MODULE_FLAG) || bsnx_file_exists(MODULE_EXEFS) ||
                       bsnx_file_exists(DELAY_MEMO));
    ui->module = module_state();
}

/* Also picks the delay of the menu row: a logo that is not installed yet starts at 3 seconds. */
static void load_hekate(ui_state *ui, const char *out) {
    bsnx_hekate_read(BSNX_HEKATE_INI, &ui->hk);
    refresh_state(ui, out);
    ui->delay = ui->installed ? ui->hk.delay : BSNX_DELAY_MIN;
}

/* Returns: 0 = Saved, 1 = Saved with warning, -1 = Error */
static int save(const bsnx_info *info, ui_state *ui, const char *out, char *msg, size_t msz) {
    if (!bsnx_file_exists(BSNX_CONFIG_PATH) && write_default_config()) {
        snprintf(msg, msz, "could not create config.ini");
        return -1;
    }
    bsnx_config_kv kvs[6];
    size_t n = 0;
    kvs[n].key = "layout";       kvs[n].value = bsnx_layout_name(info->layout); n++;
    if (info->monitor < BSNX_MONITOR_HALLOWEEN) {
        kvs[n].key = "monitor"; kvs[n].value = bsnx_monitor_name(info->monitor); n++;
    }
    kvs[n].key = "hold";        kvs[n].value = info->hold_enabled ? "1" : "0"; n++;
    kvs[n].key = "show_serial"; kvs[n].value = info->show_serial ? "1" : "0"; n++;
    kvs[n].key = "ami_energystar"; kvs[n].value = info->ami_energystar ? "1" : "0"; n++;
    kvs[n].key = "holidays";    kvs[n].value = info->holidays.enabled ? "on" : "off"; n++;

    if (bsnx_config_set_many(BSNX_CONFIG_PATH, kvs, n)) {
        snprintf(msg, msz, "could not save config.ini");
        return -1;
    }
    int rc = apply(info, out, msg, msz);
    if (rc < 0) return rc;
    /* hekate's file is touched only if the delay was changed here */
    if (ui->hk.state == BSNX_HK_OK && ui->delay != ui->hk.delay) {
        if (bsnx_hekate_set_delay(BSNX_HEKATE_INI, DELAY_MEMO, ui->delay)) {
            snprintf(msg, msz, "Saved, but boot delay was not.\nCheck sd:/bootloader/hekate_ipl.ini");
            return -1;
        }
        load_hekate(ui, out);
    }
    return rc;
}

static void module_remove(void) {
    remove(MODULE_FLAG);
    remove(MODULE_LOG);
    remove(MODULE_EXEFS);
    remove(MODULE_DIR "/toolbox.json");
    rmdir(MODULE_DIR "/flags");   /* rmdir leaves a folder alone if someone put other files there */
    rmdir(MODULE_DIR);
}

/* Restore with Y: hekate boots at once. Fills the second line of the message; returns -1 on failure. */
static int drop_delay(ui_state *ui, char *line, size_t n) {
    if (bsnx_hekate_set_delay(BSNX_HEKATE_INI, DELAY_MEMO, 0)) {
        snprintf(line, n, "Could not turn off the boot delay.");
        return -1;
    }
    bsnx_hekate_read(BSNX_HEKATE_INI, &ui->hk);
    snprintf(line, n, ui->hk.autoboot_list ? "Delay is off, bootloader/ini may differ."
                                           : "No delay, no logo. Hold VOL- for hekate.");
    return 0;
}

/* Takes BGH off the boot screen: module, picture and boot delay (no_delay: removes the delay instead of
 * bringing the old one back). Returns 0 on success, -1 on error.
 * msg gets two lines: what happened to the picture and to the delay. */
static int restore(bsnx_info *info, ui_state *ui, const char *out, int no_delay, char *msg, size_t msz) {
    /* the module goes first: left in place it would bring our picture back on the next boot */
    module_remove();
    if (bsnx_file_exists(MODULE_FLAG)) {
        snprintf(msg, msz, "Could not remove holiday module.\nNothing else was changed.");
        return -1;
    }
    int failed = 0;
    hol_prune_pictures(BSNX_AUTO_DIR, 0, 0);
    info->holidays.enabled = 0;
    bsnx_config_kv off = { "holidays", "off" };
    if (bsnx_file_exists(BSNX_CONFIG_PATH) && bsnx_config_set_many(BSNX_CONFIG_PATH, &off, 1)) failed = 1;

    const char *picture;
    switch (bsnx_restore_picture(out)) {
        case BSNX_RESTORE_OLD:     picture = "Your old boot logo is back."; break;
        case BSNX_RESTORE_REMOVED: picture = "BGH logo removed, no older one."; break;
        case BSNX_RESTORE_FOREIGN: picture = "Boot logo is not BGH's, kept."; break;
        case BSNX_RESTORE_NOTHING: picture = "There was no BGH logo to remove."; break;
        default:                   picture = "Could not restore the boot logo."; failed = 1; break;
    }

    char delay[64];
    if (no_delay) {
        if (drop_delay(ui, delay, sizeof delay)) failed = 1;
    } else {
        int seconds = 0, rc = bsnx_hekate_restore_delay(BSNX_HEKATE_INI, DELAY_MEMO, &seconds);
        if (rc > 0)      snprintf(delay, sizeof delay, "Boot delay is %d sec again.", seconds);
        else if (rc < 0) { snprintf(delay, sizeof delay, "Could not restore the boot delay."); failed = 1; }
        else             snprintf(delay, sizeof delay, "Boot delay left as it is.");
    }
    load_hekate(ui, out);

    snprintf(msg, msz, "%s\n%s", picture, delay);
    return failed ? -1 : 0;
}

/* the popup after Save: what happened and what the next boot will look like (lines of 46 characters) */
static void saved_text(char *t, size_t n, const ui_state *ui, int was_installed, int warning) {
    snprintf(t, n, "%s", warning ? "Saved, with a warning." : was_installed ? "Changes saved." : "Boot logo installed.");
    if (ui->hk.state == BSNX_HK_OK) {
        if (!ui->hk.autoboot)       rep(t, n, "\nAuto Boot is off in hekate: no logo yet.");
        else if (ui->hk.delay == 0) rep(t, n, "\nBoot delay is 0: the logo will not show.");
        else                        rep(t, n, "\nThe logo stays for %d sec on boot.", ui->hk.delay);
    }
    if (!strcmp(module_state(), "reboot to start")) rep(t, n, "\nA reboot also starts holiday pictures.");
}

static void present(Framebuffer *fb, const uint32_t *src) {
    u32 stride;
    u8 *dst = (u8 *)framebufferBegin(fb, &stride);
    if (stride == BSNX_W * 4) {
        u32 *out = (u32 *)dst;
        for (int i = 0; i < BSNX_W * BSNX_H; i++) {
            uint32_t c = src[i];                             /* 0xAARRGGBB -> ABGR (little-endian RGBA8) */
            out[i] = 0xFF000000u | ((c & 0xFFu) << 16) | (c & 0x00FF00u) | ((c >> 16) & 0xFFu);
        }
    } else {
        for (int y = 0; y < BSNX_H; y++) {
            u32 *row = (u32 *)(dst + (size_t)y * stride);
            const uint32_t *srow = src + (size_t)y * BSNX_W;
            for (int x = 0; x < BSNX_W; x++) {
                uint32_t c = srow[x];
                row[x] = 0xFF000000u | ((c & 0xFFu) << 16) | (c & 0x00FF00u) | ((c >> 16) & 0xFFu);
            }
        }
    }
    framebufferEnd(fb);
}

/* where this .nro is, for the update; NULL if it was not started from the SD card */
static const char *own_path(int argc, char **argv) {
    if (argc < 1 || !argv[0]) return NULL;
    size_t n = strlen(argv[0]);
    if (n < 10 || strncmp(argv[0], "sdmc:/", 6) || strcasecmp(argv[0] + n - 4, ".nro")) return NULL;
    return argv[0];
}

/* shows a status line before something that blocks */
static void busy(Framebuffer *fb, const bsnx_info *info, ui_state *ui, char *status, size_t n, const char *what) {
    snprintf(status, n, "%s", what);
    int dirty = ui->dirty;
    ui->dirty = 0;                        /* the status is hidden while there are unsaved changes */
    ui_draw(info, ui, g_fb, g_scratch);
    ui->dirty = dirty;
    present(fb, g_fb);
}

int main(int argc, char **argv) {
    const char *self = own_path(argc, argv);
    padConfigureInput(1, HidNpadStyleSet_NpadStandard);
    PadState pad;
    padInitializeDefault(&pad);

    bsnx_info info;
    bsnx_info_defaults(&info);
    static char report[1536], log[512], out[256], status[400], popup[256];
    snprintf(out, sizeof out, "%s", BSNX_DEFAULT_OUT);
    probe_system(&info, report, sizeof report);

    migrate_config();
    bsnx_recover(BSNX_CONFIG_PATH);       /* before a default one would take its place */
    if (!bsnx_file_exists(BSNX_CONFIG_PATH) && write_default_config())
        snprintf(status, sizeof status, "could not create config.ini");
    FILE *cf = fopen(BSNX_CONFIG_PATH, "r");
    int problems = 0;
    if (cf) { problems = bsnx_config_apply(cf, &info, out, sizeof out, log, sizeof log); fclose(cf); }
    else if (!status[0]) snprintf(status, sizeof status, "could not read config.ini");
    if (problems) snprintf(status, sizeof status, "config.ini has problems, press Y");
    bsnx_compose_lines(&info);
    /* bring an installed module up to date after an app update; installing and enabling it is Save's job */
    if (bsnx_file_exists(MODULE_EXEFS)) module_copy();

    Framebuffer fb;
    if (R_FAILED(framebufferCreate(&fb, nwindowGetDefault(), BSNX_W, BSNX_H, PIXEL_FORMAT_RGBA_8888, 2))) return 1;
    if (R_FAILED(framebufferMakeLinear(&fb))) { framebufferClose(&fb); return 1; }

    ui_state ui = {0};
    ui.report = report; ui.log = log; ui.status = status;
    bsnx_recover(out);
    bsnx_recover(BSNX_HEKATE_INI);
    load_hekate(&ui, out);
    int redraw = 1, full = 0, present_left = 2;
    AppletFocusState last_focus = appletGetFocusState();
    const u64 WATCH_BTNS = HidNpadButton_A | HidNpadButton_B | HidNpadButton_X | HidNpadButton_Y |
                           HidNpadButton_Plus | HidNpadButton_AnyUp | HidNpadButton_AnyDown |
                           HidNpadButton_AnyLeft | HidNpadButton_AnyRight;
    int quit = 0;
    while (!quit && appletMainLoop()) {
        AppletFocusState focus = appletGetFocusState();
        if (focus != last_focus) {
            last_focus = focus;
            if (focus == AppletFocusState_InFocus) present_left = 2;   /* refresh swapchain after HOME/sleep */
        }
        padUpdate(&pad);
        u64 down = padGetButtonsDown(&pad) & WATCH_BTNS;
        int do_save = 0, do_restore = 0, no_delay = 0, do_check = 0, do_update = 0, do_reboot = 0;
        if (down) redraw = 1;
        if (full) {
            if (down & (HidNpadButton_B | HidNpadButton_X)) full = 0;
            else if (down & HidNpadButton_AnyRight) ui.full_view = (ui.full_view + 1) % 3;
            else if (down & HidNpadButton_AnyLeft)  ui.full_view = (ui.full_view + 2) % 3;
        }
        else if (ui.info_page) { if (down & (HidNpadButton_B | HidNpadButton_Y)) ui.info_page = 0; }
        else if (ui.popup) {
            if (down & HidNpadButton_A) do_reboot = 1;
            if (down & (HidNpadButton_A | HidNpadButton_B)) ui.popup = NULL;
        }
        else if (ui.ask_exit)  { if (down & HidNpadButton_A) break; if (down & HidNpadButton_B) ui.ask_exit = 0; }
        else if (ui.ask_restore) {
            no_delay = (down & HidNpadButton_Y) && !(down & (HidNpadButton_A | HidNpadButton_B)) && ui.hk.state == BSNX_HK_OK;
            do_restore = (down & HidNpadButton_A) || no_delay;
            if (do_restore || (down & HidNpadButton_B)) ui.ask_restore = 0;
        }
        else if (ui.ask_update) {
            if (down & HidNpadButton_A) do_update = 1;
            if (down & (HidNpadButton_A | HidNpadButton_B)) ui.ask_update = 0;
        }
        else {
            /* the same controls in both layouts */
            int step = (down & HidNpadButton_AnyRight) ? 1 : (down & HidNpadButton_AnyLeft) ? -1 : 0;
            int move = (down & HidNpadButton_AnyDown) ? 1 : (down & HidNpadButton_AnyUp) ? -1 : 0;
            if (move) step = 0;    /* a diagonal push of the stick must not change the next row */
            ui_change(&info, &ui, step, move);
            if (down & HidNpadButton_A) {
                int act = ui_press_a(&info, &ui);
                if (act == UI_ACT_SAVE)    do_save = 1;
                if (act == UI_ACT_RESTORE) ui.ask_restore = 1;   /* asks first, saves nothing */
                if (act == UI_ACT_UPDATE)  do_check = 1;
            }
            if (down & HidNpadButton_X) { full = 1; ui.full_view = 0; }
            if (down & HidNpadButton_Y) ui.info_page = 1;
            if (down & HidNpadButton_Plus) { if (!ui.dirty) break; ui.ask_exit = 1; }
            if (down & HidNpadButton_B) ui.ask_exit = 1;     /* B always asks: easy to hit by mistake */
        }

        if (redraw) {
            if (!today(&ui.year, &ui.month, &ui.day)) ui.year = 0;
            if (do_save) {
                int was_installed = ui.installed;
                ui.dirty = 0;
                busy(&fb, &info, &ui, status, sizeof status, "Saving...");
                appletLockExit();                  /* HOME -> close waits for the writes */
                int rc = save(&info, &ui, out, status, sizeof status); /* reuses g_fb, redrawn below */
                appletUnlockExit();
                refresh_state(&ui, out);
                if (rc < 0) { ui.info_page = 1; ui.dirty = 1; }   /* error: keep unsaved state */
                else {
                    if (rc > 0) ui.info_page = 1;                 /* warning: full details first */
                    saved_text(popup, sizeof popup, &ui, was_installed, rc > 0);
                    ui.popup = popup;
                    padUpdate(&pad);      /* a button pressed while saving must not answer the popup */
                }
            }
            if (do_restore) {
                appletLockExit();
                int rc = restore(&info, &ui, out, no_delay, status, sizeof status);   /* unsaved picture settings stay unsaved */
                appletUnlockExit();
                ui.row = UI_SAVE;                                 /* lands on Install */
                if (rc < 0) ui.info_page = 1;
                else {
                    ui.popup = status;
                    padUpdate(&pad);
                }
            }
            if (do_check) {
                if (!self) {
                    snprintf(status, sizeof status, "Start BGH from hbmenu to update.");
                    if (ui.dirty) ui.info_page = 1;    /* the main screen hides the status while unsaved */
                }
                else {
                    busy(&fb, &info, &ui, status, sizeof status, "Checking for update...");
                    int rc = bsnx_update_check(ui.new_version, sizeof ui.new_version, status, sizeof status);
                    if (rc > 0) ui.ask_update = 1;
                    else if (rc < 0 || ui.dirty) ui.info_page = 1;
                    padUpdate(&pad);      /* a button pressed while waiting must not answer the popup */
                }
            }
            if (do_reboot) {
                busy(&fb, &info, &ui, status, sizeof status, "Rebooting...");
                if (bsnx_reboot()) {
                    snprintf(status, sizeof status, "Reboot failed. Use the power menu.");
                    if (ui.dirty) ui.info_page = 1;
                }
            }
            if (do_update) {
                busy(&fb, &info, &ui, status, sizeof status, "Downloading update...");
                int rc = bsnx_update_install(ui.new_version, self, status, sizeof status);
                char args[320];
                snprintf(args, sizeof args, "\"%s\"", self);
                if (rc) ui.info_page = 1;
                else if (envHasNextLoad() && R_SUCCEEDED(envSetNextLoad(self, args))) quit = 1;   /* start the new one */
                else snprintf(status, sizeof status, "Updated. Start BGH again.");
            }
            refresh_state(&ui, out);
            if (full) ui_draw_full(&info, &ui, g_fb);
            else ui_draw(&info, &ui, g_fb, g_scratch);
            redraw = 0;
            present_left = 2;                                      /* update both swapchain buffers */
        }

        if (present_left > 0) {
            present(&fb, g_fb);
            present_left--;
        } else {
            svcSleepThread(16000000ULL);                           /* idle at ~60 Hz polling without 220 MB/s copies */
        }
    }
    framebufferClose(&fb);
    return 0;
}
