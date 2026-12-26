#include "hekate.h"
#include "files.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#define INI_MAX  (64 * 1024)   /* a real hekate_ipl.ini is a few hundred bytes */
#define LINE_MAX_ 512          /* hekate's line buffer */

enum { L_SECTION, L_BREAK, L_KEY };

typedef struct {
    char   text[LINE_MAX_];    /* as hekate sees it: no CR, no newline */
    size_t next;               /* offset of the following line */
    int    kind, complete;     /* complete: ends with a newline or at the end of the file */
} ini_line;

typedef struct {
    int    has_config, autoboot, autoboot_list;
    int    has_global, global, has_entry, entry;   /* bootwait= in [config] / in the auto boot entry */
} ini_scan;

static void read_line(const char *src, size_t len, size_t pos, ini_line *l) {
    size_t n = 0;
    int newline = 0;
    while (pos < len && n < LINE_MAX_ - 1 && !newline) {
        char c = src[pos++];
        if (c == '\r') continue;
        l->text[n++] = c;
        newline = c == '\n';
    }
    l->text[n] = 0;
    l->next = pos;
    l->complete = newline || pos == len;
    if (n > 2 && l->text[0] == '[') l->kind = L_SECTION;
    else if ((n > 1 && l->text[0] == '{') || (n > 2 && l->text[0] == '#') || n < 2) l->kind = L_BREAK;
    else l->kind = L_KEY;
    if (newline) l->text[n - 1] = 0;
}

/* value of "key=value" if the line has exactly this key. A bare "key" counts too: hekate takes it
 * as the key and reads whatever is left in its buffer as the value. */
static const char *value_of(const char *line, const char *key) {
    size_t n = strlen(key);
    if (strncmp(line, key, n)) return NULL;
    return line[n] == '=' ? line + n + 1 : line[n] == 0 ? line + n : NULL;
}

static int number(const char *v) { return (int)strtol(v, NULL, 10); }

/* Walks the file as hekate's auto boot does. With out != NULL it also writes a copy in which the
 * bootwait lines that count are set to 'seconds' ('known' is the result of an earlier read-only walk).
 * Returns the number of bytes written to out, or -1 if a line cannot be rewritten safely. */
static long walk(const char *src, size_t len, ini_scan *s, const ini_scan *known, int seconds, char *out) {
    enum { OTHER, CONFIG, ENTRY } in = OTHER;
    int section = 0;
    size_t o = 0;
    ini_line l;
    memset(s, 0, sizeof *s);
    for (size_t pos = 0; pos < len; pos = l.next) {
        read_line(src, len, pos, &l);
        size_t raw = l.next - pos;
        const char *v = NULL;
        int add_global = 0, replace = 0;

        if (l.kind == L_SECTION) {
            char *end = strchr(l.text, ']');
            if (end) *end = 0;
            if (!s->has_config && !strcmp(l.text + 1, "config")) {
                s->has_config = 1;
                in = CONFIG;
                add_global = out && !known->has_global;
            } else {
                in = s->has_config && !s->autoboot_list && s->autoboot && section == s->autoboot ? ENTRY : OTHER;
            }
            section++;
        } else if (l.kind == L_BREAK) {
            in = OTHER;
        } else if (in != OTHER) {
            if ((v = value_of(l.text, "bootwait")) != NULL) {
                if (in == CONFIG) { s->has_global = 1; s->global = number(v); }
                else              { s->has_entry = 1;  s->entry = number(v); }
                replace = out != NULL;
            } else if (in == CONFIG && (v = value_of(l.text, "autoboot")) != NULL) {
                s->autoboot = number(v);
            } else if (in == CONFIG && (v = value_of(l.text, "autoboot_list")) != NULL) {
                s->autoboot_list = number(v);
            }
        }

        if (!out) continue;
        const char *eol = raw >= 2 && src[l.next - 2] == '\r' && src[l.next - 1] == '\n' ? "\r\n" : "\n";
        if (replace) {
            if (!l.complete) return -1;
            int has_eol = src[l.next - 1] == '\n';
            o += (size_t)sprintf(out + o, "bootwait=%d%s", seconds, has_eol ? eol : "");
        } else {
            memcpy(out + o, src + pos, raw);
            o += raw;
        }
        if (add_global) {   /* right after the header, where hekate is sure to read it */
            if (!l.complete) return -1;
            if (src[l.next - 1] != '\n') out[o++] = '\n';
            o += (size_t)sprintf(out + o, "bootwait=%d%s", seconds, eol);
        }
    }
    return (long)o;
}

/* Whole file in a malloc'ed buffer. Returns BSNX_HK_OK, BSNX_HK_NO_FILE or BSNX_HK_UNREADABLE. */
static int load(const char *path, char **data, size_t *len) {
    *data = NULL;
    if (!bsnx_file_exists(path)) return BSNX_HK_NO_FILE;
    FILE *f = fopen(path, "rb");
    if (!f) return BSNX_HK_UNREADABLE;
    char *buf = (char *)malloc(INI_MAX + 1);
    size_t n = buf ? fread(buf, 1, INI_MAX + 1, f) : 0;
    int bad = !buf || ferror(f) || n > INI_MAX || memchr(buf, 0, n) != NULL;   /* NUL: not a text file */
    fclose(f);
    if (bad) { free(buf); return BSNX_HK_UNREADABLE; }
    *data = buf;
    *len = n;
    return BSNX_HK_OK;
}

static int effective(const ini_scan *s) {
    int d = s->has_entry ? s->entry : s->has_global ? s->global : BSNX_DELAY_MIN;   /* 3 is hekate's default */
    return d < 0 || d > HEKATE_WAIT_MAX ? 3 : d;
}

