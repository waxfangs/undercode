/* UNDERCODE - saving (see keep.h) */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <errno.h>
#include <fcntl.h>
#include <unistd.h>
#include <time.h>
#include "keep.h"
#include "log.h"

typedef struct { Kept *k; int n, room; char path[300]; } List;
static List all, bin;
static char why[100];
static int top;                          /* the highest number ever given out */
static char buf[2 * CODE_MAX + 200];

static void sorry(void) { snprintf(why, sizeof(why), "%s", errno ? strerror(errno) : "card full"); }

static char *plain(const char *s)                /* \n and friends back into what they were */
{
    char *o = malloc(strlen(s) + 1), *p = o;
    if (!o) return NULL;
    for (; *s; s++) {
        if (*s == '\\' && s[1] && strchr("nt\\", s[1])) { s++; *p++ = *s == 'n' ? '\n' : *s == 't' ? '\t' : '\\'; }
        else *p++ = *s;
    }
    *p = 0;
    return o;
}
static int line_of(const Kept *k)
{
    int n = snprintf(buf, sizeof(buf), "%d\t%s\t%c\t", k->number, k->date, k->star ? '*' : '-');
    for (const char *s = k->code; *s && n < (int)sizeof(buf) - 4; s++) {
        if (*s == '\n' || *s == '\t' || *s == '\\') { buf[n++] = '\\'; buf[n++] = *s == '\n' ? 'n' : *s == '\t' ? 't' : '\\'; }
        else buf[n++] = *s;
    }
    buf[n++] = '\n'; buf[n] = 0;
    return n;
}
static int put(List *l, int at, const Kept *k)
{
    if (l->n == l->room) { int r = l->room ? l->room * 2 : 256; Kept *a = realloc(l->k, (size_t)r * sizeof(*a)); if (!a) return 0; l->k = a; l->room = r; }
    memmove(l->k + at + 1, l->k + at, (size_t)(l->n++ - at) * sizeof(Kept));
    l->k[at] = *k;
    return 1;
}
static Kept take(List *l, int at) { Kept k = l->k[at]; memmove(l->k + at, l->k + at + 1, (size_t)(--l->n - at) * sizeof(Kept)); return k; }

static void settle_folder(void)                  /* a new name has to reach the card too */
{
    char d[300]; snprintf(d, sizeof(d), "%s", all.path);
    char *s = strrchr(d, '/'); if (s) *s = 0; else strcpy(d, ".");
    int fd = open(d, O_RDONLY | O_DIRECTORY | O_CLOEXEC);
    if (fd >= 0) { fsync(fd); close(fd); }
}
/* the power went in the middle of a line? Close that line, so the next one starts clean */
static int mend(const char *path)
{
    int fd = open(path, O_RDWR | O_CREAT | O_CLOEXEC, 0644);
    if (fd < 0) { sorry(); nlog("%s: %s", path, why); return 0; }
    off_t end = lseek(fd, 0, SEEK_END);
    char c = '\n';
    if (end > 0 && pread(fd, &c, 1, end - 1) == 1 && c != '\n') { if (pwrite(fd, "\n", 1, end) != 1) nlog("couldn't mend the last line"); fsync(fd); }
    close(fd);
    return 1;
}
/* the whole file anew: written next to the old one, which it replaces in one go. Whenever the power goes, one of the two is there */
static int rewrite(const List *l)
{
    char tmp[320]; snprintf(tmp, sizeof(tmp), "%s.new", l->path);
    errno = 0;
    FILE *f = fopen(tmp, "w");
    int ok = f != NULL;
    for (int i = 0; i < l->n && ok; i++) { int n = line_of(&l->k[i]); ok = fwrite(buf, 1, (size_t)n, f) == (size_t)n; }
    if (f) { ok = ok && fflush(f) == 0 && fsync(fileno(f)) == 0; ok = fclose(f) == 0 && ok; }
    ok = ok && rename(tmp, l->path) == 0;
    if (!ok) { sorry(); unlink(tmp); return 0; }
    settle_folder();
    return 1;
}
/* adds a line to the end of a file. All of it is on the card, or none of it is in the file */
static int append(const List *l, const Kept *k)
{
    int n = line_of(k);
    errno = 0;
    int fd = open(l->path, O_WRONLY | O_APPEND | O_CREAT | O_CLOEXEC, 0644), ok;
    if (fd < 0) { sorry(); return 0; }
    off_t was = lseek(fd, 0, SEEK_END);
    ok = write(fd, buf, (size_t)n) == n && fsync(fd) == 0;
    if (!ok) { sorry(); if (ftruncate(fd, was)) nlog("couldn't take the half line back"); }
    close(fd);
    return ok;
}

