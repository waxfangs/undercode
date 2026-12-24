/* UNDERCODE - see sliver.h */
#include <errno.h>
#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/stat.h>
#include <unistd.h>
#include "gfx.h"
#include "log.h"
#include "play.h"
#include "sliver.h"

static Sliver *all; static int count, room;

static void le(unsigned char *p, uint32_t v, int n) { while (n--) { *p++ = (unsigned char)v; v >>= 8; } }
int wav_write(const char *path, const float *s, int a, int b, int once)      /* 48 kHz, 24 bit, stereo, with its loop marked */
{
    int n = b - a, ok;
    unsigned char h[44 + 68], *d = malloc((size_t)n * 6);
    char tmp[200];
    float peak = 1e-5f, l, r;
    if (!d) return 0;
    for (int i = 0; i < n; i++) { piece_at(s, a, b, once, i, &l, &r); if (fabsf(l) > peak) peak = fabsf(l); if (fabsf(r) > peak) peak = fabsf(r); }
    float g = .8f / peak;
    if (g > 12) g = 12;                          /* near silence stays quiet */
    for (int i = 0; i < n; i++) { piece_at(s, a, b, once, i, &l, &r); le(d + 6 * i, (uint32_t)(int32_t)lrintf(l * g * 8388607), 3); le(d + 6 * i + 3, (uint32_t)(int32_t)lrintf(r * g * 8388607), 3); }
    size_t hs = once == 1 ? 44 : sizeof(h);
    memset(h, 0, sizeof(h));
    memcpy(h, "RIFF", 4); le(h + 4, (uint32_t)n * 6 + (uint32_t)hs - 8, 4); memcpy(h + 8, "WAVEfmt ", 8); le(h + 16, 16, 4);
    le(h + 20, 1, 2); le(h + 22, 2, 2); le(h + 24, RATE, 4); le(h + 28, RATE * 6, 4); le(h + 32, 6, 2); le(h + 34, 24, 2);
    if (once != 1) { memcpy(h + 36, "smpl", 4); le(h + 40, 60, 4); le(h + 52, 1000000000u / RATE, 4); le(h + 56, 60, 4); le(h + 72, 1, 4); le(h + 92, (uint32_t)n - 1, 4); }
    memcpy(h + hs - 8, "data", 4); le(h + hs - 4, (uint32_t)n * 6, 4);
    snprintf(tmp, sizeof(tmp), "%s.part", path);
    errno = 0;
    FILE *f = fopen(tmp, "wb");
    ok = f && fwrite(h, hs, 1, f) == 1 && fwrite(d, 6, (size_t)n, f) == (size_t)n && fflush(f) == 0 && fsync(fileno(f)) == 0;
    if (f) ok = fclose(f) == 0 && ok;
    ok = ok && rename(tmp, path) == 0;
    if (!ok) { int e = errno; unlink(tmp); errno = e; }
    free(d);
    return ok;
}

static void put_line(FILE *f, const Sliver *s)
{
    fprintf(f, "%s\t%d\t%d\t%d\t%d\t%d\t%.5f\t%.5f\t%.5f\t%.5f\t", s->name, s->once, s->body, s->pitch, s->size, s->frames, (double)s->at.x, (double)s->at.y, (double)s->at.z, (double)s->at.a);
    for (const char *c = s->code; *c; c++) { if (*c == '\n') fputs("\\n", f); else if (*c == '\t') fputs("\\t", f); else if (*c == '\\') fputs("\\\\", f); else fputc(*c, f); }
    fputc('\n', f);
}
static int write_all(void)
{
    FILE *f = fopen("slivers.new", "w");
    if (!f) return 0;
    for (int i = 0; i < count; i++) put_line(f, &all[i]);
    int ok = fflush(f) == 0 && fsync(fileno(f)) == 0;
    ok = fclose(f) == 0 && ok;
    return ok && rename("slivers.new", "slivers.txt") == 0;
}
static int add(const Sliver *s)
{
    if (count == room) { int r = room ? room * 2 : 64; Sliver *a = realloc(all, (size_t)r * sizeof(*a)); if (!a) return 0; all = a; room = r; }
    all[count++] = *s;
    return 1;
}

