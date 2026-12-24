/* UNDERCODE - see codes.h */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "about.h"
#include "codes.h"
#include "keep.h"
#include "log.h"
#define VAULT "../WAND/"
static char **all; static int n, room;

static int find(const char *c) { for (int i = 0; i < n; i++) if (!strcmp(all[i], c)) return i; return -1; }
static void put(const char *c, int front)
{
    if (n == room) { int r = room ? room * 2 : 256; char **a = realloc(all, (size_t)r * sizeof(*a)); if (!a) return; all = a; room = r; }
    char *d = strdup(c);
    if (!d) return;
    if (front) { memmove(all + 1, all, (size_t)n * sizeof(*all)); all[0] = d; } else all[n] = d;
    n++;
}
void codes_open(void)
{
    int own = keep_open("scans.txt", "wiped.txt");
    for (int i = own - 1; i >= 0; i--) if (find(keep_get(i)->code) < 0) put(keep_get(i)->code, 0);
    int first = n, vault = 0;
    FILE *f = fopen(VAULT "scans.txt", "r");
    char *l = NULL; size_t z = 0;
    while (f && getline(&l, &z, f) > 0) {
        l[strcspn(l, "\r\n")] = 0;
        char *c = strrchr(l, '\t'), *o;          /* the code is always last */
        if (!c || !*++c || strlen(c) >= CODE_MAX) continue;
        char *s = o = c;
        for (; *s; s++) { if (*s == '\\' && s[1]) { s++; *o++ = *s == 'n' ? '\n' : *s == 't' ? '\t' : '\\'; } else *o++ = *s; }
        *o = 0;
        if (find(c) < 0) { put(c, 0); vault++; }
    }
    free(l);
    if (f) fclose(f);
    for (int a = first, b = n - 1; a < b; a++, b--) { char *t = all[a]; all[a] = all[b]; all[b] = t; }      /* newest first */
    nlog("codes: %d of our own, %d from the vault", first, vault);
}
int codes_count(void) { return n; }
const char *codes_get(int i) { return i >= 0 && i < n ? all[i] : NULL; }
int codes_add(const char *code)
{
    static Scan s;
    int i = find(code);
    if (i >= 0 && keep_seen(code)) return i;
    snprintf(s.code, sizeof(s.code), "%s", code);
    int ok = keep_add(&s);
    if (i < 0) { put(code, 1); i = 0; }
    return ok ? i : -1;
}
static void clean(char *s) { for (; *s; s++) if (*s < 32 || *s > 126) *s = ' '; }
void codes_about(const char *code, char *title, int tn, char *more, int mn)
{
    About a; about(code, &a);
    snprintf(title, (size_t)tn, "%.60s", code); clean(title);
    char k[24]; snprintf(k, sizeof(k), "%s", a.kind);
    for (char *c = k; *c; c++) if (*c >= 'A' && *c <= 'Z') *c += 32;
    snprintf(more, (size_t)mn, "%s, %s", k, a.more); clean(more);
    FILE *f = a.look ? fopen(VAULT "names.txt", "r") : NULL;      /* does the vault know what it's called? */
    char l[600]; size_t len = strlen(code);
    while (f && fgets(l, sizeof(l), f)) if (!strncmp(l, code, len) && l[len] == '\t') {
        char *s = l + len + 1; s[strcspn(s, "\t\r\n")] = 0;
        if (*s) { snprintf(title, (size_t)tn, "%.60s", s); clean(title); snprintf(more, (size_t)mn, "%s", code); }
    }
    if (f) fclose(f);
}
