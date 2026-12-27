/* Host test for src/release.c and the skip-unchanged / prune helpers. */
#include "../src/release.h"
#include "../src/render.h"
#include <assert.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/stat.h>
#include <unistd.h>

static uint32_t fb[BSNX_W * BSNX_H];

static void picture(const char *p) {
    FILE *f = fopen(p, "wb");
    assert(f && !bsnx_write_bootlogo_bmp(f, fb) && !fclose(f));
}

int main(void) {
    char v[16];
    unsigned char sum[32];
    const char *r = "https://github.com/vystoria/BGH/releases";

    assert(bsnx_version_newer("1.7.0", "1.6.0") && bsnx_version_newer("1.10.0", "1.9.9"));
    assert(!bsnx_version_newer("1.7.0", "1.7.0") && !bsnx_version_newer("1.6.0", "1.7.0"));
    assert(!bsnx_version_newer("2", "1.0.0") && !bsnx_version_newer("2.0.0-rc1", "1.0.0"));
    assert(!bsnx_version_from_url("https://github.com/vystoria/BGH/releases/tag/v1.7.0", r, v, sizeof v));
    assert(!strcmp(v, "1.7.0"));
    assert(bsnx_version_from_url(r, r, v, sizeof v));
    assert(bsnx_version_from_url("https://example.com/releases/tag/v9.9.9", r, v, sizeof v));
    assert(bsnx_version_from_url("https://github.com/vystoria/BGH/releases/tag/v1.7.0/../x", r, v, sizeof v));
    const char *hex = "00ff10abABcdef0000000000000000000000000000000000000000000000000f  BGH.nro\n";
    assert(!bsnx_parse_sha256(hex, strlen(hex), sum) && sum[1] == 0xff && sum[4] == 0xab && sum[31] == 0x0f);
    assert(bsnx_parse_sha256(hex, 63, sum) && bsnx_parse_sha256("zz", 2, sum));

    char dir[] = "reltestXXXXXX";
    assert(mkdtemp(dir) && !chdir(dir));
    for (int i = 0; i < BSNX_W * BSNX_H; i++) fb[i] = 0xFF000000u | (uint32_t)i;
    picture("a.bmp");
    assert(bsnx_bootlogo_matches("a.bmp", fb) && !bsnx_bootlogo_matches("none.bmp", fb));
    fb[12345] ^= 1;
    assert(!bsnx_bootlogo_matches("a.bmp", fb));

    assert(!mkdir("auto", 0777));
    picture("auto/normal.bmp"); picture("auto/newyear-2026.bmp"); picture("auto/newyear-2027.bmp");
    picture("auto/newyear-2028.bmp"); picture("auto/newyear-2031.bmp");
    hol_prune_pictures("auto", 2027, 2);
    assert(bsnx_file_exists("auto/normal.bmp") && !bsnx_file_exists("auto/newyear-2026.bmp"));
    assert(bsnx_file_exists("auto/newyear-2027.bmp") && bsnx_file_exists("auto/newyear-2028.bmp"));
    assert(!bsnx_file_exists("auto/newyear-2031.bmp"));
    FILE *f = fopen("auto/halloween.bmp", "wb");      /* not ours: must stay */
    assert(f && fputs("mine", f) >= 0 && !fclose(f));
    hol_prune_pictures("auto", 0, 0);
    assert(bsnx_file_exists("auto/halloween.bmp") && !bsnx_file_exists("auto/normal.bmp"));
    assert(!bsnx_file_exists("auto/newyear-2027.bmp"));
    remove("auto/halloween.bmp"); rmdir("auto"); remove("a.bmp");
    assert(!chdir("..") && !rmdir(dir));
    puts("release_test OK");
    return 0;
}
