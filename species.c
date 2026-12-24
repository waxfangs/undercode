/* UNDERCODE - see species.h */
#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "species.h"
#define TAU 6.2831853f
#define COLS 96
#define LINES 5

/* ---------- planets ---------- */

static const struct { int n; float period, r[9]; } SCALE[14] = {
    { 5, 2, { 1, 1.125f, 1.25f, 1.5f, 1.66667f } },                      /* five plain ones */
    { 6, 2, { 1, 1.125f, 1.2f, 1.33333f, 1.5f, 1.8f } },                 /* dark */
    { 8, 2, { 1, 1.125f, 1.25f, 1.375f, 1.5f, 1.625f, 1.75f, 1.875f } }, /* the overtones 8 to 16 */
    { 5, 2.02f, { 1, 1.075f, 1.197f, 1.49f, 1.61f } },                   /* like a gamelan, octave a little wide */
    { 5, 2.01f, { 1, 1.148f, 1.32f, 1.516f, 1.741f } },
    { 9, 3, { 1, 1.08889f, 1.28571f, 1.4f, 1.66667f, 1.8f, 2.14286f, 2.33333f, 2.77778f } },     /* no octaves at all: threes instead */
    { 5, 2, { 1, 1.16667f, 1.33333f, 1.5f, 1.75f } },                    /* sevens */
    { 3, 2, { 1, 1.33333f, 1.5f } },                                     /* bare */
    { 7, 2, { 1, 1.125f, 1.25f, 1.40625f, 1.5f, 1.6875f, 1.875f } },     /* floating */
    { 5, 2.13f, { 1, 1.17f, 1.36f, 1.58f, 1.84f } },                     /* stretched */
    { 6, 2, { 1, 1.14286f, 1.23077f, 1.33333f, 1.45455f, 1.6f } },       /* undertones */
    { 5, 2, { 1, 1.125f, 1.2f, 1.5f, 1.6f } },
    { 4, 2, { 1, 1.0595f, 1.4142f, 1.4983f } },                          /* uneasy */
    { 7, 1.5f, { 1, 1.0595f, 1.125f, 1.2f, 1.25f, 1.33333f, 1.40625f } },
};
/* what things are made of: how their overtones lie, how fast they die, how bright they are */
typedef struct { const char *name; float r[8], ring, damp, bright; } Stuff;
static const Stuff STUFF[10] = {
    { "glass",  { 1, 2.32f, 4.25f, 6.63f, 9.38f, 12.2f, 15.4f, 19 }, 2.6f, .55f, .62f },
    { "iron",   { 1, 1.47f, 2.09f, 2.56f, 3.39f, 4.08f, 5.21f, 6.9f }, 3.2f, .35f, .85f },
    { "wood",   { 1, 3.93f, 9.24f, 11.2f, 16.3f, 20, 26, 31 }, .28f, .9f, .45f },
    { "skin",   { 1, 1.594f, 2.136f, 2.296f, 2.653f, 2.918f, 3.156f, 3.5f }, .42f, .7f, .6f },
    { "bronze", { .5f, 1, 1.183f, 1.506f, 2, 2.514f, 2.662f, 4.166f }, 4.5f, .40f, .72f },
    { "bone",   { 1, 2.756f, 5.404f, 8.933f, 13.34f, 18.6f, 24, 30 }, .55f, .75f, .55f },
    { "ice",    { 1, 1.006f, 2.71f, 2.73f, 5.12f, 8.4f, 8.47f, 13.1f }, 1.9f, .45f, .78f },
    { "stone",  { 1, 1.26f, 1.88f, 2.77f, 3.61f, 4.4f, 5.9f, 7.7f }, .20f, .6f, .8f },
    { "wire",   { 1, 2.003f, 3.01f, 4.03f, 5.06f, 6.1f, 7.15f, 8.2f }, 2.2f, .5f, .9f },
    { "salt",   { 1, 1.71f, 2.93f, 5.03f, 8.6f, 10.1f, 14.8f, 17 }, .9f, .5f, .8f },
};

void planet_of(const World *w, Planet *p)
{
    Rnd r; rnd_seed(&r, w->seed, 4242);
    p->root = 41 * powf(2, rf(&r) * 1.1f);
    p->scale = ri(&r, 0, 14);
    /* five different species: at least one that hums, one that strikes, one that's strange */
    static const int HUM[5] = { S_GROUND, S_CHOIR, S_AURORA, S_BOWED, S_GROWL }, HIT[4] = { S_BELLS, S_STRINGS, S_MACHINE, S_RAIN }, ODD[4] = { S_CREATURES, S_SIGNAL, S_STORM, S_DUST };
    p->home[0] = HUM[ri(&r, 0, 5)]; p->home[1] = HIT[ri(&r, 0, 4)]; p->home[2] = ODD[ri(&r, 0, 4)];
    for (int i = 3; i < 5; i++) for (int again = 1; again;) { p->home[i] = ri(&r, 0, SPECIES - 1); again = 0; for (int j = 0; j < i; j++) if (p->home[j] == p->home[i]) again = 1; }
    for (int i = 0; i < 3; i++) p->stuff[i] = ri(&r, 0, 10);
    p->strict = rf(&r) < .45f ? 1 : rf(&r) * .6f;
    p->size = powf(2, ru(&r, -.8f, .8f));
    p->odd = rf(&r) * rf(&r);
    { static const int ROOM_[6] = { 0, 0, 1, 1, 1, 2 }; p->room = ROOM_[ri(&r, 0, 6)]; }
    p->wind = powf(2, ru(&r, -1, 1));
}
float planet_note(const Planet *p, int s)
{
    int n = SCALE[p->scale].n, o = s >= 0 ? s / n : -((n - 1 - s) / n);
    return p->root * SCALE[p->scale].r[s - o * n] * powf(SCALE[p->scale].period, o);
}
/* the step nearest to a pitch: so that every planet uses the whole range, however big its octave is */
static int step_at(const Planet *p, float hz) { int s = 0; if (hz > p->root) while (s < 60 && planet_note(p, s + 1) <= hz) s++; else while (s > -30 && planet_note(p, s) > hz) s--; return s; }

