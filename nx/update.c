#include <switch.h>
#include <curl/curl.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "update.h"
#include "release.h"
#include "files.h"
#include "ui.h"                /* BSNX_VERSION */

#ifndef BSNX_RELEASES          /* overridden only to test on a PC */
#define BSNX_RELEASES  "https://github.com/vystoria/BGH/releases"
#define BSNX_PROTOCOLS CURLPROTO_HTTPS
#endif
#define NRO_MAX (8 * 1024 * 1024)

#define UPDATE_LOG BSNX_APP_DIR "/update.log"     /* what curl saw during the last check and download */

static FILE *g_log;
static u64 g_log_start;

typedef struct { unsigned char *data; size_t len, cap; } blob;

static size_t collect(char *p, size_t size, size_t n, void *user) {
    blob *b = (blob *)user;
    size_t c = size * n;
    if (c > b->cap - b->len) return 0;         /* too big: curl stops with an error */
    memcpy(b->data + b->len, p, c);
    b->len += c;
    return c;
}

/* curl's own notes and the headers, with the time since the start; the data itself is left out */
static int trace(CURL *c, curl_infotype type, char *data, size_t size, void *user) {
    (void)c; (void)user;
    const char *mark = type == CURLINFO_TEXT ? "*" : type == CURLINFO_HEADER_IN ? "<"
                     : type == CURLINFO_HEADER_OUT ? ">" : NULL;
    if (!mark || !g_log) return 0;
    unsigned ms = (unsigned)(armTicksToNs(armGetSystemTick() - g_log_start) / 1000000u);
    fprintf(g_log, "%6u ms %s %.*s", ms, mark, (int)size, data);
    if (!size || data[size - 1] != '\n') fputc('\n', g_log);
    fflush(g_log);
    return 0;
}

static int net_start(const char *mode, char *msg, size_t msz) {
    if (R_SUCCEEDED(socketInitializeDefault())) {
        if (!curl_global_init(CURL_GLOBAL_DEFAULT)) {
            g_log = fopen(UPDATE_LOG, mode);
            g_log_start = armGetSystemTick();
            if (g_log) fprintf(g_log, "BGH %s, %s\n", BSNX_VERSION, curl_version());
            return 0;
        }
        socketExit();
    }
    snprintf(msg, msz, "Network is not available.");
    return -1;
}

static void net_stop(void) {
    if (g_log) fclose(g_log);
    g_log = NULL;
    curl_global_cleanup();
    socketExit();
}

/* certificate and host name checks stay at curl's defaults (on) */
static CURL *request(const char *url, char *err) {
    CURL *c = curl_easy_init();
    if (!c) return NULL;
    err[0] = 0;
    curl_easy_setopt(c, CURLOPT_URL, url);
    curl_easy_setopt(c, CURLOPT_USERAGENT, "BGH/" BSNX_VERSION);
    curl_easy_setopt(c, CURLOPT_PROTOCOLS, (long)(BSNX_PROTOCOLS));
    curl_easy_setopt(c, CURLOPT_REDIR_PROTOCOLS, (long)(BSNX_PROTOCOLS));
    curl_easy_setopt(c, CURLOPT_CONNECTTIMEOUT, 30L);
    curl_easy_setopt(c, CURLOPT_TIMEOUT, 120L);
    curl_easy_setopt(c, CURLOPT_LOW_SPEED_LIMIT, 100L);   /* stalled: under 100 B/s for 30 s */
    curl_easy_setopt(c, CURLOPT_LOW_SPEED_TIME, 30L);
    curl_easy_setopt(c, CURLOPT_FAILONERROR, 1L);
    curl_easy_setopt(c, CURLOPT_ERRORBUFFER, err);
    curl_easy_setopt(c, CURLOPT_DEBUGFUNCTION, trace);
    curl_easy_setopt(c, CURLOPT_VERBOSE, 1L);
    return c;
}

