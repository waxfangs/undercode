/* UNDERCODE - see voyage.h */
#include <errno.h>
#include <math.h>
#include <pthread.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/stat.h>
#include <time.h>
#include <unistd.h>
#include "gfx.h"
#include "fly.h"
#include "log.h"
#include "play.h"
#include "sliver.h"
#include "voyage.h"

typedef struct { char name[72]; int once, frames; } Find;
static Find find[VOYAGE_MOST];
static int count, number, running;
static char dir[60], why[80], home_code[CODE_MAX];
static int home_body;
static volatile int state; static volatile float done;
static uint32_t *card; static float *song; static int mix_n;
static pthread_t th;

/* ---------- card.png, not squeezed: that keeps it simple ---------- */

static uint32_t crc_t[256];
static uint32_t crc(uint32_t c, const uint8_t *p, size_t n) { while (n--) c = crc_t[(c ^ *p++) & 255] ^ c >> 8; return c; }
static void be(uint8_t *p, uint32_t v) { p[0] = (uint8_t)(v >> 24); p[1] = (uint8_t)(v >> 16); p[2] = (uint8_t)(v >> 8); p[3] = (uint8_t)v; }
static int chunk(FILE *f, const char *type, const uint8_t *d, size_t n)
{
    uint8_t h[8], t[4]; be(h, (uint32_t)n); memcpy(h + 4, type, 4);
    be(t, ~crc(crc(~0u, h + 4, 4), d, n));
    return fwrite(h, 8, 1, f) == 1 && (!n || fwrite(d, n, 1, f) == 1) && fwrite(t, 4, 1, f) == 1;
}
static int png(const char *path, const uint32_t *px_, int w, int h)
{
    for (uint32_t i = 0; i < 256; i++) { uint32_t c = i; for (int k = 0; k < 8; k++) c = c & 1 ? 0xedb88320u ^ c >> 1 : c >> 1; crc_t[i] = c; }
    size_t line = (size_t)w * 3 + 1, raw = line * (size_t)h, n = 0;
    uint8_t *r = malloc(raw), *z = malloc(raw + raw / 65535 * 5 + 32), hd[13];
    int ok = 0;
    if (r && z) {
        for (int y = 0; y < h; y++) { uint8_t *p = r + line * (size_t)y; *p++ = 0; for (int x = 0; x < w; x++) { uint32_t c = px_[y * w + x]; *p++ = (uint8_t)(c >> 16); *p++ = (uint8_t)(c >> 8); *p++ = (uint8_t)c; } }
        z[n++] = 0x78; z[n++] = 1;
        for (size_t at = 0; at < raw;) { size_t m = raw - at > 65535 ? 65535 : raw - at; z[n++] = at + m == raw; z[n++] = (uint8_t)m; z[n++] = (uint8_t)(m >> 8); z[n++] = (uint8_t)~m; z[n++] = (uint8_t)(~m >> 8); memcpy(z + n, r + at, m); n += m; at += m; }
        uint32_t a = 1, b = 0;
        for (size_t i = 0; i < raw; i++) { a = (a + r[i]) % 65521; b = (b + a) % 65521; }
        be(z + n, b << 16 | a); n += 4;
        be(hd, (uint32_t)w); be(hd + 4, (uint32_t)h); hd[8] = 8; hd[9] = 2; hd[10] = hd[11] = hd[12] = 0;
        FILE *f = fopen(path, "wb");
        ok = f && fwrite("\x89PNG\r\n\x1a\n", 8, 1, f) == 1 && chunk(f, "IHDR", hd, 13) && chunk(f, "IDAT", z, n) && chunk(f, "IEND", NULL, 0) && fflush(f) == 0 && fsync(fileno(f)) == 0;
        if (f) ok = fclose(f) == 0 && ok;
    }
    free(r); free(z);
    return ok;
}