void species_name(const Planet *p, int kind, uint32_t seed, char *o, int n)
{
    const char *m = STUFF[p->stuff[seed % 3]].name;
    if (seed == ~0u) { static const char *const KIND[SPECIES] = { "singing ground", "bells", "strings", "choir", "aurora", "creatures", "rain", "machines", "signals", "bowing", "growls", "storms", "dust" }; snprintf(o, (size_t)n, "%s", KIND[kind]); return; }
    static const char *const PLAIN[SPECIES] = { "singing ground", 0, 0, "choir", "aurora", "creatures", "rain", "machine", "signal", 0, "growl", "storm", "dust" };
    if (kind == S_BELLS) snprintf(o, (size_t)n, "%s bells", m); else if (kind == S_STRINGS) snprintf(o, (size_t)n, "%s strings", m); else if (kind == S_BOWED) snprintf(o, (size_t)n, "bowed %s", m);
    else snprintf(o, (size_t)n, "%s", PLAIN[kind]);
}
const char *planet_stuff(const Planet *p, int i) { return STUFF[p->stuff[i % 3]].name; }
int species_near(const World *w, const Planet *p, float x, float y, float wide)
{
    int L = (int)floorf(log2f(wide) + .5f); float cell = powf(2, L) * .55f;
    Rnd r; rnd_seed(&r, w->seed ^ (uint32_t)((int)floorf(x / cell) * 7919 + L * 131), (uint32_t)(int)floorf(y / cell));
    return p->home[ri(&r, 0, 5)];
}

/* ---------- reading the land ---------- */

typedef struct { float t, len, p, v, pan; int line; } Note;      /* t, len: 0..1 of the loop; p: how high, 0..1; v: how hard */
typedef struct {
    float h[LINES][COLS], lo, hi, rough;
    Note note[64]; int n;
} Land;

static int harder(const void *a, const void *b) { float x = ((const Note *)a)->v, y = ((const Note *)b)->v; return x < y ? 1 : x > y ? -1 : 0; }
static int sooner(const void *a, const void *b) { float x = ((const Note *)a)->t, y = ((const Note *)b)->t; return x > y ? 1 : x < y ? -1 : 0; }

static void read_land(Land *l, const World *w, const Planet *p, Rnd *r, float x, float y, float a, float wx, float wy, float sec, int busy)
{
    float c = cosf(a), s = sinf(a), fine = (wx < wy ? wx : wy) * .01f; double sum = 0;
    Note all[LINES * COLS]; int n = 0;
    l->lo = 1e9f; l->hi = -1e9f;
    for (int i = 0; i < LINES; i++) for (int j = 0; j < COLS; j++) {
        float u = ((j + .5f) / COLS - .5f) * wx, v = ((i + .5f) / LINES - .5f) * wy, h = world_height(w, x + u * c + v * s, y + u * s - v * c, fine);
        l->h[i][j] = h;
        if (h < l->lo) l->lo = h;
        if (h > l->hi) l->hi = h;
    }
    float range = l->hi - l->lo;
    if (range < .01f) range = .01f;
    for (int i = 0; i < LINES; i++) for (int j = 0; j < COLS; j++) {
        float d = l->h[i][j] - l->h[i][(j + COLS - 1) % COLS], k = fabsf(d) / range;
        sum += k;
        if (k < .07f) continue;
        int run = 1; while (run < COLS / 2 && fabsf(l->h[i][(j + run) % COLS] - l->h[i][j]) < range * .06f) run++;
        all[n++] = (Note){ (float)j / COLS, (float)run / COLS, (l->h[i][j] - l->lo) / range * .55f + (i + .5f * d / range) / LINES * .45f, .35f + .65f * (k > 1 ? 1 : k), (j + .5f) / COLS, i };
    }
    l->rough = (float)(sum / (LINES * COLS));
    /* bare ground? Then a few quiet ones, from its number */
    int least = 2 + (int)(sec * .8f);
    if (least > 7) least = 7;
    while (n < least) { all[n] = (Note){ rf(r), ru(r, .1f, .5f), rf(r), ru(r, .25f, .5f), rf(r), ri(r, 0, LINES) }; n++; }
    /* only so many at a time, the strongest: music needs room */
    int most = (int)(sec * 4.2f * powf(1.55f, busy) + 1.5f);
    most = most < 1 ? 1 : most > 64 ? 64 : most;
    qsort(all, (size_t)n, sizeof(*all), harder);
    if (n > most) n = most;
    int grid = sec < .4f ? 4 : sec < 1.4f ? 8 : sec < 5 ? 16 : 32;
    l->n = 0;
    for (int i = 0; i < n; i++) {
        Note q = all[i];
        float g = roundf(q.t * grid) / grid; q.t += (g - q.t) * p->strict; q.t -= floorf(q.t);
        int same = 0;
        for (int j = 0; j < l->n; j++) if (fabsf(l->note[j].t - q.t) < .004f && fabsf(l->note[j].p - q.p) < .06f) same = 1;
        if (!same) l->note[l->n++] = q;
    }
    qsort(l->note, (size_t)l->n, sizeof(Note), sooner);
}
static float line_at(const Land *l, int i, float t)      /* 0..1, soft, round and round */
{
    t -= floorf(t); float x = t * COLS; int a = (int)x % COLS, b = (a + 1) % COLS; float f = x - floorf(x), range = l->hi - l->lo;
    if (range < .01f) range = .01f;
    f = f * f * (3 - 2 * f);
    return (l->h[i][a] + (l->h[i][b] - l->h[i][a]) * f - l->lo) / range;
}

