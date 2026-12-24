/* UNDERCODE - see fly.h. Every column of the screen is filled from the bottom up, near to far; nothing hidden is ever drawn */
#include <math.h>
#include <string.h>
#include "fly.h"
#include "gfx.h"
#include "par.h"

uint32_t BONE = 0xfff4f1ec, INK_ = 0xff77706f, FAINT = 0xffaea7a4, BLUSH = 0xffee9a94;
#define FOGS 32
static uint32_t lut[FOGS][256];
static volatile int missing;
static uint32_t sky[SH];
static int16_t rim_y[SW];                         /* where the land ends */

void fly_start(void)
{
    static const struct { int at; float r, g, b; } P[] = { { 0, 12, 11, 14 }, { 60, 44, 41, 47 }, { 130, 112, 107, 113 }, { 196, 204, 199, 199 }, { 234, 244, 241, 236 }, { 255, 255, 254, 252 } };
    for (int i = 0; i < 256; i++) {
        int k = 0;
        while (k < 4 && i > P[k + 1].at) k++;
        float t = (float)(i - P[k].at) / (P[k + 1].at - P[k].at), r = P[k].r + (P[k + 1].r - P[k].r) * t, g = P[k].g + (P[k + 1].g - P[k].g) * t, b = P[k].b + (P[k + 1].b - P[k].b) * t;
        for (int f = 0; f < FOGS; f++) {
            float q = (float)f / (FOGS - 1);
            lut[f][i] = RGB((uint32_t)(r + (0x4a - r) * q) << 16 | (uint32_t)(g + (0x46 - g) * q) << 8 | (uint32_t)(b + (0x50 - b) * q));
        }
    }
}

float fly_wide(float z) { return 132 * powf(2, -6.1f * z); }

/* the shape of the view at this depth */
typedef struct { float wide, scale, A, q, rise, ya; } Lens;
static float ease(float a, float b, float x) { x = (x - a) / (b - a); x = x < 0 ? 0 : x > 1 ? 1 : x; return x * x * (3 - 2 * x); }
static Lens lens(float z)
{
    Lens l;
    float t = ease(.05f, .55f, z);
    l.wide = fly_wide(z); l.scale = SW / l.wide;
    l.A = 1 - .44f * t; l.q = 1.5f * t;
    l.rise = l.scale * ease(.02f, .35f, z) * .95f / (1 + 1.7f * l.scale / 560);
    l.ya = 350 + 122 * t;
    return l;
}
/* d: how far away, in screen widths (minus is towards us) */
static inline float row_of(const Lens *l, float d) { return l->ya - l->A * SW * d / (1 + l->q * d); }

#define ROWS 1500
typedef struct { float d, s, y, bow, rise; int level, fog; float grain; } Row;
static Row row[ROWS];
static int nrow, step;
static Lens L;
static Eye E;
static float ca, sa;
#define STRIPS 16

