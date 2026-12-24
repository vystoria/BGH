/* SD card file handling, pure C. FAT cannot rename over an existing file, hence the helpers.
 * Note: bsnx_same_file() and bsnx_copy_file() share static I/O buffers (single-threaded only). */
#pragma once

int  bsnx_file_exists(const char *path);
/* 1 if the file is a picture written by bsnx_write_bootlogo_bmp(), so it is not an original to back up. */
int  bsnx_is_own_bmp(const char *path);
int  bsnx_same_file(const char *a, const char *b);
/* Moves tmp over dst; the old dst survives if anything fails. Returns 0 on success. */
int  bsnx_replace_file(const char *tmp, const char *dst);
/* Copy to <dst>.tmp, then bsnx_replace_file(). Returns 0 on success. */
int  bsnx_copy_file(const char *src, const char *dst);
/* If path holds a regular file that is not ours, moves it to path.bak (then .bak2, .bak3 ...),
 * so that nobody's picture is ever thrown away. Returns 0 on success or if there was nothing to keep. */
int  bsnx_keep_foreign(const char *path);