/* ---------- tools ---------- */

typedef struct { float *o; int n; const World *w; const Planet *p; Land l; Rnd r; float sec, up, x, y, a, wx, wy; int busy; uint32_t seed; volatile int *drop; } Ctx;
static inline void put(Ctx *c, int i, float s, float gl, float gr) { i %= c->n; if (i < 0) i += c->n; c->o[2 * i] += s * gl; c->o[2 * i + 1] += s * gr; }
static void pan_of(float p, float *l, float *r) { p = .12f + .76f * (p < 0 ? 0 : p > 1 ? 1 : p); *l = cosf(p * TAU / 4); *r = sinf(p * TAU / 4); }
static float pitch(Ctx *c, float p, float lo, float hi) { return planet_note(c->p, step_at(c->p, lo * powf(hi / lo, p))) * c->up; }
static float circle(Ctx *c, int k, float t) { return .5f + .5f * sinf(TAU * (t * k + ((c->seed >> (k * 3 & 15)) & 255) / 256.f)); }      /* k turns a loop */
static const Stuff *stuff(const Ctx *c) { return &STUFF[c->p->stuff[c->seed % 3]]; }

/* a thing being hit: a handful of overtones, each dying in its own time */
static void strike(Ctx *c, const Stuff *m, float f, int at, float v, float pan, float ring)
{
    float gl, gr; pan_of(pan, &gl, &gr);
    for (int k = 0; k < 8; k++) {
        float q = f * m->r[k] * (1 + c->p->odd * .06f * sinf(k * 7.f + c->p->root));
        if (q > 15000 || q < 20) continue;
        float t60 = m->ring * ring / (1 + k * m->damp * 1.2f) * powf(300 / (f + 100), .25f), g = v * powf(m->bright, k) * .5f;
        int len = (int)(t60 * RATE); if (len > 5 * RATE) len = 5 * RATE;
        float d = expf(-6.9f / (t60 * RATE)), w = TAU * q / RATE, k1 = 2 * d * cosf(w), k2 = -d * d, y1 = 0, y2 = -g * sinf(w) / d, ww = k & 1 ? .8f : 1.2f;
        for (int i = 0, j = at % c->n; i < len; i++) { float s = k1 * y1 + k2 * y2; y2 = y1; y1 = s; s *= i < 24 ? i / 24.f : 1; c->o[2 * j] += s * gl * ww; c->o[2 * j + 1] += s * gr * (2 - ww); if (++j == c->n) j = 0; }
    }
    /* the knock itself */
    float lp = 0; for (int i = 0; i < 700; i++) { lp += (ru(&c->r, -1, 1) - lp) * (.15f + .5f * m->bright); put(c, at + i, lp * v * .13f * expf(-i / 110.f), gl, gr); }
}

/* what never stops is made a little longer than the loop, and the extra melts into its beginning */
static int more(const Ctx *c) { return c->n / 4 < 2400 ? c->n / 4 : 2400; }
static inline float seam(const Ctx *c, int i, int x) { return i < x ? sinf(TAU / 4 * i / x) : i >= c->n ? cosf(TAU / 4 * (i - c->n) / x) : 1; }

/* two-pole band filter whose sound is steady while it moves */
typedef struct { float a, b; } Band;
static inline float band(Band *s, float x, float f, float q) { float g = tanf(3.14159f * (f > 19000 ? 19000 : f) / RATE), h = 1 / (1 + g * (g + 1 / q)), b = h * (g * (x - s->b) + s->a), l = s->b + g * b; s->a = 2 * b - s->a; s->b = 2 * l - s->b; return b / q; }

/* ---------- the species ---------- */