void sliver_open(void)
{
    FILE *f = fopen("slivers.txt", "r");
    char *l = NULL; size_t z = 0;
    while (f && getline(&l, &z, f) > 0) {
        Sliver s; char p[120], *c = l;
        memset(&s, 0, sizeof(s));
        l[strcspn(l, "\r\n")] = 0;
        if (sscanf(l, "%71[^\t]\t%d\t%d\t%d\t%d\t%d\t%f\t%f\t%f\t%f", s.name, &s.once, &s.body, &s.pitch, &s.size, &s.frames, &s.at.x, &s.at.y, &s.at.z, &s.at.a) != 10) continue;
        if (strchr(s.name, '/')) continue;
        for (int i = 0; i < 10 && c; i++) { c = strchr(c, '\t'); if (c) c++; }
        if (!c || !*c || strlen(c) >= CODE_MAX) continue;
        snprintf(p, sizeof(p), "slivers/%s.wav", s.name);
        if (access(p, F_OK)) continue;           /* thrown away from a computer */
        char *o = s.code = malloc(strlen(c) + 1);
        if (!o) break;
        for (; *c; c++) { if (*c == '\\' && c[1]) { c++; *o++ = *c == 'n' ? '\n' : *c == 't' ? '\t' : '\\'; } else *o++ = *c; }
        *o = 0;
        if (!add(&s)) { free(s.code); break; }
    }
    free(l);
    if (f) fclose(f);
    nlog("slivers: %d", count);
}
int sliver_count(void) { return count; }
Sliver *sliver_get(int i) { return i >= 0 && i < count ? &all[count - 1 - i] : NULL; }