static void draw_card(void)                      /* on the main thread: it borrows the screen's drawing */
{
    uint32_t *was = px;
    px = card;
    g_fill(0xffffffff);
    /* the findings side by side: a barcode of the voyage */
    float want = 0; int lw;
    for (int i = 0; i < count; i++) { sliver_look(sliver_get(sliver_count() - 1 - i), &lw); want += (lw ? lw : 40) * (float)CARD_H / SLIVER_H_PX; }
    int gap = count > 20 ? 4 : 9; float room = CARD_W - gap * (count - 1), k = want > room ? room / want : 1, x = CARD_X;
    for (int i = 0; i < count; i++) {
        const uint8_t *l = sliver_look(sliver_get(sliver_count() - 1 - i), &lw);
        float whole = (lw ? lw : 40) * (float)CARD_H / SLIVER_H_PX, w = whole * k;
        for (int yy = 0; yy < CARD_H; yy++) for (int xx = 0; xx < (int)w; xx++) {
            /* too many? Then each shows its middle */
            int sx = l ? (int)((xx + (whole - w) / 2) * SLIVER_H_PX / CARD_H) : 0, g = l ? l[yy * SLIVER_H_PX / CARD_H * lw + (sx < lw ? sx : lw - 1)] : 200;
            g = 255 - (255 - g) * 5 / 4; if (g < 0) g = 0;       /* a little stronger, for paper */
            g_dot((int)x + xx, CARD_Y + yy, RGB((uint32_t)g * 0x10101u), 1);
        }
        g_rect((int)x, CARD_Y, 1, CARD_H, 0xff6a6264, 1); g_rect((int)(x + w) - 1, CARD_Y, 1, CARD_H, 0xffb0a5a8, 1);
        char n[8]; snprintf(n, sizeof(n), "%d", i + 1);
        if (w > 24) g_text((int)x, CARD_Y + CARD_H + 8, T_SMALL, INK_, 1, n);
        x += w + gap;
    }
    char b[80]; time_t t = time(NULL); struct tm tm; localtime_r(&t, &tm);
    snprintf(b, sizeof(b), "voyage %d", number); g_text(CARD_X, 580, T_BIG, 0xff2a2627, 1, b);
    char d[16]; strftime(d, sizeof(d), "%Y-%m-%d", &tm);
    snprintf(b, sizeof(b), "%d finding%s, %s", count, count == 1 ? "" : "s", d); g_text(CARD_X, 640, T_MID, INK_, 1, b);
    snprintf(b, sizeof(b), "scan the code to go back"); g_text(CARD_X, 684, T_SMALL, INK_, 1, b);
    /* real black on real white, whole dots: a scanner has to read this */
    World w; world_make(&w, home_code, home_body);
    if (w.body == BODY_STRIPES) {
        int m = w.cols > 220 ? 1 : w.cols > 150 ? 2 : 3, W = w.cols * m, X = CARD_X + CARD_W - W;
        for (int c = 0; c < w.cols; c++) if (w.ink[c]) g_rect(X + c * m, 572, m, 138, 0xff000000, 1);
    } else {
        int m = 176 / w.cols, W; if (m < 2) m = 2;
        W = w.cols * m;
        for (int r = 0; r < w.rows; r++) for (int c = 0; c < w.cols; c++) if (w.ink[r * w.cols + c]) g_rect(CARD_X + CARD_W - W + c * m, 742 - W + r * m, m, m, 0xff000000, 1);
    }
    world_free(&w);
    px = was;
}

static int fail(const char *what) { snprintf(why, sizeof(why), "%s: %s", what, errno ? strerror(errno) : "no room"); nlog("voyage: %s", why); return 0; }