/* the ground itself is the wave: a point circles over the hills, once for every turn of the note */
static void sing_ground(Ctx *c)
{
    enum { T = 512 };
    int voices = 3, hop = 1200, hops = c->n / hop + 1;
    float R = (c->wx < c->wy ? c->wx : c->wy) * .5f, ca = cosf(c->a), sa = sinf(c->a);
    for (int v = 0; v < voices && !*c->drop; v++) {
        float f = pitch(c, .12f + .3f * v + .2f * c->l.note[v % c->l.n].p, c->p->root * 1.2f, c->p->root * 9), tb[2][T], rx = R * ru(&c->r, .3f, .95f), ry = R * ru(&c->r, .3f, .95f), ph = rf(&c->r), gl, gr;
        int lob = ri(&c->r, 1, 4), r = 1 + (int)(f / 70); double turns = floor((double)f * c->n / RATE + .5), inc = turns / c->n;
        if (inc <= 0) inc = 1. / c->n;
        pan_of(.5f + (v - 1) * .34f, &gl, &gr);
        memset(tb, 0, sizeof(tb));
        for (int h = 0; h <= hops && !*c->drop; h++) {
            float t = (float)(h % hops) / hops, raw[T], mean = 0, sq = 0, *q = tb[h & 1];
            float ox = c->x + (circle(c, 1, t) - .5f) * c->wx * .5f, oy = c->y + (circle(c, 2, t) - .5f) * c->wy * .5f, big = .55f + .45f * circle(c, 1 + v, t);
            for (int i = 0; i < T; i++) { float A = TAU * i / T, e = 1 + .35f * sinf(A * lob), u = rx * big * e * cosf(A), w = ry * big * e * sinf(A); raw[i] = world_height(c->w, ox + u * ca + w * sa, oy + u * sa - w * ca, R * .03f); mean += raw[i] / T; }
            for (int i = 0; i < T; i++) { float s = 0; for (int k = -r; k <= r; k++) s += raw[(i + k) & (T - 1)]; q[i] = s / (2 * r + 1) - mean; sq += q[i] * q[i] / T; }
            float g = .30f / (sqrtf(sq) + .02f);
            for (int i = 0; i < T; i++) q[i] *= g;
            if (!h) { memcpy(tb[1], tb[0], sizeof(tb[0])); continue; }
            float sw = .25f + .75f * powf(circle(c, 1 + (v + (c->seed >> 5)) % 3, t), 1.5f);
            for (int i = 0; i < hop; i++) {
                int j = (h - 1) * hop + i; if (j >= c->n) break;
                float p = (float)fmod(ph + inc * j, 1) * T, m = (float)i / hop; int a = (int)p & (T - 1), b = (a + 1) & (T - 1); float fr = p - floorf(p);
                const float *N = tb[h & 1], *O = tb[!(h & 1)];
                put(c, j, ((O[a] + (O[b] - O[a]) * fr) * (1 - m) + (N[a] + (N[b] - N[a]) * fr) * m) * sw, gl, gr);
            }
        }
    }
}

static void sing_bells(Ctx *c)
{
    const Stuff *m = stuff(c);
    float lo = c->p->root * (m->ring < .6f ? 2 : 3), hi = lo * 9;
    for (int i = 0; i < c->l.n && !*c->drop; i++) { Note *q = &c->l.note[i]; strike(c, m, pitch(c, q->p, lo, hi), (int)(q->t * c->n), q->v * (q->line == 0 ? 1.2f : .9f), q->pan, .5f + q->len * 2.2f); }
}

/* plucked: the pluck is the code's own row of black and white */
static void sing_strings(Ctx *c)
{
    const Stuff *m = stuff(c); static float d[4096];
    for (int i = 0; i < c->l.n && !*c->drop; i++) {
        Note *q = &c->l.note[i];
        float f = pitch(c, q->p, c->p->root * 1.5f, c->p->root * 14), gl, gr, lp = 0, L = RATE / f, ap = 0, bend = rf(&c->r) < .3f ? ru(&c->r, -.05f, .05f) : 0, damp = .18f + .5f * m->bright, dc = 0; int at = (int)(q->t * c->n), w = 0;
        if (L > 4000 || L < 6) continue;
        int len = (int)((.5f + 3.2f * q->len + m->ring * .4f) * RATE), from = (int)(rf(&c->r) * c->w->tiny_n), li = (int)L; if (len > 5 * RATE) len = 5 * RATE;
        float fb = powf(.001f, L / RATE / (len / (float)RATE)); if (fb > .9992f) fb = .9992f;
        for (int k = 0; k < 4096; k++) { float s = k < li ? (c->w->tiny[(from + k * 40 / li) % c->w->tiny_n] ? 1.f : -1.f) * .6f + ru(&c->r, -.5f, .5f) : 0; ap += (s - ap) * (.25f + .7f * q->v * m->bright); d[k] = ap; dc += k < li ? ap / li : 0; }
        for (int k = 0; k < li; k++) d[k] -= dc;
        w = li;
        pan_of(q->pan, &gl, &gr);
        for (int k = 0; k < len; k++) {
            float D = L * (1 - bend * expf(-k / 9000.f)) * (1 + .0012f * sinf(k * .0007f)) - .5f, p = w - D; while (p < 0) p += 4096;
            int a = (int)p; float fr = p - a, s = d[a & 4095] + (d[(a + 1) & 4095] - d[a & 4095]) * fr;
            lp += (s - lp) * (damp + .3f); d[w] = lp * fb; w = (w + 1) & 4095;
            put(c, at + k, s * q->v * (k > len - 2000 ? (len - k) / 2000.f : 1), gl, gr);
        }
    }
}