int bsnx_update_check(char *version, size_t vn, char *msg, size_t msz) {
    char err[CURL_ERROR_SIZE];
    int rc = -1;
    if (net_start("w", msg, msz)) return -1;
    /* the redirect of /latest carries the tag, so no API and no JSON */
    CURL *c = request(BSNX_RELEASES "/latest", err);
    if (c) {
        curl_easy_setopt(c, CURLOPT_NOBODY, 1L);
        CURLcode r = curl_easy_perform(c);
        char *next = NULL;
        if (r == CURLE_OK) curl_easy_getinfo(c, CURLINFO_REDIRECT_URL, &next);
        if (r != CURLE_OK)
            snprintf(msg, msz, "Update check failed.\n%.70s", err[0] ? err : curl_easy_strerror(r));
        else if (!next || bsnx_version_from_url(next, BSNX_RELEASES, version, vn))
            snprintf(msg, msz, "Update check failed.\nUnexpected answer from GitHub.");
        else if (bsnx_version_newer(version, BSNX_VERSION)) {
            snprintf(msg, msz, "BGH %s is available.", version);
            rc = 1;
        } else {
            snprintf(msg, msz, "BGH is up to date.");
            rc = 0;
        }
        curl_easy_cleanup(c);
    } else snprintf(msg, msz, "Update check failed.");
    net_stop();
    return rc;
}

static int fetch(const char *version, const char *file, blob *b, char *msg, size_t msz) {
    char err[CURL_ERROR_SIZE], url[256];
    snprintf(url, sizeof url, "%s/download/v%s/%s", BSNX_RELEASES, version, file);
    CURL *c = request(url, err);
    if (!c) { snprintf(msg, msz, "Download failed."); return -1; }
    curl_easy_setopt(c, CURLOPT_FOLLOWLOCATION, 1L);
    curl_easy_setopt(c, CURLOPT_MAXREDIRS, 5L);
    curl_easy_setopt(c, CURLOPT_WRITEFUNCTION, collect);
    curl_easy_setopt(c, CURLOPT_WRITEDATA, b);
    CURLcode r = curl_easy_perform(c);
    if (r != CURLE_OK) snprintf(msg, msz, "Download failed.\n%.70s", err[0] ? err : curl_easy_strerror(r));
    curl_easy_cleanup(c);
    return r == CURLE_OK ? 0 : -1;
}

/* HOME -> close is held back only here: a download can be dropped at any moment, a half-done replace can't */
static int write_over(const char *self, const blob *b) {
    char tmp[320];
    int w = snprintf(tmp, sizeof tmp, "%s.update", self);
    if (w < 0 || (size_t)w >= sizeof tmp) return -1;
    FILE *f = fopen(tmp, "wb");
    if (!f) return -1;
    int bad = fwrite(b->data, 1, b->len, f) != b->len;
    if (fclose(f) != 0) bad = 1;
    if (!bad && !bsnx_replace_file(tmp, self)) return 0;
    remove(tmp);
    return -1;
}

int bsnx_update_install(const char *version, const char *self, char *msg, size_t msz) {
    unsigned char text[256], want[32], got[32];
    blob sum = { text, 0, sizeof text };
    blob nro = { (unsigned char *)malloc(NRO_MAX), 0, NRO_MAX };
    int rc = -1;
    if (!nro.data) { snprintf(msg, msz, "Not enough memory to update."); return -1; }
    if (net_start("a", msg, msz)) { free(nro.data); return -1; }
    int failed = fetch(version, "BGH.nro.sha256", &sum, msg, msz) || fetch(version, "BGH.nro", &nro, msg, msz);
    net_stop();
    if (!failed) {
        if (bsnx_parse_sha256((const char *)text, sum.len, want))
            snprintf(msg, msz, "Update failed.\nBad checksum file.");
        else {
            sha256CalculateHash(got, nro.data, nro.len);
            if (nro.len < 0x20 || memcmp(nro.data + 0x10, "NRO0", 4) || memcmp(got, want, sizeof got))
                snprintf(msg, msz, "Update failed.\nThe download is damaged.");
            else {
                appletLockExit();
                int bad = write_over(self, &nro);
                appletUnlockExit();
                if (bad) snprintf(msg, msz, "Update failed.\nCould not replace the program file.");
                else {
                    snprintf(msg, msz, "Updated to %s.", version);
                    rc = 0;
                }
            }
        }
    }
    free(nro.data);
    return rc;
}
