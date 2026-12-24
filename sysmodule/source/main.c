/*
 * Bootscreen holidays: a tiny Atmosphere background module. It runs once on every boot, checks the
 * date and puts the matching ready-made picture (prepared by the app) as the hekate boot logo, then exits.
 * The new picture is seen on the NEXT boot: hekate has already shown its logo by the time this runs.
 */
#include <switch.h>
#include <stdio.h>

#include "holiday.h"

u32 __nx_applet_type = AppletType_None;
u32 __nx_fs_num_sessions = 1;

#define HEAP_SIZE 0x40000
void __libnx_initheap(void) {
    static u8 heap[HEAP_SIZE];
    extern char *fake_heap_start, *fake_heap_end;
    fake_heap_start = (char *)heap;
    fake_heap_end = (char *)heap + sizeof heap;
}

/* A failure here must never stop the console from booting: track what initialized cleanly. */
static int g_fs_ok, g_sdmc_ok, g_time_ok, g_ready;

void __appInit(void) {
    if (R_FAILED(smInitialize())) return;
    if (R_SUCCEEDED(setsysInitialize())) {
        SetSysFirmwareVersion fw;
        if (R_SUCCEEDED(setsysGetFirmwareVersion(&fw))) hosversionSet(MAKEHOSVERSION(fw.major, fw.minor, fw.micro));
        setsysExit();
    }
    g_fs_ok = R_SUCCEEDED(fsInitialize());
    if (g_fs_ok) g_sdmc_ok = R_SUCCEEDED(fsdevMountSdmc());
    if (g_sdmc_ok) g_time_ok = R_SUCCEEDED(timeInitialize());
    g_ready = g_fs_ok && g_sdmc_ok && g_time_ok;
    smExit();
}

void __appExit(void) {
    if (g_time_ok) timeExit();
    if (g_sdmc_ok) fsdevUnmountAll();
    if (g_fs_ok) fsExit();
}

int main(int argc, char **argv) {
    (void)argc; (void)argv;
    if (!g_ready) return 0;

    u64 now = 0;
    TimeCalendarTime cal;
    TimeCalendarAdditionalInfo info;
    if (R_FAILED(timeGetCurrentTime(TimeType_UserSystemClock, &now))) return 0;
    if (R_FAILED(timeToCalendarTimeWithMyRule(now, &cal, &info))) return 0;
    if (cal.year < 2020 || cal.year > 2099) return 0;       /* clock not set or invalid */

    static hol_cfg cfg;
    static char out[256];
    hol_load_config(BSNX_CONFIG_PATH, &cfg, out, sizeof out);
    const char *result = hol_apply(&cfg, cal.year, cal.month, cal.day, BSNX_AUTO_DIR, out);

    FILE *f = fopen(BSNX_APP_DIR "/module.log", "w");       /* only the last boot, for troubleshooting */
    if (f) { fprintf(f, "%04u-%02u-%02u: %s\n", cal.year, cal.month, cal.day, result); fclose(f); }
    return 0;
}