/* throats: a buzz shaped by a mouth that keeps moving */
static void sing_choir(Ctx *c)
{
    static const float MOUTH[6][3] = { { 800, 1150, 2900 }, { 400, 1650, 2700 }, { 320, 1950, 2900 }, { 450, 800, 2830 }, { 325, 700, 2530 }, { 640, 1190, 2390 } };
    int singers = 5, words = c->sec < 1 ? 1 : c->sec < 5 ? 2 : 4;
    float whisper = rf(&c->r) * .35f, size = c->p->size;
    for (int v = 0; v < singers && !*c->drop; v++) {
        float gl, gr, f[4], ph = rf(&c->r), jit = 0, lp = 0; Band b[3] = { { 0, 0 } }; pan_of((v + .5f) / singers, &gl, &gr);
        for (int k = 0; k < words; k++) f[k] = pitch(c, (v + .3f) / singers * .8f + .25f * line_at(&c->l, v, (k + .5f) / words), c->p->root * 1.6f, c->p->root * 9);
        float now = f[words - 1], det = ru(&c->r, -.006f, .006f);
        int m0 = ri(&c->r, 0, 6), X = more(c);
        for (int i = -RATE / 3; i < c->n + X; i++) {
            float t = (float)((i + c->n) % c->n) / c->n; int k = (int)(t * words) % words;
            now += (f[k] - now) * .00035f;
            if (!(i & 255)) jit = ru(&c->r, -.004f, .004f);
            float vib = 1 + det + jit * .4f + .006f * sinf(i * (.00068f + v * .00005f)), inc = now * vib / RATE;
            ph += inc; if (ph >= 1) ph -= 1;
            float buzz = ph < .5f ? ph * 2 : 0; buzz = (buzz * buzz - .167f) * 2;        /* a soft push of air */
            buzz += (rf(&c->r) - .5f) * whisper;
            lp += (buzz - lp) * .5f;
            float mv = line_at(&c->l, v, t) * 5 + m0; int a = (int)mv % 6, bb = (a + 1) % 6; float fr = mv - floorf(mv), s = 0;
            static const float G[3] = { 1, .7f, .35f };
            for (int q = 0; q < 3; q++) s += band(&b[q], lp, (MOUTH[a][q] + (MOUTH[bb][q] - MOUTH[a][q]) * fr) / size, 8 + 3 * q) * G[q];
            if (i >= 0) put(c, i, s * 2.2f * (.35f + .65f * circle(c, 1 + v % 3, t)) * seam(c, i, X), gl, gr);
        }
    }
}

/* the patch as a picture of sound: across is time, away is pitch, and what stands out shines */
static void sing_aurora(Ctx *c)
{
    enum { P = 44, C = 64 };
    float ca = cosf(c->a), sa = sinf(c->a), fine = c->wx * .006f, sharp = 1.6f + rf(&c->r) * 1.6f; int base = step_at(c->p, c->p->root * 2.4f), skip = SCALE[c->p->scale].n > 6 ? 2 : 1;
    for (int k = 0; k < P && !*c->drop; k++) {
        float f = planet_note(c->p, base + k * skip) * c->up, e[C], mean = 0, pk = 1e-4f, gl, gr; if (f > 9000) break;
        for (int j = 0; j < C; j++) { float u = ((j + .5f) / C - .5f) * c->wx, v = ((k + .5f) / P - .5f) * c->wy; e[j] = world_height(c->w, c->x + u * ca + v * sa, c->y + u * sa - v * ca, fine); mean += e[j] / C; }
        for (int j = 0; j < C; j++) { e[j] = fabsf(e[j] - mean) + .3f * fabsf(e[j] - e[(j + 1) % C]); if (e[j] > pk) pk = e[j]; }
        double turns = floor((double)f * c->n / RATE + .5), w = turns / c->n * 6.283185307179586, p = rf(&c->r) * 6.28; float g = .16f / powf(1 + k, .42f) * ru(&c->r, .4f, 1);
        pan_of(rf(&c->r), &gl, &gr);
        double cr = cos(w), ci = sin(w), xr = cos(p), xi = sin(p); float env = 0;
        for (int i = 0; i < c->n; i++) {
            if (!(i & 63)) { float t = (float)i / c->n * C; int a = (int)t % C; float fr = t - floorf(t); fr = fr * fr * (3 - 2 * fr); env = powf((e[a] + (e[(a + 1) % C] - e[a]) * fr) / pk, sharp); if (pk < .012f) env *= pk / .012f; }
            double q = xr * cr - xi * ci; xi = xr * ci + xi * cr; xr = q;
            float s = (float)xi * env * g; c->o[2 * i] += s * gl; c->o[2 * i + 1] += s * gr;
        }
    }
}

/* they call, and something answers */
static void sing_creatures(Ctx *c)
{
    int who = 2 + (c->seed >> 3) % 2, calls = 1 + (int)(c->sec * .55f * powf(1.35f, c->busy));
    for (int k = 0; k < who && !*c->drop; k++) {
        float f0 = pitch(c, rf(&c->r), 260 / c->p->size, 2600 / c->p->size), rate = ru(&c->r, .04f, .19f) * c->p->size, buzz = rf(&c->r) < .5f ? 0 : ru(&c->r, .5f, 5), ratio = ru(&c->r, .25f, 3.1f), pan = (k + ru(&c->r, .2f, .8f)) / who; int kind = ri(&c->r, 0, 5), from = ri(&c->r, 0, c->w->tiny_n), syl = ri(&c->r, 2, 8);
        for (int q = 0; q < calls; q++) {
            float at = ((q + (float)k / who) / calls + ru(&c->r, -.02f, .02f)) * c->n, loud = ru(&c->r, .5f, 1), gl, gr; pan_of(pan, &gl, &gr);
            for (int s = 0; s < syl; s++) {
                int one = c->w->tiny[(from + s) % c->w->tiny_n], len = (int)((one ? 1.7f : .75f) * rate * RATE), step = c->w->tiny[(from + s * 3 + 5) % c->w->tiny_n]; float f = f0 * (step ? 1.25f : 1) * (1 + .02f * s); double p = 0, m = 0;
                for (int i = 0; i < len; i++) {
                    float t = (float)i / len, env = sinf(3.14159f * powf(t, .6f)), g;
                    switch (kind) { case 0: g = 1 + .7f * t; break; case 1: g = 1.6f - .8f * t; break; case 2: g = 1 + .10f * sinf(t * TAU * 7); break; case 3: g = 1 + .5f * sinf(3.14159f * t); break; default: g = t < .5f ? 1 : 1.5f; }
                    m += f * ratio * g / RATE; p += f * g / RATE;
                    float x = sinf(TAU * (float)(p - floor(p)) + buzz * env * sinf(TAU * (float)(m - floor(m))));
                    put(c, (int)at + i, x * env * loud * .5f, gl, gr);
                }
                at += len * (one ? 1.15f : 1.5f);
            }
        }
    }
}

