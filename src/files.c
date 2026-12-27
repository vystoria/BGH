#include "files.h"
#include <stdio.h>
#include <string.h>
#include <sys/stat.h>

static int is_regular_file(const char *p) {
    struct stat st;
    return stat(p, &st) == 0 && S_ISREG(st.st_mode);
}

int bsnx_file_exists(const char *p) {
    struct stat st;
    return p && stat(p, &st) == 0;
}

int bsnx_is_own_bmp(const char *path) {
    unsigned char h[10];
    if (!path || !is_regular_file(path)) return 0;
    FILE *f = fopen(path, "rb");
    if (!f) return 0;
    int own = fread(h, 1, sizeof h, f) == sizeof h && !memcmp(h, "BM", 2) && !memcmp(h + 6, "BSNX", 4);
    fclose(f);
    return own;
}

/* static: the module has a small stack and one thread */
static unsigned char g_a[16 * 1024], g_b[16 * 1024];

int bsnx_same_file(const char *a, const char *b) {
    struct stat sa, sb;
    if (!a || !b) return 0;
    if (stat(a, &sa) != 0 || stat(b, &sb) != 0) return 0;
    if (!S_ISREG(sa.st_mode) || !S_ISREG(sb.st_mode)) return 0;
    if (sa.st_size != sb.st_size) return 0;   /* fast reject without reading SD */

    FILE *fa = fopen(a, "rb"), *fb = fopen(b, "rb");
    int same = fa && fb;
    if (same) {
        setvbuf(fa, NULL, _IONBF, 0);         /* avoid double-buffering 16 KB reads */
        setvbuf(fb, NULL, _IONBF, 0);
    }
    while (same) {
        size_t na = fread(g_a, 1, sizeof g_a, fa), nb = fread(g_b, 1, sizeof g_b, fb);
        if (na != nb || memcmp(g_a, g_b, na)) same = 0;
        else if (na < sizeof g_a) { same = !ferror(fa) && !ferror(fb); break; }
    }
    if (fa) fclose(fa);
    if (fb) fclose(fb);
    return same;
}

/* our own suffix: "<file>.old" may be a backup somebody made by hand */
static int old_name(char *old, size_t n, const char *path) {
    int w = snprintf(old, n, "%s.bgh.old", path);
    return w < 0 || (size_t)w >= n ? -1 : 0;
}

void bsnx_recover(const char *path) {
    char old[320];
    if (!path || old_name(old, sizeof old, path)) return;
    if (!bsnx_file_exists(path) && bsnx_file_exists(old)) rename(old, path);
}

int bsnx_replace_file(const char *tmp, const char *dst) {
    char old[320];
    if (!tmp || !dst || !is_regular_file(tmp)) return -1;
    if (old_name(old, sizeof old, dst)) return -1;

    struct stat st;
    int dst_exists = (stat(dst, &st) == 0);
    if (dst_exists && !S_ISREG(st.st_mode)) return -1;   /* never overwrite/rename a directory */

    if (dst_exists) {
        remove(old);
        if (rename(dst, old) != 0) return -1;
    }
    if (rename(tmp, dst) != 0) {
        if (dst_exists && bsnx_file_exists(old)) rename(old, dst); /* put the previous file back */
        return -1;
    }
    if (dst_exists) remove(old);
    return 0;
}

int bsnx_copy_file(const char *src, const char *dst) {
    char tmp[320];
    if (!src || !dst) return -1;
    int w = snprintf(tmp, sizeof tmp, "%s.tmp", dst);
    if (w < 0 || (size_t)w >= sizeof tmp) return -1;

    FILE *in = fopen(src, "rb");
    if (!in) return -1;
    FILE *out = fopen(tmp, "wb");
    if (!out) { fclose(in); return -1; }
    setvbuf(in, NULL, _IONBF, 0);
    setvbuf(out, NULL, _IONBF, 0);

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

#define BAK_SLOTS 99

/* path.bak, path.bak2, ... */
static int bak_name(char *bak, size_t n, const char *path, int i) {
    int w = (i == 1) ? snprintf(bak, n, "%s.bak", path) : snprintf(bak, n, "%s.bak%d", path, i);
    return w < 0 || (size_t)w >= n ? -1 : 0;
}

int bsnx_keep_foreign(const char *path) {
    char bak[320];
    if (!path || !is_regular_file(path) || bsnx_is_own_bmp(path)) return 0;
    int newest = 0;
    for (int i = 1; i <= BAK_SLOTS; i++)
        if (!bak_name(bak, sizeof bak, path, i) && bsnx_file_exists(bak)) newest = i;
    /* after the newest one, so that the highest number is always the latest; gaps only when full */
    for (int i = newest < BAK_SLOTS ? newest + 1 : 1; i <= BAK_SLOTS; i++) {
        if (bak_name(bak, sizeof bak, path, i)) return -1;
        if (!bsnx_file_exists(bak)) return rename(path, bak) ? -1 : 0;
    }
    return -1;
}

int bsnx_restore_picture(const char *path) {
    char bak[320];
    if (!path) return -1;
    int exists = bsnx_file_exists(path);
    if (exists && !bsnx_is_own_bmp(path)) return BSNX_RESTORE_FOREIGN;
    for (int i = BAK_SLOTS; i >= 1; i--) {
        if (bak_name(bak, sizeof bak, path, i)) return -1;
        if (is_regular_file(bak) && !bsnx_is_own_bmp(bak))
            return bsnx_replace_file(bak, path) ? -1 : BSNX_RESTORE_OLD;
    }
    if (!exists) return BSNX_RESTORE_NOTHING;
    return remove(path) ? -1 : BSNX_RESTORE_REMOVED;
}
