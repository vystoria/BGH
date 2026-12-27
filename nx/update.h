/* In-app update from GitHub Releases. Nothing here runs unless the user asks. */
#pragma once
#include <stddef.h>

/* Latest published release (pre-releases are not offered): 1 = newer than this build (version filled),
 * 0 = up to date, -1 = failed. msg gets the text to show. */
int bsnx_update_check(char *version, size_t vn, char *msg, size_t msz);
/* Downloads that release, checks its SHA-256 and replaces the .nro at 'self'. Returns 0 on success. */
int bsnx_update_install(const char *version, const char *self, char *msg, size_t msz);