/* drops: each rises as it closes, as bubbles do */
static void sing_rain(Ctx *c)
{
    float deep = powf(2, ru(&c->r, -2.2f, .8f)) / c->p->size, way = rf(&c->r) < .35f ? -.6f : rf(&c->r) < .5f ? .15f : 1.3f, slow = powf(2, ru(&c->r, -1, 2.2f)); int n = (int)(c->sec * (14 + 90 * c->l.rough) * powf(1.5f, c->busy) / sqrtf(slow)) + 2; const Stuff *m = stuff(c);
    if (n > 1500) n = 1500;
    for (int k = 0; k < n && !*c->drop; k++) {
        float t = rf(&c->r), thick = line_at(&c->l, ri(&c->r, 0, LINES), t); if (rf(&c->r) > .25f + thick) continue;
        float f = pitch(c, .15f + .85f * rf(&c->r) * (.4f + .6f * thick), 300 * deep, 5200 * (deep > 1 ? 1 : .4f + .6f * deep)), dec = ru(&c->r, .008f, .05f) * RATE * slow, v = powf(rf(&c->r), 2) * .8f + .08f, rise = ru(&c->r, 0, .7f) * way, gl, gr; int len = (int)(dec * 5); double p = 0;
        pan_of(rf(&c->r), &gl, &gr);
        for (int i = 0; i < len; i++) { p += f * (1 + rise * i / len) / RATE; put(c, (int)(t * c->n) + i, sinf(TAU * (float)(p - floor(p))) * v * expf(-i / dec) * (i < 30 ? i / 30.f : 1), gl, gr); }
    }
    for (int i = 0; i < c->l.n && i < 6; i++) { Note *q = &c->l.note[i]; strike(c, m, pitch(c, q->p, 400, 2400), (int)(q->t * c->n), q->v * .35f, q->pan, .6f); }
}

/* the code's ons and offs, driving something heavy */
static void sing_machine(Ctx *c)
{
    int three = c->seed % 3 == 0, steps = c->sec < .4f ? 4 : c->sec < 1.4f ? 8 : c->sec < 3.5f ? 16 : c->sec < 7 ? 32 : 64, tn = c->w->tiny_n, from = ri(&c->r, 0, tn), stride = 1 + 2 * ri(&c->r, 0, 4); const uint8_t *b = c->w->tiny; const Stuff *m = stuff(c);
    if (three) steps = steps * 3 / 4;
    float kick = ru(&c->r, 1200, 9000), snap = ru(&c->r, 1, 9), dirt = ru(&c->r, .8f, 6), swing = ru(&c->r, 0, .3f), low = pitch(c, 0, c->p->root * .9f, c->p->root * 2), one = (float)c->n / steps, hiss = ru(&c->r, 1500, 7000), blipr = ru(&c->r, .5f, 4.2f);
    float dens = .55f + .11f * c->busy;
    for (int s = 0; s < steps && !*c->drop; s++) {
        int at = (int)((s + (s & 1 ? swing : 0)) * one), i0 = s % 16 * stride + from; float h = line_at(&c->l, s % LINES, (float)s / steps);
        if ((s % 8 == 0 || (b[i0 % tn] && b[(i0 + 3) % tn])) && rf(&c->r) < dens + .4f) { double p = 0; int len = (int)(kick * 5); for (int i = 0; i < len; i++) { p += low * (1 + snap * expf(-i / 600.f)) / RATE; put(c, at + i, tanhf(dirt * sinf(TAU * (float)(p - floor(p)))) * expf(-i / kick) * .7f, .7f, .7f); } }
        if (b[(i0 + 7) % tn] && rf(&c->r) < dens + .15f) { Band q = { 0, 0 }; float gl, gr, d = 250 + 2600 * h * h; pan_of(rf(&c->r), &gl, &gr); for (int i = 0; i < (int)d * 5; i++) put(c, at + i, band(&q, ru(&c->r, -1, 1), hiss, 1.6f) * expf(-i / d) * .7f, gl, gr); }
        if (b[(i0 + 11) % tn] && rf(&c->r) < dens) { float f = pitch(c, h, c->p->root * 3, c->p->root * 16), gl, gr, d = one * .3f; double p = 0, q = 0; pan_of((float)(s % 5) / 4, &gl, &gr); for (int i = 0; i < (int)(d * 4); i++) { p += f / RATE; q += f * blipr / RATE; float e = expf(-i / d); put(c, at + i, sinf(TAU * (float)(p - floor(p)) + 3 * e * sinf(TAU * (float)(q - floor(q)))) * e * .32f * (i < 40 ? i / 40.f : 1), gl, gr); } }
        if (s % 4 == 2 && b[(i0 + 5) % tn]) strike(c, m, pitch(c, h, c->p->root * 4, c->p->root * 12), at, .4f, .3f + .4f * h, .25f);
    }
}