static void strip(int n, void *arg)
{
    (void)arg;
    int x0 = SW * n / STRIPS, x1 = SW * (n + 1) / STRIPS, miss = 0;
    int16_t top[SW / STRIPS + 1];
    for (int i = 0; i < x1 - x0; i++) top[i] = SH;
    float cam = E.ground * 1024;
    for (int r = 0; r < nrow; r++) {
        const Row *R = &row[r];
        const uint32_t *pal = lut[R->fog];
        /* the ground under this row: a straight line across the world */
        float wx = E.x + sa * R->d * L.wide, wy = E.y - ca * R->d * L.wide, per = L.wide / SW / R->s;
        float gu = 1 / R->grain;
        double u0 = (wx + ca * per * (x0 + .5f * step - SW / 2)) * gu, v0 = (wy + sa * per * (x0 + .5f * step - SW / 2)) * gu;
        int64_t u = (int64_t)(u0 * 65536), v = (int64_t)(v0 * 65536), du = (int64_t)(ca * per * gu * 65536 * step), dv = (int64_t)(sa * per * gu * 65536 * step);
        float rise = R->rise / 1024;
        int32_t lbu = 1 << 30, lbv = 0; int shift = 0; const Dot *D = NULL;
        for (int x = 0; x < x1 - x0; x += step, u += du, v += dv) {
            int32_t iu = (int32_t)(u >> 16), iv = (int32_t)(v >> 16);
            if ((iu >> 6) != lbu || (iv >> 6) != lbv) {
                lbu = iu >> 6; lbv = iv >> 6; D = NULL;
                for (shift = 0; R->level - shift >= 0; shift++) {
                    Block *b = ground_get(R->level - shift, lbu >> shift, lbv >> shift);
                    if (b) { D = b->d; break; }
                    miss++;
                }
            }
            float h = 0; int shade = 234, wall = 176;
            if (D) { const Dot *p = &D[((iv >> shift) & 63) * BS + ((iu >> shift) & 63)]; h = p->h; shade = p->shade; wall = p->wall; }
            float over = h - cam, yf = R->y - (over > 0 ? over * R->bow : over) * rise;
            int y = (int)yf, t = top[x];
            if (y >= t) continue;
            if (y < 0) y = 0;
            top[x] = (int16_t)y;
            uint32_t *p = px + y * SW + x0 + x;
            int k = t - y;
            uint32_t c = pal[shade];
            if (k <= 3) { while (k--) { p[0] = c; if (step == 2) p[1] = c; p += SW; } }
            else {
                /* a wall: a bright rim, then darker towards its foot */
                int rim = shade + 14 + (shade < 150 ? 14 : 0); if (rim > 255) rim = 255;
                p[0] = pal[rim]; if (step == 2) p[1] = pal[rim];
                p += SW;
                int fall = 0, each = (92 << 8) / (k + 24);
                while (--k) { int w = wall + (shade - wall) / 4 - (fall >> 8); c = pal[w < 0 ? 0 : w]; p[0] = c; if (step == 2) p[1] = c; p += SW; fall += each; }
            }
        }
    }
    for (int x = 0; x < x1 - x0; x += step) { uint32_t *p = px + x0 + x; rim_y[x0 + x] = top[x]; if (step == 2) rim_y[x0 + x + 1] = top[x]; for (int y = 0; y < top[x]; y++) { p[0] = sky[y]; if (step == 2) p[1] = sky[y]; p += SW; } }
    if (miss) __sync_fetch_and_add(&missing, miss);
}

int fly_missing(void) { return missing; }

void fly_draw(const Eye *e, int coarse)
{
    E = *e; L = lens(e->z); step = coarse ? 2 : 1; missing = 0;
    ca = cosf(e->a); sa = sinf(e->a);
    float under = 90 + 2.6f * L.rise;            /* what stands below the screen's edge but reaches into it */
    if (under > 330) under = 330;
    nrow = 0;
    for (float y = SH + under; y > -2 && nrow < ROWS; y -= 1) {
        float k = (L.ya - y) / (L.A * SW), d = k / (1 - L.q * k);
        if (1 - L.q * k < .06f) break;
        Row *R = &row[nrow++];
        R->d = d; R->s = 1 / (1 + L.q * d); R->y = y;
        R->rise = L.rise * R->s;
        R->bow = 1 - (1 - ease(-.26f, .22f, d)) * ease(.1f, .4f, e->z);      /* near us the walls bow down, or we'd see nothing else */
        float per = L.wide / SW / R->s;
        int lv = (int)floorf(log2f(GRAIN0 / per) + .55f);
        R->level = lv < 0 ? 0 : lv >= LEVELS ? LEVELS - 1 : lv;
        R->grain = GRAIN0 / (1 << R->level);
        float f = (d - .35f) / 2.6f;
        f = f < 0 ? 0 : f > 1 ? 1 : f;
        R->fog = (int)(f * (2 - f) * (FOGS - 1) * ease(.06f, .3f, e->z));
    }
    /* a black sky, that only comes once you're under it */
    float night = ease(.06f, .34f, e->z), hz = L.q > .01f ? L.ya - L.A * SW / L.q : -400;
    for (int y = 0; y < SH; y++) { float k = (hz - y) / 150; k = k < 0 ? 0 : k > 1 ? 1 : k; sky[y] = mix(BONE, mix(0xff4a4650, 0xff0d0c10, (int)(256 * k * (2 - k))), (int)(256 * night)); }
    par(STRIPS, strip, NULL);
    for (int i = 0; i < 90 && night > .2f; i++) {
        uint32_t h = (uint32_t)i * 2654435761u; h ^= h >> 13; h *= 0x5bd1e995u; h ^= h >> 15;
        float a = (h & 4095) / 4096.f * 6.2831853f - e->a; a -= 6.2831853f * floorf(a / 6.2831853f);
        int x = (int)(a * 720), y = (int)((h >> 12 & 1023) * .16f);
        if (x < 1 || x >= SW - 1 || y >= rim_y[x] - 3) continue;
        g_dot(x, y, 0xffffffff, night * (.25f + .6f * (h >> 22 & 255) / 255.f)); if ((h >> 24) > 200) g_dot(x + 1, y, 0xffffffff, .35f * night);
    }
}

