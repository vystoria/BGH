/* Pure helpers of the in-app update, so they can be tested on a PC. */
#pragma once
#include <stddef.h>

/* 1 if version a ("x.y.z") is newer than b; 0 otherwise, also when either is malformed. */
int bsnx_version_newer(const char *a, const char *b);
/* "<releases>/tag/v1.7.0" -> "1.7.0". Returns 0 on success. */
int bsnx_version_from_url(const char *url, const char *releases, char *out, size_t n);
/* The 64 hex digits that start a .sha256 file. Returns 0 on success. */
int bsnx_parse_sha256(const char *text, size_t len, unsigned char out[32]);
