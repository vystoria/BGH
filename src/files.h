/* SD card file handling, pure C. FAT cannot rename over an existing file, hence the helpers.
 * Note: bsnx_same_file() and bsnx_copy_file() share static I/O buffers (single-threaded only). */
#pragma once

int  bsnx_file_exists(const char *path);
/* 1 if the file is a picture written by bsnx_write_bootlogo_bmp(), so it is not an original to back up. */
int  bsnx_is_own_bmp(const char *path);
int  bsnx_same_file(const char *a, const char *b);
/* Puts <path>.bgh.old back if a replace was cut off between its two renames. */
void bsnx_recover(const char *path);
/* Moves tmp over dst; the old dst survives if anything fails. Returns 0 on success. */
int  bsnx_replace_file(const char *tmp, const char *dst);
/* Copy to <dst>.tmp, then bsnx_replace_file(). Returns 0 on success. */
int  bsnx_copy_file(const char *src, const char *dst);
enum { BSNX_RESTORE_OLD, BSNX_RESTORE_REMOVED, BSNX_RESTORE_FOREIGN, BSNX_RESTORE_NOTHING };
/* Undoes bsnx_keep_foreign(): puts the newest backup back in place of our picture, or just removes our
 * picture if there is no backup. A picture that is not ours is never touched.
 * Returns one of BSNX_RESTORE_*, or -1 on failure. */
int  bsnx_restore_picture(const char *path);
/* If path holds a regular file that is not ours, moves it to path.bak (then .bak2, .bak3 ...),
 * so that nobody's picture is ever thrown away. Returns 0 on success or if there was nothing to keep. */
int  bsnx_keep_foreign(const char *path);