int sliver_keep(Sliver *s, const char *title, const float *piece, int a, int b, const uint32_t *screen, int x0, int x1, int y0, int y1)
{
    char t[40], p[140]; int n = 0, gap = 0;
    const char *q = strstr(title, "://") ? strstr(title, "://") + 3 : title;
    for (; *q && n < 32; q++) { int ok = (*q >= '0' && *q <= '9') || (*q >= 'a' && *q <= 'z') || (*q >= 'A' && *q <= 'Z'); if (ok) { if (gap && n && n < 31) t[n++] = '-'; t[n++] = *q; } gap = !ok; }
    t[n] = 0;
    if (mkdir("slivers", 0755) && errno != EEXIST) return 0;
    mkdir("slivers/looks", 0755);
    for (int i = 1; ; i++) { snprintf(s->name, sizeof(s->name), "%s-%s-%d", n ? t : "code", s->frames < 0 ? "live" : s->once ? "once" : "loop", i); snprintf(p, sizeof(p), "slivers/%s.wav", s->name); if (access(p, F_OK)) break; }
    s->frames = b - a;
    if (!wav_write(p, piece, a, b, s->once ? 1 : 2)) return 0;
    /* its picture: the ground it came from, always as tall */
    x0 = x0 < 0 ? 0 : x0; y0 = y0 < 0 ? 0 : y0; x1 = x1 > SW ? SW : x1; y1 = y1 > SH ? SH : y1;
    if (x1 - x0 < 8) { x0 = x0 > SW - 8 ? SW - 8 : x0; x1 = x0 + 8; }
    if (y1 - y0 < 8) { y0 = y0 > SH - 8 ? SH - 8 : y0; y1 = y0 + 8; }
    int h = SLIVER_H_PX, w = (x1 - x0) * h / (y1 - y0);
    w = w < 26 ? 26 : w > 230 ? 230 : w;
    if ((s->look = malloc((size_t)(w * h)))) {
        s->lw = w;
        for (int y = 0; y < h; y++) for (int x = 0; x < w; x++) {
            /* between the dots, as it's usually made bigger */
            float X = x0 + (x + .5f) * (x1 - x0) / w - .5f, Y = y0 + (y + .5f) * (y1 - y0) / h - .5f;
            int i = (int)X, j = (int)Y; float u = X - i, v = Y - j;
            i = i < 0 ? 0 : i > SW - 2 ? SW - 2 : i; j = j < 0 ? 0 : j > SH - 2 ? SH - 2 : j;
#define G(a, b) (float)(screen[(b) * SW + (a)] >> 8 & 255)
            float g = (G(i, j) * (1 - u) + G(i + 1, j) * u) * (1 - v) + (G(i, j + 1) * (1 - u) + G(i + 1, j + 1) * u) * v;
            s->look[y * w + x] = (uint8_t)(g < 0 ? 0 : g > 255 ? 255 : g);
        }
        snprintf(p, sizeof(p), "slivers/looks/%s.look", s->name);
        FILE *f = fopen(p, "wb");
        if (f) { fprintf(f, "%d\n", w); fwrite(s->look, 1, (size_t)(w * h), f); fclose(f); }
    }
    char *code = strdup(s->code);
    if (!code) return 0;
    s->code = code;
    if (!add(s)) return 0;
    if (!write_all()) nlog("slivers.txt couldn't be written: the WAV is there");
    return 1;
}
int sliver_drop(int i)
{
    Sliver *s = sliver_get(i);
    char p[140], q[140];
    if (!s) return 0;
    mkdir("slivers/gone", 0755);
    snprintf(p, sizeof(p), "slivers/%s.wav", s->name); snprintf(q, sizeof(q), "slivers/gone/%s.wav", s->name);
    if (rename(p, q)) return 0;
    snprintf(p, sizeof(p), "slivers/looks/%s.look", s->name); unlink(p);
    free(s->code); free(s->look);
    int at = count - 1 - i;
    memmove(all + at, all + at + 1, (size_t)(count - 1 - at) * sizeof(*all));
    count--;
    write_all();
    return 1;
}
const uint8_t *sliver_look(Sliver *s, int *w)
{
    if (!s->look && s->lw >= 0) {
        char p[140]; int lw = 0;
        snprintf(p, sizeof(p), "slivers/looks/%s.look", s->name);
        FILE *f = fopen(p, "rb");
        s->lw = -1;
        if (f && fscanf(f, "%d", &lw) == 1 && fgetc(f) == '\n' && lw >= 14 && lw <= 230 && (s->look = malloc((size_t)(lw * SLIVER_H_PX)))) {
            if (fread(s->look, 1, (size_t)(lw * SLIVER_H_PX), f) == (size_t)(lw * SLIVER_H_PX)) s->lw = lw; else { free(s->look); s->look = NULL; }
        }
        if (f) fclose(f);
    }
    *w = s->look ? s->lw : 0;
    return s->look;
}
float *sliver_sound(const Sliver *s, int *n)
{
    char p[140]; unsigned char h[8];
    snprintf(p, sizeof(p), "slivers/%s.wav", s->name);
    FILE *f = fopen(p, "rb");
    if (!f) return NULL;
    long at = 12, size = 0;
    for (;;) {                                   /* find the sound in it */
        if (fseek(f, at, SEEK_SET) || fread(h, 8, 1, f) != 1) { fclose(f); return NULL; }
        size = (long)(h[4] | h[5] << 8 | h[6] << 16) | (long)h[7] << 24;
        if (size < 0) { fclose(f); return NULL; }
        if (!memcmp(h, "data", 4)) break;
        at += 8 + size + (size & 1);
    }
    *n = (int)(size / 6);
    if (*n < 1 || *n > 70 * RATE) { fclose(f); return NULL; }
    unsigned char *d = malloc((size_t)*n * 6);
    float *o = calloc((size_t)(LEAD + *n) * 2, sizeof(float));
    if (!d || !o || fread(d, 6, (size_t)*n, f) != (size_t)*n) { free(d); free(o); fclose(f); return NULL; }
    fclose(f);
    for (int i = 0; i < *n * 2; i++) { int32_t v = (int32_t)((uint32_t)d[3 * i] << 8 | (uint32_t)d[3 * i + 1] << 16 | (uint32_t)d[3 * i + 2] << 24) >> 8; o[2 * LEAD + i] = v / 8388608.f * .45f; }
    free(d);
    return o;
}
void sliver_landed(int n)
{
    char p[140];
    if (n > count) n = count;
    for (int i = 0; i < n; i++) { snprintf(p, sizeof(p), "slivers/looks/%s.look", all[i].name); unlink(p); free(all[i].code); free(all[i].look); }
    memmove(all, all + n, (size_t)(count - n) * sizeof(*all));
    count -= n;
    write_all();
}