/* returns 1 if it holds lines from an older version */
static int read_all(List *l)
{
    FILE *f = fopen(l->path, "r");
    char *s = NULL; size_t size = 0;
    int old = 0;
    while (f && getline(&s, &size, f) > 0) {
        Kept k; char *t[5]; int n = 0;
        memset(&k, 0, sizeof(k));
        s[strcspn(s, "\r\n")] = 0;
        t[n++] = s;
        for (char *p = s; *p && n < 5; p++) if (*p == '\t') { *p = 0; t[n++] = p + 1; }
        if (n < 4 || (k.number = atoi(t[0])) < 1 || !*t[n - 1]) continue;
        if (n == 5) old = 1;                     /* number, clock, seconds, date and time, code */
        snprintf(k.date, sizeof(k.date), "%.10s", n == 5 ? t[3] : t[1]);
        k.star = n == 4 && *t[2] == '*';
        if (k.number > top) top = k.number;
        if (!(k.code = plain(t[n - 1])) || !put(l, l->n, &k)) free(k.code);
    }
    free(s);
    if (f) fclose(f);
    return old;
}
static void empty(List *l) { for (int i = 0; i < l->n; i++) free(l->k[i].code); l->n = 0; }

int keep_open(const char *path, const char *wiped)
{
    empty(&all); empty(&bin);
    top = 0; why[0] = 0; errno = 0;
    snprintf(all.path, sizeof(all.path), "%s", path); snprintf(bin.path, sizeof(bin.path), "%s", wiped);
    int ok = mend(all.path), old, old_bin = 0;
    old = read_all(&all);
    if (access(bin.path, F_OK) == 0) { mend(bin.path); old_bin = read_all(&bin); }
    /* the power went in the middle of wiping or bringing back? Then it's in both: it wasn't wiped */
    for (int i = bin.n - 1; i >= 0; i--) for (int k = 0; k < all.n; k++) if (all.k[k].number == bin.k[i].number) { Kept x = take(&bin, i); free(x.code); old_bin = 1; break; }
    if (ok && old && rewrite(&all)) nlog("times of day taken out of %d scans", all.n);
    if (ok && old_bin) rewrite(&bin);
    settle_folder();
    return ok ? all.n : -1;
}

int keep_add(const Scan *s)
{
    Kept k;
    time_t t = time(NULL);
    struct tm tm;
    memset(&k, 0, sizeof(k));
    localtime_r(&t, &tm);
    strftime(k.date, sizeof(k.date), "%Y-%m-%d", &tm);
    k.number = top + 1; k.code = strdup(s->code);
    if (!k.code || !append(&all, &k)) { nlog("NOT saved: %s", why); free(k.code); return 0; }
    why[0] = 0;
    if (!put(&all, all.n, &k)) free(k.code);
    return ++top;
}

int keep_count(void) { return all.n; }
const Kept *keep_get(int i) { return i >= 0 && i < all.n ? &all.k[i] : NULL; }
int keep_seen(const char *code) { int n = 0; for (int i = 0; i < all.n; i++) n += !strcmp(all.k[i].code, code); return n; }
const char *keep_error(void) { return why; }

int keep_star(int i)
{
    if (i < 0 || i >= all.n) return 0;
    all.k[i].star ^= 1;
    if (rewrite(&all)) return 1;
    all.k[i].star ^= 1;
    return 0;
}
int keep_wipe(int i)
{
    if (i < 0 || i >= all.n || !append(&bin, &all.k[i])) return 0;
    Kept k = take(&all, i);
    if (!rewrite(&all)) { put(&all, i, &k); return 0; }
    if (!put(&bin, bin.n, &k)) free(k.code);
    return 1;
}
int keep_undo(void)
{
    if (!bin.n) return -1;
    Kept k = take(&bin, bin.n - 1);
    int at = all.n;
    while (at > 0 && all.k[at - 1].number > k.number) at--;
    if (!put(&all, at, &k)) { put(&bin, bin.n, &k); return -2; }
    if (!rewrite(&all)) { take(&all, at); put(&bin, bin.n, &k); return -2; }
    rewrite(&bin);
    return at;
}