void bsnx_hekate_read(const char *path, bsnx_hekate *h) {
    char *data;
    size_t len = 0;
    ini_scan s;
    memset(h, 0, sizeof *h);
    h->state = load(path, &data, &len);
    if (h->state != BSNX_HK_OK) return;
    walk(data, len, &s, NULL, 0, NULL);
    free(data);
    if (!s.has_config) { h->state = BSNX_HK_NO_CONFIG; return; }
    h->delay = effective(&s);
    h->autoboot = s.autoboot != 0;
    h->autoboot_list = s.autoboot_list != 0;
}

/* any value hekate accepts, so that an undo can bring back 0 */
static int write_delay(const char *path, int seconds) {
    char tmp[320], bak[320], *data = NULL, *out = NULL, *back = NULL;
    size_t len = 0, back_len = 0;
    ini_scan before, after;
    int rc = -1;

    if (seconds < 0 || seconds > HEKATE_WAIT_MAX) return -1;
    int a = snprintf(tmp, sizeof tmp, "%s.tmp", path), b = snprintf(bak, sizeof bak, "%s.bgh.bak", path);
    if (a < 0 || (size_t)a >= sizeof tmp || b < 0 || (size_t)b >= sizeof bak) return -1;
    if (load(path, &data, &len) != BSNX_HK_OK) return -1;
    walk(data, len, &before, NULL, 0, NULL);
    if (!before.has_config) goto done;

    /* a rewritten line grows by 3 bytes at most and is at least 9 bytes long, plus one inserted line */
    out = (char *)malloc(len * 2 + 64);
    if (!out) goto done;
    long n = walk(data, len, &after, &before, seconds, out);
    if (n < 0) goto done;
    walk(out, (size_t)n, &after, NULL, 0, NULL);
    if (!after.has_config || effective(&after) != seconds || after.autoboot != before.autoboot ||
        after.autoboot_list != before.autoboot_list) goto done;
    if ((size_t)n == len && !memcmp(out, data, len)) { rc = 0; goto done; }

    if (bsnx_copy_file(path, bak)) goto done;
    FILE *f = fopen(tmp, "wb");
    if (!f) goto done;
    int bad = fwrite(out, 1, (size_t)n, f) != (size_t)n;
    if (fclose(f) != 0) bad = 1;
    /* read it back before the real file is touched */
    if (!bad) bad = load(tmp, &back, &back_len) != BSNX_HK_OK || back_len != (size_t)n || memcmp(back, out, back_len);
    if (bad || bsnx_replace_file(tmp, path)) { remove(tmp); goto done; }
    rc = 0;
done:
    free(data);
    free(out);
    free(back);
    return rc;
}

/* memo: the delay before the app's first change, and the one the app set last */
static int memo_read(const char *memo, int *before, int *set) {
    FILE *f = fopen(memo, "r");
    if (!f) return 0;
    int ok = fscanf(f, "before=%d set=%d", before, set) == 2;
    fclose(f);
    return ok;
}

static int memo_write(const char *memo, int before, int set) {
    FILE *f = fopen(memo, "w");
    if (!f) return -1;
    int bad = fprintf(f, "before=%d\nset=%d\n", before, set) < 0;
    if (fclose(f) != 0) bad = 1;
    return bad ? -1 : 0;
}

int bsnx_hekate_set_delay(const char *path, const char *memo, int seconds) {
    bsnx_hekate h;
    int before = 0, set = 0;
    if (seconds < BSNX_DELAY_MIN || seconds > BSNX_DELAY_MAX) return -1;
    bsnx_hekate_read(path, &h);
    if (h.state != BSNX_HK_OK) return -1;
    if (h.delay == seconds) return write_delay(path, seconds);

    int had = memo_read(memo, &before, &set), old_before = before, old_set = set;
    if (!had || set != h.delay) before = h.delay;   /* first change, or changed elsewhere since */
    if (memo_write(memo, before, seconds)) return -1;   /* no change without a way back */
    if (write_delay(path, seconds)) {
        if (had) memo_write(memo, old_before, old_set);
        else remove(memo);
        return -1;
    }
    return 0;
}

int bsnx_hekate_restore_delay(const char *path, const char *memo, int *seconds) {
    bsnx_hekate h;
    int before, set;
    if (!memo_read(memo, &before, &set)) return 0;
    bsnx_hekate_read(path, &h);
    if (h.state != BSNX_HK_OK) return -1;
    int undo = h.delay == set && before != set;
    if (undo && write_delay(path, before)) return -1;
    remove(memo);
    if (undo) *seconds = before;
    return undo;
}

void bsnx_hekate_recover(const char *path) {
    char old[320];
    int w = snprintf(old, sizeof old, "%s.old", path);
    if (w < 0 || (size_t)w >= sizeof old) return;
    if (!bsnx_file_exists(path) && bsnx_file_exists(old)) rename(old, path);
}

int bsnx_delay_step(int delay, int original, int step) {
    static const int OPT[] = {3, 4, 5, 6};
    int list[sizeof OPT / sizeof OPT[0] + 1], n = 0, at = 0, placed = 0;
    for (size_t i = 0; i < sizeof OPT / sizeof OPT[0]; i++) {
        if (!placed && original <= OPT[i]) {
            if (original < OPT[i]) list[n++] = original;
            placed = 1;
        }
        list[n++] = OPT[i];
    }
    if (!placed) list[n++] = original;
    for (int i = 0; i < n; i++) if (list[i] == delay) at = i;
    return list[(at + n + (step > 0 ? 1 : step < 0 ? -1 : 0)) % n];
}