int fly_where(const Eye *e, float x, float y, float h, float *sx, float *sy, float *size)
{
    Lens l = lens(e->z);
    float c = cosf(e->a), s = sinf(e->a), dx = x - e->x, dy = y - e->y;
    float across = dx * c + dy * s, d = (dx * s - dy * c) / l.wide, k = 1 + l.q * d;
    if (k < .3f) return 0;
    k = 1 / k;
    *sx = SW / 2 + across * l.scale * k; { float o = h - e->ground; if (o > 0) o *= 1 - (1 - ease(-.26f, .22f, d)) * ease(.1f, .4f, e->z); *sy = row_of(&l, d) - o * l.rise * k; } *size = l.scale * k;
    return *sx > -200 && *sx < SW + 200 && *sy > -200 && *sy < SH + 200;
}

typedef struct { float cx, cy, r, k; int x0, x1, y0, y1; } Glow;
static void glow_rows(int n, void *arg)
{
    const Glow *G = arg;
    int from = G->y0 + (G->y1 - G->y0 + 1) * n / 16, to = G->y0 + (G->y1 - G->y0 + 1) * (n + 1) / 16;
    float i2 = 1 / (G->r * G->r);
    for (int y = from; y < to; y++) {
        float d = 1 - (y - G->cy) * (y - G->cy) * i2;
        if (d <= 0) continue;
        float half = G->r * sqrtf(d);
        int x0 = (int)(G->cx - half) + 1, x1 = (int)(G->cx + half);
        if (x0 < G->x0) x0 = G->x0;
        if (x1 > G->x1) x1 = G->x1;
        uint32_t *restrict p = px + y * SW;
        for (int x = x0; x <= x1; x++) {
            float q = d - (x - G->cx) * (x - G->cx) * i2;
            uint32_t c = p[x];
            int dark = 255 - (int)(c >> 8 & 255);        /* shadows let more of it through */
            int a = (int)(q * q * G->k * (96 + dark * .55f));
            a = a > 230 ? 230 : a;
            uint32_t rb = ((c & 0xff00ff) * (uint32_t)(256 - a) + 0xff0088u * (uint32_t)a) >> 8 & 0xff00ff, g = ((c & 0xff00) * (uint32_t)(256 - a) + 0x8e00u * (uint32_t)a) >> 8 & 0xff00;
            p[x] = 0xff000000u | rb | g;
        }
    }
}
void fly_glow(float cx, float cy, float r, float k)
{
    Glow G = { cx, cy, r, k, (int)(cx - r), (int)(cx + r), (int)(cy - r), (int)(cy + r) };
    if (G.x0 < 0) G.x0 = 0;
    if (G.y0 < 0) G.y0 = 0;
    if (G.x1 >= SW) G.x1 = SW - 1;
    if (G.y1 >= SH) G.y1 = SH - 1;
    if (G.x1 < G.x0 || G.y1 < G.y0) return;
    if (r > 110) par(16, glow_rows, &G); else for (int i = 0; i < 16; i++) glow_rows(i, &G);
}
