#include "release.h"
#include <ctype.h>
#include <stdio.h>
#include <string.h>

static int parse(const char *s, int v[3]) {
    for (int i = 0; i < 3; i++) {
        int digits = 0;
        for (v[i] = 0; isdigit((unsigned char)*s) && digits < 6; s++, digits++) v[i] = v[i] * 10 + (*s - '0');
        if (!digits || digits > 5 || *s != (i < 2 ? '.' : 0)) return -1;
        if (i < 2) s++;
    }
    return 0;
}

int bsnx_version_newer(const char *a, const char *b) {
    int x[3], y[3];
    if (parse(a, x) || parse(b, y)) return 0;
    for (int i = 0; i < 3; i++)
        if (x[i] != y[i]) return x[i] > y[i];
    return 0;
}

int bsnx_version_from_url(const char *url, const char *releases, char *out, size_t n) {
    char prefix[200];
    int v[3], w = snprintf(prefix, sizeof prefix, "%s/tag/v", releases);
    if (w < 0 || (size_t)w >= sizeof prefix || strncmp(url, prefix, (size_t)w)) return -1;
    url += w;
    if (parse(url, v) || strlen(url) >= n) return -1;
    snprintf(out, n, "%s", url);
    return 0;
}

static int hex(char c) {
    if (c >= '0' && c <= '9') return c - '0';
    c |= 32;
    return c >= 'a' && c <= 'f' ? c - 'a' + 10 : -1;
}

int bsnx_parse_sha256(const char *text, size_t len, unsigned char out[32]) {
    if (len < 64) return -1;
    for (int i = 0; i < 32; i++) {
        int hi = hex(text[2 * i]), lo = hex(text[2 * i + 1]);
        if (hi < 0 || lo < 0) return -1;
        out[i] = (unsigned char)(hi << 4 | lo);
    }
    return len == 64 || isspace((unsigned char)text[64]) ? 0 : -1;
}
