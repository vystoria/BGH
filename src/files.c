#include "files.h"
#include <stdio.h>
#include <string.h>
#include <sys/stat.h>

int bsnx_file_exists(const char *p) { struct stat st; return stat(p, &st) == 0; }

int bsnx_is_own_bmp(const char *path) {
    unsigned char h[10];
    FILE *f = fopen(path, "rb");
    if (!f) return 0;
    int own = fread(h, 1, sizeof h, f) == sizeof h && !memcmp(h, "BM", 2) && !memcmp(h + 6, "BSNX", 4);
    fclose(f);
    return own;
}

/* static: the module has a small stack and one thread */
static unsigned char g_a[16 * 1024], g_b[16 * 1024];

int bsnx_same_file(const char *a, const char *b) {
    FILE *fa = fopen(a, "rb"), *fb = fopen(b, "rb");
    int same = fa && fb;
    while (same) {
        size_t na = fread(g_a, 1, sizeof g_a, fa), nb = fread(g_b, 1, sizeof g_b, fb);
        if (na != nb || memcmp(g_a, g_b, na)) same = 0;
        else if (na < sizeof g_a) { same = !ferror(fa) && !ferror(fb); break; }
    }
    if (fa) fclose(fa);
    if (fb) fclose(fb);
    return same;
}

int bsnx_replace_file(const char *tmp, const char *dst) {
    char old[320];
    snprintf(old, sizeof old, "%s.old", dst);
    remove(old);
    if (bsnx_file_exists(dst) && rename(dst, old) != 0) return -1;
    if (rename(tmp, dst) != 0) {
        if (bsnx_file_exists(old)) rename(old, dst);    /* put the previous file back */
        return -1;
    }
    remove(old);
    return 0;
}

int bsnx_copy_file(const char *src, const char *dst) {
    char tmp[320];
    snprintf(tmp, sizeof tmp, "%s.tmp", dst);
    FILE *in = fopen(src, "rb");
    if (!in) return -1;
    FILE *out = fopen(tmp, "wb");
    if (!out) { fclose(in); return -1; }
    int bad = 0;
    size_t n;
    while ((n = fread(g_a, 1, sizeof g_a, in)) > 0)
        if (fwrite(g_a, 1, n, out) != n) { bad = 1; break; }
    if (ferror(in)) bad = 1;
    fclose(in);
    if (fclose(out) != 0) bad = 1;
    if (!bad && bsnx_replace_file(tmp, dst) == 0) return 0;
    remove(tmp);
    return -1;
}

int bsnx_keep_foreign(const char *path) {
    char bak[320];
    if (!bsnx_file_exists(path) || bsnx_is_own_bmp(path)) return 0;
    for (int i = 1; i <= 99; i++) {
        if (i == 1) snprintf(bak, sizeof bak, "%s.bak", path);
        else        snprintf(bak, sizeof bak, "%s.bak%d", path, i);
        if (!bsnx_file_exists(bak)) return rename(path, bak) ? -1 : 0;
    }
    return -1;
}
