/* On Erista a plain reboot starts atmosphere/reboot_payload.bin, which by default is fusee: hekate and
 * its boot logo are skipped. So hekate's own payload is handed to Atmosphere first. On Mariko a plain
 * reboot goes through the modchip, the same way as a cold boot. */
#include <switch.h>
#include <stdio.h>

#include "reboot.h"

#define HEKATE_PAYLOAD "sdmc:/bootloader/update.bin"
#define PAYLOAD_MAX    0x24000                      /* what fits in IRAM */

static u8 g_payload[PAYLOAD_MAX + 1] __attribute__((aligned(0x1000)));

static int is_erista(void) {
    SetSysProductModel m = SetSysProductModel_Invalid;
    if (R_FAILED(setsysInitialize())) return 0;
    if (R_FAILED(setsysGetProductModel(&m))) m = SetSysProductModel_Invalid;
    setsysExit();
    return m == SetSysProductModel_Nx || m == SetSysProductModel_Copper;
}

/* Command 65001 of Atmosphere's "bpc:ams" port: what to start on the next reboot.
 * If anything fails here, the reboot is a plain one. */
static void set_payload(void) {
    FILE *f = fopen(HEKATE_PAYLOAD, "rb");
    if (!f) return;
    size_t n = fread(g_payload, 1, sizeof g_payload, f);
    int ok = !ferror(f) && n > 0 && n <= PAYLOAD_MAX;
    fclose(f);
    if (!ok) return;

    smExit();                                       /* needed to connect to the port */
    Handle h;
    if (R_SUCCEEDED(svcConnectToNamedPort(&h, "bpc:ams"))) {
        Service s;
        serviceCreate(&s, h);
        serviceDispatch(&s, 65001,
            .buffer_attrs = { SfBufferAttr_In | SfBufferAttr_HipcMapAlias },
            .buffers = { { g_payload, PAYLOAD_MAX } },
        );
        serviceClose(&s);
    }
    smInitialize();
}

int bsnx_reboot(void) {
    if (R_FAILED(spsmInitialize())) return -1;
    if (is_erista()) set_payload();
    Result rc = spsmShutdown(true);
    spsmExit();
    return R_SUCCEEDED(rc) ? 0 : -1;
}