/* somebody is sending. What they send is the code */
static void sing_signal(Ctx *c)
{
    float f0 = pitch(c, rf(&c->r), 300, 1500), f1 = f0 * planet_note(c->p, 2) / planet_note(c->p, 0), baud = ru(&c->r, 9, 34) * powf(1.3f, c->busy), fine = ru(&c->r, .3f, 7); int bits = (int)(baud * c->sec) + 1, from = ri(&c->r, 0, c->w->tiny_n), way = ri(&c->r, 0, 3);
    double p = 0, q = 0; float key = 0, f = f0, gl, gr; Band st = { 0, 0 }, sl = { 0, 0 };
    pan_of(ru(&c->r, .25f, .75f), &gl, &gr);
    int X = more(c);
    for (int i = 0; i < c->n + X && !(i % 4096 == 0 && *c->drop); i++) {
        float t = (float)(i % c->n) / c->n, sm = seam(c, i, X); int on = c->w->tiny[(from + (int)(t * bits)) % c->w->tiny_n], gap = circle(c, 2, t) < .22f;
        f += ((way == 0 ? f0 : on ? f1 : f0) - f) * .02f; key += ((way == 0 ? on && !gap : !gap) - key) * .006f;
        p += f / RATE; q += (f * .5f + fine) / RATE;
        float s = sinf(TAU * (float)(p - floor(p))); if (way == 2) s *= sinf(TAU * (float)(q - floor(q))) * 1.3f;
        put(c, i, s * key * .34f * sm, gl, gr);
        float n0 = ru(&c->r, -1, 1), sweep = 500 + 3800 * line_at(&c->l, 2, t), fade = (.05f + .20f * circle(c, 3, t)) * sm;      /* the empty band around it */
        put(c, i, band(&st, n0, sweep, 3) * fade, 1, .4f); put(c, i, band(&sl, n0, sweep * 1.31f, 3) * fade, .4f, 1);
    }
    for (int k = 0; k < 3 && !*c->drop; k++) {                             /* whistles between stations */
        float a = pitch(c, rf(&c->r), 200, 2600), b = a * ru(&c->r, .6f, 1.7f), l, r; int turn = ri(&c->r, 1, 3); double z = 0; pan_of(rf(&c->r), &l, &r);
        for (int i = 0; i < c->n; i++) { float t = (float)i / c->n, m = circle(c, turn, t + k * .3f); z += a * powf(b / a, m) / RATE; float e = powf(circle(c, turn + 1, t + k * .21f), 3), edge = t < .02f ? t / .02f : t > .98f ? (1 - t) / .02f : 1; put(c, i, sinf(TAU * (float)(z - floor(z))) * e * edge * .12f, l, r); }
    }
}

/* something being stroked until it sings */
static void sing_bowed(Ctx *c)
{
    const Stuff *m = stuff(c); int notes = ri(&c->r, 2, 6); float reg = powf(2, ru(&c->r, -.6f, 2.2f)), air = powf(6, ru(&c->r, -1, 1.2f));
    for (int v = 0; v < notes && !*c->drop; v++) {
        float f = pitch(c, (v + .2f + .6f * c->l.note[(v * 3) % c->l.n].p) / notes, c->p->root * 1.6f * reg, c->p->root * 7 * reg), gl, gr; pan_of((v + .5f) / notes, &gl, &gr);
        for (int k = 0; k < 5; k++) {
            float q = f * m->r[k], R, y1 = 0, y2 = 0, w, g; if (q > 11000) break;
            R = expf(-3.14159f * (1.1f + q * .0011f) * air / RATE); w = TAU * q / RATE; g = (1 - R) * 9 * powf(m->bright, k); float k1 = 2 * R * cosf(w), k2 = -R * R, bow = 0, wide = k & 1 ? .7f : 1.3f;
            for (int turn = 0; turn < 2; turn++) { Rnd z; rnd_seed(&z, c->seed + (uint32_t)(v * 31), (uint32_t)k); for (int i = 0; i < c->n; i++) {
                if (!(i & 31)) { float t = (float)i / c->n; bow = powf(circle(c, 1 + (v + k) % 3, t + v * .27f), 2) * (.3f + .7f * line_at(&c->l, v, t)) + .03f; }
                float x = (rf(&z) - .5f) * bow * g, y = x + k1 * y1 + k2 * y2 + 1e-18f; y2 = y1; y1 = y;
                if (turn) { c->o[2 * i] += y * gl * wide; c->o[2 * i + 1] += y * gr * (2 - wide); }
            } }
        }
    }
}