static int bring(void)
{
    char p[200], q[200];
    /* one after another, each still sounding when the next comes in */
    long start[VOYAGE_MOST], len[VOYAGE_MOST], at = 2 * RATE, all = 0;
    for (int i = 0; i < count; i++) {
        int f = find[i].frames < 1 ? 1 : find[i].frames;
        if (find[i].once) len[i] = f; else { long r = (6L * RATE + f - 1) / f; len[i] = r * f; if (len[i] > 16L * RATE && f <= 16 * RATE) len[i] = 16L * RATE / f * f; }
        start[i] = at;
        if (at + len[i] > all) all = at + len[i];
        at += len[i] * 6 / 10 > 2 * RATE ? len[i] * 6 / 10 : 2 * RATE;
    }
    all += 4 * RATE;
    mix_n = (int)all;
    song = calloc((size_t)(LEAD + all) * 2, sizeof(float));
    Engine *e = voice_new(); World w; world_make(&w, home_code, home_body);
    if (!song || !e) { voice_free(e); world_free(&w); errno = ENOMEM; return fail("mixing"); }
    voice_world(e, &w, NULL); voice_air(e, 1, .5f, 0);
    for (long i = 0; i < all; i += 4800) { voice_run(e, song + 2 * (LEAD + i), (int)(all - i < 4800 ? all - i : 4800)); done = .30f * i / all; }
    voice_free(e); world_free(&w);
    for (int i = 0; i < count; i++) {
        Sliver s; int n; memset(&s, 0, sizeof(s)); snprintf(s.name, sizeof(s.name), "%s", find[i].name);
        float *o = sliver_sound(&s, &n), pan = .5f + (i & 1 ? .16f : -.16f) * (count > 1), gl = sqrtf(1 - pan) * 1.05f, gr = sqrtf(pan) * 1.05f;
        long L = len[i], edge = find[i].once ? 0 : L / 4 < RATE * 3 / 2 ? L / 4 : RATE * 3 / 2;
        for (long k = 0; o && k < L && (!find[i].once || k < n); k++) {
            float g = !edge ? 1 : k < edge ? (float)k / edge : L - k < edge ? (float)(L - k) / edge : 1;
            float *m = song + 2 * (LEAD + start[i] + k), *a = o + 2 * (LEAD + k % n);
            g = g * g * (3 - 2 * g);
            m[0] += a[0] * g * gl; m[1] += a[1] * g * gr;
        }
        free(o);
        done = .30f + .25f * (i + 1) / count;
    }
    for (long i = 0; i < 3 * RATE; i++) { float g = (float)i / (3 * RATE); song[2 * (LEAD + all - 1 - i)] *= g; song[2 * (LEAD + all - 1 - i) + 1] *= g; }
    snprintf(p, sizeof(p), "%s/voyage.wav", dir);
    if (!wav_write(p, song, 0, mix_n, 1)) return fail("the long piece");
    done = .85f;
    snprintf(p, sizeof(p), "%s/card.png", dir);
    errno = 0;
    if (!png(p, card, SW, SH)) return fail("the card");
    done = .92f;
    /* last of all the findings themselves move over. Until here nothing in the hold was touched */
    snprintf(p, sizeof(p), "%s/findings.txt", dir);
    FILE *f = fopen(p, "w");
    for (int i = 0; i < count; i++) {
        snprintf(p, sizeof(p), "slivers/%s.wav", find[i].name); snprintf(q, sizeof(q), "%s/%02d-%s.wav", dir, i + 1, find[i].name);
        if (rename(p, q)) nlog("%s stayed behind: %s", p, strerror(errno));
        if (f) fprintf(f, "%02d  %s  %.2f s  %s\n", i + 1, find[i].name, (double)find[i].frames / RATE, find[i].once ? "once" : "loop");
        done = .92f + .08f * (i + 1) / count;
    }
    if (f) fclose(f);
    return 1;
}
static void *go(void *x) { (void)x; int ok = bring(); if (!ok) { char p[100]; snprintf(p, sizeof(p), "%s/voyage.wav", dir); unlink(p); snprintf(p, sizeof(p), "%s/card.png", dir); unlink(p); rmdir(dir); } __sync_synchronize(); done = 1; state = ok ? V_HOME : V_FAILED; return NULL; }

int voyage_start(void)
{
    why[0] = 0;
    if (state != V_NONE || !sliver_count()) return 0;
    count = sliver_count() > VOYAGE_MOST ? VOYAGE_MOST : sliver_count();
    int best = 0;
    for (int i = 0; i < count; i++) {
        Sliver *s = sliver_get(sliver_count() - 1 - i); int same = 0;
        snprintf(find[i].name, sizeof(find[i].name), "%s", s->name); find[i].once = s->once; find[i].frames = s->frames;
        for (int j = 0; j < count; j++) same += !strcmp(sliver_get(sliver_count() - 1 - j)->code, s->code);
        if (same > best) { best = same; snprintf(home_code, sizeof(home_code), "%s", s->code); home_body = s->body; }
    }
    errno = 0;
    if (mkdir("voyages", 0755) && errno != EEXIST) return fail("voyages");
    for (number = 1; ; number++) { snprintf(dir, sizeof(dir), "voyages/voyage-%d", number); if (!mkdir(dir, 0755)) break; if (errno != EEXIST) return fail(dir); }
    if (!(card = malloc(SW * SH * sizeof(uint32_t)))) return fail("the card");
    draw_card();
    done = 0; state = V_BUSY;
    if (pthread_create(&th, NULL, go, NULL)) { state = V_NONE; free(card); card = NULL; return fail("starting"); }
    running = 1;
    return 1;
}
void voyage_look(Voyage *v)
{
    v->state = state; __sync_synchronize();
    v->done = done; v->number = number; v->count = count; v->card = card;
    v->mix = v->state == V_HOME ? song : NULL; v->mix_n = mix_n;
    snprintf(v->why, sizeof(v->why), "%s", why);
}
void voyage_end(void)
{
    if (running) pthread_join(th, NULL);
    running = 0; state = V_NONE;
    free(card); free(song); card = NULL; song = NULL;
}