/* low, and not in a good mood */
static void sing_growl(Ctx *c)
{
    int parts = c->sec < 1 ? 1 : c->sec < 5 ? 2 : 4; float R = ru(&c->r, .24f, 3.6f), drive = ru(&c->r, 1.2f, 4), fb = ru(&c->r, 0, .9f), pulse = rf(&c->r) < .5f ? 0 : ru(&c->r, 3, 11) * powf(1.3f, c->busy);
    if (rf(&c->r) < .5f) R = roundf(R * 2) / 2 + .001f;
    if (pulse > 0) pulse = roundf(pulse * c->sec) / c->sec;
    for (int side = 0; side < 2 && !*c->drop; side++) {
        double p = 0, q = 0; float last = 0, f = 0, lp = 0, gl = side ? .35f : 1, gr = side ? 1 : .35f; int X = more(c);
        for (int i = -RATE / 4; i < c->n + X; i++) {
            float t = (float)((i + c->n) % c->n) / c->n, to; int k = (int)(t * parts) % parts;
            if (!(i & 63)) { to = pitch(c, .1f + .8f * line_at(&c->l, 1, (k + .5f) / parts), c->p->root * .8f, c->p->root * 3.4f) * (side ? 1.004f : 1); f = f ? f + (to - f) * .05f : to; }
            float idx = .4f + 7 * powf(line_at(&c->l, side ? 3 : 2, t), 1.4f), amp = pulse > 0 ? .25f + .75f * powf(.5f + .5f * cosf(TAU * pulse * t * c->sec), 3) : .5f + .5f * circle(c, 1, t);
            p += f / RATE; q += f * R / RATE;
            float x = sinf(TAU * (float)(p - floor(p)) + idx * sinf(TAU * (float)(q - floor(q)) + fb * last)); last = x;
            x = tanhf(x * drive * amp) * .42f; lp += (x - lp) * .45f;
            if (i >= 0) put(c, i, (lp + .2f * sinf(TAU * (float)(p - floor(p)))) * seam(c, i, X), gl, gr);
        }
    }
}

/* wind caught in pipes that change their length */
static void sing_storm(Ctx *c)
{
    static float d[4096]; float reg = powf(2, ru(&c->r, -1, 2)), hold = ru(&c->r, .93f, .995f), hard = ru(&c->r, .25f, 1.4f), far = rf(&c->r); int pipes = ri(&c->r, 1, 5);
    for (int v = 0; v < pipes && !*c->drop; v++) {
        float f0 = pitch(c, (v + rf(&c->r) * (1 + far * 2)) / pipes * .8f, c->p->root * 1.5f * reg, c->p->root * 7 * reg), f1 = pitch(c, (v + rf(&c->r) * (1 + far * 2)) / pipes * .8f, c->p->root * 1.5f * reg, c->p->root * 7 * reg), gl, gr, lp = 0, hp = 0; int w = 0, turns = 1 + v % 2; Band b = { 0, 0 };
        pan_of((v + .5f) / pipes, &gl, &gr); memset(d, 0, sizeof(d)); int X = more(c);
        for (int i = -RATE; i < c->n + X; i++) {
            float t = (float)((i % c->n + c->n) % c->n) / c->n, h = line_at(&c->l, v, t), f = f0 * powf(f1 / f0, circle(c, turns, t)), L = RATE / f; if (L > 4000) L = 4000;
            float gust = powf(circle(c, 1 + v, t + .2f * v), 2) * (.3f + h), x = band(&b, ru(&c->r, -1, 1), f * (1.5f + 5 * h), 1.5f) * gust, p = w - L; if (p < 0) p += 4096;
            int a = (int)p; float s = d[a & 4095] + (d[(a + 1) & 4095] - d[a & 4095]) * (p - a);
            lp += (s - lp) * .55f; hp += (lp - hp) * .004f; s = tanhf((lp - hp) * hold + x * hard); d[w] = s; w = (w + 1) & 4095;
            if (i >= 0) put(c, i, s * .5f * seam(c, i, X), gl, gr);
        }
    }
}

void species_sing(int kind, const World *w, const Planet *p, uint32_t seed, float x, float y, float a, float wx, float wy, float up, int busy, float *ring, int n, float gain, volatile int *drop)
{
    static void (*const VOICE[SPECIES])(Ctx *) = { sing_ground, sing_bells, sing_strings, sing_choir, sing_aurora, sing_creatures, sing_rain, sing_machine, sing_signal, sing_bowed, sing_growl, sing_storm, 0 };
    if (kind < 0 || kind >= SPECIES || !VOICE[kind]) return;
    Ctx *c = calloc(1, sizeof(*c)); float *o = calloc((size_t)n * 2, sizeof(float)); double sq = 0, ml = 0, mr = 0; float pk = 1e-5f;
    if (!c || !o) { free(c); free(o); return; }
    c->o = o; c->n = n; c->w = w; c->p = p; c->sec = (float)n / RATE; c->up = up; c->x = x; c->y = y; c->a = a; c->wx = wx; c->wy = wy; c->busy = busy; c->seed = seed; c->drop = drop;
    rnd_seed(&c->r, seed, 99);
    read_land(&c->l, w, p, &c->r, x, y, a, wx, wy, c->sec, busy);
    VOICE[kind](c);
    for (int i = 0; i < n; i++) { ml += o[2 * i]; mr += o[2 * i + 1]; }
    ml /= n; mr /= n;
    for (int i = 0; i < n; i++) { float l = o[2 * i] -= (float)ml, r = o[2 * i + 1] -= (float)mr; sq += l * l + r * r; if (fabsf(l) > pk) pk = fabsf(l); if (fabsf(r) > pk) pk = fabsf(r); }
    /* as loud as each other, but what's made of blows may stay full of holes */
    float rms = sqrtf((float)(sq / (n * 2))) + 1e-6f, g = .12f / rms; if (g * pk > 2.4f) g = 2.4f / pk;
    for (int i = 0; i < n * 2; i++) { float v = o[i] * g, b = fabsf(v); if (b > .45f) v = (v < 0 ? -1 : 1) * (.45f + .45f * tanhf((b - .45f) / .45f)); ring[i] += v * gain; }
    free(c); free(o);
}
