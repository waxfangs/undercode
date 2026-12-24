/* UNDERCODE - see voice.h */
#include <math.h>
#include <stdlib.h>
#include <string.h>
#include "par.h"
#include "voice.h"

#define TAB 512
#define GRAINS 80
#define CTRL 256                                 /* how often it looks where you are: 5 ms */
static const float JUST[7] = { 1, 9 / 8.f, 5 / 4.f, 4 / 3.f, 3 / 2.f, 5 / 3.f, 15 / 8.f };
static const char *const JNAME[7] = { "1", "9/8", "5/4", "4/3", "3/2", "5/3", "15/8" };

typedef struct {
    Ear now, to; float loud, want, speed;
    float tab[2][TAB]; int which; float mixp;    /* the wave, and the one it's melting into */
    double ph, ph2; float keep, keep_to, lp[4], cut, tone, sub;
    double next; Rnd r;
} Voice;
typedef struct { int on, who; double p, inc; int n, len; float l, r, k; } Grain;
#define ROOM 8192
#define NSPARK 64
struct Engine {
    const World *w; const float *mother;
    Voice v[1 + CLOUDS]; Grain g[GRAINS];
    int pitch, size, fresh; float hz, narrow;
    float d[4][ROOM], damp[4], dc[2], dcx[2]; int at;
    float bx, by, bcx, bcy;                      /* the patch, if there is one */
    float air, air_to, deep, rush, wa, wb, wt, sv[4]; double h1, h2, h3; uint32_t ns;
    Spark spark[NSPARK]; volatile unsigned sw, sr;
};

static int fl7(int p) { return p >= 0 ? p / 7 : -((6 - p) / 7); }
static float ratio(int p) { int o = fl7(p); return JUST[p - 7 * o] * powf(2, o); }
float voice_hz(const World *w, int pitch) { static const float R[5] = { 55, 61.875f, 65.185f, 73.333f, 82.5f }; return R[(w->seed >> 7) % 5] * ratio(pitch); }
const char *voice_pitch_name(int p) { return JNAME[p - 7 * fl7(p)]; }

Engine *voice_new(void)
{
    Engine *e = calloc(1, sizeof(*e));
    if (e) { e->narrow = 1; e->hz = 55; for (int i = 0; i <= CLOUDS; i++) rnd_seed(&e->v[i].r, 77, (uint32_t)i); }
    return e;
}
void voice_free(Engine *e) { free(e); }
void voice_seed(Engine *e, uint32_t s) { for (int i = 0; i <= CLOUDS; i++) rnd_seed(&e->v[i].r, s, (uint32_t)i); }
void voice_shape(Engine *e, int pitch, int size) { e->pitch = pitch; e->size = size; }
void voice_box(Engine *e, float cx, float cy, float wx, float wy) { e->bcx = cx; e->bcy = cy; e->bx = wx; e->by = wy; }
void voice_air(Engine *e, float loud, float deep, float rush) { e->air_to = loud; e->deep = deep; e->rush = rush; }
void voice_narrow(Engine *e, float k) { e->narrow = k; }
void voice_world(Engine *e, const World *w, const float *mother)
{
    e->w = w; e->mother = mother;
    for (int i = 0; i < GRAINS; i++) e->g[i].on = 0;
    for (int i = 0; i <= CLOUDS; i++) { e->v[i].loud = e->v[i].want = 0; memset(e->v[i].tab, 0, sizeof(e->v[i].tab)); e->v[i].next = 0; }
    if (w && !w->empty) e->hz = voice_hz(w, e->pitch);
}
void voice_ear(Engine *e, int who, const Ear *at, float loud) { e->v[who].to = *at; e->v[who].want = loud; }
void voice_jump(Engine *e, int who) { e->v[who].now = e->v[who].to; e->v[who].speed = 0; }

int voice_spark(Engine *e, Spark *s)
{
    if (e->sr == e->sw) return 0;
    __sync_synchronize();
    *s = e->spark[e->sr % NSPARK]; e->sr++;
    return 1;
}

static float ease(float a, float b, float x) { x = (x - a) / (b - a); x = x < 0 ? 0 : x > 1 ? 1 : x; return x * x * (3 - 2 * x); }
static float wide_at(float z) { return 132 * powf(2, -6.1f * z); }

/* the line across the screen, as one turn of a wave */
static void listen(Engine *e, Voice *v)
{
    float *t = v->tab[!v->which], wide = wide_at(v->now.z) * .82f * e->narrow, c = cosf(v->now.a), s = sinf(v->now.a), mean = 0, sq = 0, raw[TAB];
    if (e->bx > 0) wide = e->bx * .7f;
    if (wide > e->w->w * 1.02f) wide = e->w->w * 1.02f;
    for (int i = 0; i < TAB; i++) {
        float d = ((i + .5f) / TAB - .5f) * wide;
        raw[i] = world_ink(e->w, v->now.x + c * d, v->now.y + s * d) ? 1.f : -1.f;
        mean += raw[i];
    }
    mean /= TAB;
    /* the higher the note, the rounder the corners: or it would hiss with notes that aren't there */
    int r = 1 + (int)(e->hz / 90);
    if (r > 12) r = 12;
    for (int i = 0; i < TAB; i++) { float a = 0; for (int k = -r; k <= r; k++) a += raw[(i + k) & (TAB - 1)] * (r + 1 - abs(k)); t[i] = a / ((r + 1) * (r + 1)) - mean; sq += t[i] * t[i]; }
    float rms = sqrtf(sq / TAB), g = rms > .05f ? .42f / (rms + .12f) : 0;
    for (int i = 0; i < TAB; i++) t[i] *= g;
    v->which = !v->which; v->mixp = 1;
}

static void sow(Engine *e, Voice *v, int who, int late)
{
    Grain *g = NULL;
    for (int i = 0; i < GRAINS; i++) if (!e->g[i].on) { g = &e->g[i]; break; }
    if (!g) return;
    Rnd *r = &v->r;
    float z = v->now.z, wide = wide_at(z), c = cosf(v->now.a), s = sinf(v->now.a), deep = ease(.2f, 1, z);
    float across = (rf(r) + rf(r) - 1) * .5f * wide * e->narrow, away = ((rf(r) + rf(r)) * .55f - .25f) * wide * e->narrow;
    if (e->bx > 0) { across = (rf(r) + rf(r) - 1) * .22f * e->bx; away = (rf(r) + rf(r) - 1) * .5f * e->by; }
    float x = v->now.x + c * across + s * away, y = v->now.y + s * across - c * away;
    float h = world_height(e->w, x, y, wide * .004f), look = h - world_height(e->w, x + wide * .02f, y, wide * .004f);
    /* how high the ground is there decides the note: canyon floors hum, tower tops ring */
    static const float STEP[8] = { .5f, .75f, 1, 1.25f, 1.5f, 2, 2.5f, 3 };
    float up = (h + 2.3f) / 2.5f * 6.5f + (rf(r) - .5f);
    int k = up < 0 ? 0 : up > 7 ? 7 : (int)up;
    float rate = STEP[k] * ratio(e->pitch);
    if (fabsf(look) > .15f) rate *= 2;                                   /* right on an edge */
    if (z > .72f && rf(r) < (z - .72f) * 2.2f) rate *= rf(r) < .5f ? 2 : 4;
    rate *= 1 + v->speed * .10f * (rf(r) - .3f);                         /* flying bends it */
    float dur = .62f * powf(.022f, powf(deep, 1.15f)) * powf(1.5f, e->size) * ru(r, .65f, 1.45f);
    g->n = (int)(dur * RATE);
    if (g->n < 160) g->n = 160;
    if (g->n > 3 * RATE) g->n = 3 * RATE;
    float from = (x / e->w->w + .5f) * MOTHER + (y / e->w->h) * RATE * .9f + ru(r, -.02f, .02f) * RATE;
    if (e->w->rows > 1) from = ((floorf((y + e->w->h / 2) / e->w->cell) + (x / e->w->w + .5f)) / e->w->rows) * MOTHER;
    g->p = fmodf(from + 4.f * MOTHER, MOTHER);
    g->inc = h < -.9f && rf(r) < .3f ? -rate : rate;                     /* down in the holes some go backwards */
    g->len = g->n;
    float pan = .5f + across / wide * .9f, near = 1 - .5f * fabsf(across) / (wide * .5f);
    if (e->bx > 0) {
        /* bare ground says little; edges, towers and cracks say a lot */
        float t = wide * .012f, m = fabsf(h - world_height(e->w, x - t, y, t * .2f)) + fabsf(h - world_height(e->w, x, y + t, t * .2f)) + fabsf(look);
        near = .34f + .95f * (m > .35f ? 1 : m / .35f);
        pan = .5f + ((x - e->bcx) * c + (y - e->bcy) * s) / e->bx * .8f;
    }
    pan = pan < .04f ? .04f : pan > .96f ? .96f : pan;
    g->k = 1.75f * near * v->loud / sqrtf(1 + dur * 22) * (rate > 2.2f ? .62f : 1) * (1 + .55f * deep);
    g->l = cosf(pan * (float)M_PI / 2) * g->k; g->r = sinf(pan * (float)M_PI / 2) * g->k;
    g->who = who; g->on = 1 + late;
    if (e->sw - e->sr < NSPARK) { e->spark[e->sw % NSPARK] = (Spark){ x, y, near, who }; __sync_synchronize(); e->sw++; }
}

static void block(Engine *e, float *o, int n)
{
    float wet = 0, all = 0;
    memset(o, 0, (size_t)n * 2 * sizeof(float));
    if (e->w && !e->w->empty) {
        float hz = voice_hz(e->w, e->pitch);
        e->hz += (hz - e->hz) * .12f;
        for (int who = 0; who <= CLOUDS; who++) {
            Voice *v = &e->v[who];
            if (v->want <= 0 && v->loud < .0005f) { v->loud = 0; continue; }
            float g = v->want > v->loud ? .035f : .02f, was = v->loud, px = v->now.x, py = v->now.y;
            v->loud += (v->want - v->loud) * g;
            v->now.x += (v->to.x - v->now.x) * .16f; v->now.y += (v->to.y - v->now.y) * .16f;
            v->now.z += (v->to.z - v->now.z) * .16f; v->now.a += (v->to.a - v->now.a) * .16f;
            float z = v->now.z, wide = wide_at(z), sp = hypotf(v->now.x - px, v->now.y - py) / wide * RATE / n;
            v->speed += (sp - v->speed) * .1f;
            if (v->mixp <= 0) listen(e, v);
            /* the tone, until it has all crumbled */
            float tone = 1 - ease(.17f, .52f, z), fray = ease(.12f, .5f, z) * .9f, cut = 500 * powf(2, 1.2f + z * 7.5f), ta = v->tone;
            v->tone += (tone - v->tone) * .1f;
            if (cut > 9000) cut = 9000;
            v->cut += (cut - v->cut) * .1f;
            float k = 1 - expf(-2 * (float)M_PI * v->cut / RATE);
            double inc = e->hz / RATE * TAB, inc2 = inc * 1.0031;
            if (v->tone > .001f) for (int i = 0; i < n; i++) {
                float q = (float)i / n, a = (was + (v->loud - was) * q) * (ta + (v->tone - ta) * q) * .30f;
                const float *A = v->tab[v->which], *B = v->tab[!v->which];
                int p = (int)v->ph, p2 = (int)v->ph2; float f = (float)(v->ph - p), f2 = (float)(v->ph2 - p2), m = v->mixp > 0 ? v->mixp : 0;
                float l = (A[p] + (A[(p + 1) & (TAB - 1)] - A[p]) * f) * (1 - m) + (B[p] + (B[(p + 1) & (TAB - 1)] - B[p]) * f) * m;
                float r = (A[p2] + (A[(p2 + 1) & (TAB - 1)] - A[p2]) * f2) * (1 - m) + (B[p2] + (B[(p2 + 1) & (TAB - 1)] - B[p2]) * f2) * m;
                v->mixp -= 1.f / 1400;
                v->ph += inc; v->ph2 += inc2;
                if (v->ph2 >= TAB) v->ph2 -= TAB;
                if (v->ph >= TAB) { v->ph -= TAB; v->keep_to = rf(&v->r) < fray ? .0f : 1; }      /* turns of the wave begin to go missing */
                v->keep += (v->keep_to - v->keep) * .006f;
                v->sub += (float)(e->hz * .5f / RATE); if (v->sub >= 1) v->sub -= 1;
                float w = v->sub * 4 - 2; w = (w < 0 ? -1 : 1) * w; w = 1 - w;                    /* a soft hum an octave below */
                w = w * (1.5f - .5f * w * w) * .34f;
                v->lp[0] += (l - v->lp[0]) * k; v->lp[1] += (v->lp[0] - v->lp[1]) * k;
                v->lp[2] += (r - v->lp[2]) * k; v->lp[3] += (v->lp[2] - v->lp[3]) * k;
                float kp = v->keep;
                o[2 * i] += (v->lp[1] * kp + w) * a; o[2 * i + 1] += (v->lp[3] * kp + w) * a;
            } else v->mixp -= n / 1400.f;
            /* the grains */
            float dust = ease(.14f, .42f, z), often = (11 + 62 * ease(.3f, 1, z)) * dust * (who ? .7f : 1);
            if (e->mother && dust > .01f) {
                v->next -= n * often / RATE;
                while (v->next <= 0) { sow(e, v, who, (int)(rf(&v->r) * n)); v->next += ru(&v->r, .3f, 1.7f); }
            }
            wet += v->loud * (.16f + .34f * ease(.2f, .9f, z)); all += v->loud;
        }
    }
    for (int j = 0; j < GRAINS; j++) {
        Grain *g = &e->g[j];
        if (!g->on) continue;
        int i = g->on - 1;
        g->on = 1;
        /* quick up, slow down */
        float up = .22f * g->len, dn = g->len - up;
        for (; i < n; i++) {
            float t = (float)(g->len - g->n), w = t < up ? t / up : (float)g->n / dn;
            w = w * w * (3 - 2 * w);
            int p = (int)g->p, q = p + 1 < MOTHER ? p + 1 : 0;
            float s = (e->mother[p] + (e->mother[q] - e->mother[p]) * (float)(g->p - p)) * w;
            o[2 * i] += s * g->l; o[2 * i + 1] += s * g->r;
            g->p += g->inc;
            if (g->p >= MOTHER) g->p -= MOTHER; else if (g->p < 0) g->p += MOTHER;
            if (g->p >= MOTHER) g->p = 0;
            if (--g->n <= 0) { g->on = 0; break; }
        }
    }
    /* cold air: wind far off, and a hum so low and thin you're not sure of it */
    if (e->air > 1e-4f || e->air_to > 0) {
        e->wt += n / (float)RATE;
        float t = e->wt, f1 = 250 + 210 * sinf(t * .11f) * sinf(t * .067f + 1) + 420 * e->rush, f2 = 310 + 230 * sinf(t * .083f + 2) * sinf(t * .059f) + 380 * e->rush;
        float g1 = 2 * sinf((float)M_PI * f1 / RATE), g2 = 2 * sinf((float)M_PI * f2 / RATE), gust = .5f + .35f * sinf(t * .19f) * sinf(t * .13f + .5f) + .8f * e->rush, hum = .55f + .45f * sinf(t * .071f), hz = e->hz > 30 ? e->hz : 55;
        float swell = .5f + .5f * sinf(t * .047f + 1.2f);
        if (!e->ns) e->ns = 1;
        for (int i = 0; i < n; i++) {
            e->air += (e->air_to - e->air) * (e->air_to > e->air ? .000014f : .00006f);
            e->ns ^= e->ns << 13; e->ns ^= e->ns >> 17; e->ns ^= e->ns << 5;
            float a = (int32_t)e->ns * (1 / 2147483648.f), b = (int32_t)(e->ns * 2654435761u) * (1 / 2147483648.f);
            e->sv[0] += g1 * e->sv[1]; e->sv[1] += g1 * (a - e->sv[0] - .32f * e->sv[1]);
            e->sv[2] += g2 * e->sv[3]; e->sv[3] += g2 * (b - e->sv[2] - .32f * e->sv[3]);
            e->h1 += hz / RATE; e->h2 += hz * 1.5035 / RATE; e->h3 += hz * 8.02 / RATE;
            if (e->h1 >= 1) e->h1 -= 1;
            if (e->h2 >= 1) e->h2 -= 1;
            if (e->h3 >= 1) e->h3 -= 1;
            float s1 = sinf(2 * (float)M_PI * (float)e->h1), s2 = sinf(2 * (float)M_PI * (float)e->h2), s3 = sinf(2 * (float)M_PI * (float)e->h3);
            float low = (s1 * .020f * hum + s2 * .012f * (1 - hum * .6f)) * (.6f + .6f * e->deep) + s3 * .0016f * swell * swell, w = .030f * gust * (1.1f - .5f * e->deep);
            o[2 * i] += (e->sv[1] * w + low) * e->air; o[2 * i + 1] += (e->sv[3] * w + low) * e->air;
        }
    }
    /* the white room around it */
    static const int len[4] = { 3571, 4513, 5779, 7349 };
    wet = all > .001f ? wet / all : .7f;
    e->fresh = 0;
    for (int i = 0; i < n; i++) {
        float l = o[2 * i], r = o[2 * i + 1], q[4], s = 0;
        for (int c = 0; c < 4; c++) { q[c] = e->d[c][(e->at - len[c]) & (ROOM - 1)]; e->damp[c] += (q[c] - e->damp[c]) * .38f; s += e->damp[c]; }
        for (int c = 0; c < 4; c++) e->d[c][e->at] = (c & 1 ? r : l) * .8f + (e->damp[c] - s * .5f) * .88f + 1e-20f;
        e->at = (e->at + 1) & (ROOM - 1);
        l = l * (1 - wet * .4f) + (q[0] + q[2]) * wet * .62f; r = r * (1 - wet * .4f) + (q[1] + q[3]) * wet * .62f;
        e->dc[0] = l - e->dcx[0] + .9975f * e->dc[0]; e->dcx[0] = l; e->dc[1] = r - e->dcx[1] + .9975f * e->dc[1]; e->dcx[1] = r;
        o[2 * i] = e->dc[0]; o[2 * i + 1] = e->dc[1];
    }
}
void voice_run(Engine *e, float *o, int n) { while (n > 0) { int m = n > CTRL ? CTRL : n; block(e, o, m); o += 2 * m; n -= m; } }

/* ---------- the mother of all grains ---------- */

float *voice_mother(const World *w)
{
    enum { MODES = 14 };
    if (w->empty) return NULL;
    float *o = calloc(MOTHER, sizeof(float)), *hit = calloc(MOTHER, sizeof(float));
    if (!o || !hit) { free(o); free(hit); return NULL; }
    float base = voice_hz(w, 0) * 2;
    int cells = w->cols * w->rows;
    double each = (double)MOTHER / cells;
    /* every black run is struck where it starts, harder if it's wide */
    for (int pass = 0; pass < MODES; pass++) {
        /* which bells this code has: from its own letters */
        int c = (unsigned char)w->code[pass % strlen(w->code)] + pass * 5;
        float f = base * JUST[c % 7] * (1 << (pass / 4)) * (1 + .0012f * ((c * 7) % 5 - 2));
        float ring = 2.6f / (1 + pass * .28f), rr = expf(-6.9f / (ring * RATE)), th = 2 * (float)M_PI * f / RATE, a1 = 2 * rr * cosf(th), a2 = -rr * rr, y1 = 0, y2 = 0, g = sinf(th) * .9f / (1 + pass * .22f);
        memset(hit, 0, MOTHER * sizeof(float));
        for (int i = 0; i < cells; i++) {
            if (!w->ink[i] || (i % w->cols && w->ink[i - 1])) continue;
            int run = 1; while (i + run < cells && (i + run) % w->cols && w->ink[i + run]) run++;
            if ((run + i / w->cols + i) % 4 != pass % 4 && run < 4) continue;      /* thin ones only wake some of them */
            hit[(int)(i * each)] += .35f + .2f * (run > 5 ? 5 : run);
        }
        for (int turn = 0; turn < 2; turn++) for (int i = 0; i < MOTHER; i++) {   /* twice round, so the end rings into the start */
            float y = hit[i] * g + a1 * y1 + a2 * y2 + 1e-20f; y2 = y1; y1 = y;
            if (turn) o[i] += y;
        }
    }
    float sq = 0;
    for (int i = 0; i < MOTHER; i++) sq += o[i] * o[i] * 1e-5f;
    float k = .17f / sqrtf(sq * 1e5f / MOTHER + 1e-12f);
    /* and the stripes themselves, rasping quietly underneath */
    float lp = 0, lp2 = 0; double ph = 0, inc = base / 2 / RATE;
    for (int i = 0; i < MOTHER; i++) {
        ph += inc; if (ph >= 1) ph -= 1;
        int row = w->rows == 1 ? 0 : (int)((double)i / MOTHER * w->rows), c = (int)(ph * w->cols);
        lp += ((w->ink[row * w->cols + c] ? 1 : -1) - lp) * .22f; lp2 += (lp - lp2) * .22f;
        float swell = .5f + .5f * sinf(i * 2 * (float)M_PI * 5 / MOTHER);
        float s = o[i] * k + lp2 * .055f * swell;
        o[i] = s / (1 + fabsf(s) * .6f);
    }
    free(hit);
    return o;
}

/* ---------- a scan ---------- */

/* one grain onto a ring as long as the loop: whatever hangs over the end comes in at the start */
static void drop_grain(float *ring, int n, int at, int len, const float *m, double p, float r0, float r1, float gl, float gr)
{
    if (len < 64) len = 64;
    p = fmod(p, MOTHER); if (p < 0) p += MOTHER; if (p >= MOTHER) p = 0;
    for (int i = 0, j = ((at % n) + n) % n; i < len; i++) {
        float t = (float)i / len, w = t < .3f ? t / .3f : (1 - t) / .7f;
        w = w * w * (3 - 2 * w);
        int a = (int)p, b = a + 1 < MOTHER ? a + 1 : 0;
        float s = (m[a] + (m[b] - m[a]) * (float)(p - a)) * w;
        ring[2 * j] += s * gl; ring[2 * j + 1] += s * gr;
        p += r0 + (r1 - r0) * t;
        while (p >= MOTHER) p -= MOTHER;
        while (p < 0) p += MOTHER;
        if (p >= MOTHER) p = 0;
        if (++j == n) j = 0;
    }
}
/* what lives there. All of it is cut from the code's own sound */
static void life(const World *w, const float *m, float *ring, int n, const Spot *s, float pan, float tune, float k)
{
    Rnd r; rnd_seed(&r, s->seed, 5);
    double p = rf(&r) * (MOTHER - 1);
    float note = tune * JUST[ri(&r, 0, 5)] * (rf(&r) < .4f ? 2 : 1), gl = cosf(pan * (float)M_PI / 2) * k, gr = sinf(pan * (float)M_PI / 2) * k, sec = (float)n / RATE;
    switch (s->kind) {
    case LIFE_SING: case LIFE_DEEP: {            /* one moment, held */
        int len = s->kind == LIFE_SING ? RATE * 2 / 5 : RATE, hops = (int)(sec / (s->kind == LIFE_SING ? .1f : .22f)) + 1;
        float q = s->kind == LIFE_SING ? note : note * .25f;
        for (int i = 0; i < hops; i++) { float g = s->kind == LIFE_SING ? .8f : 1.25f * (.65f + .35f * cosf(2 * (float)M_PI * i / hops)); drop_grain(ring, n, (int)((double)n * i / hops), len, m, p + rf(&r) * 900, q, q, gl * g, gr * g); }
        break; }
    case LIFE_PULSE: {                           /* the code's own ons and offs, as a beat */
        int steps = sec < .7f ? 8 : sec < 3 ? 16 : 32, from = ri(&r, 0, w->tiny_n), len = n / steps * 9 / 10;
        if (len > RATE / 6) len = RATE / 6;
        for (int i = 0; i < steps; i++) if (w->tiny[(from + i) % w->tiny_n]) { int up = w->tiny[(from + i * 3 + 1) % w->tiny_n]; drop_grain(ring, n, (int)((double)n * i / steps), len, m, p, note * (up ? 3 : 2), note * (up ? 3 : 2), gl * 1.5f, gr * 1.5f); }
        break; }
    case LIFE_CHIRP: {
        int c = 2 + (int)(sec * 2.6f);
        for (int i = 0; i < c; i++) { float a = ru(&r, 1.5f, 3) * note, b = a * (rf(&r) < .6f ? ru(&r, 1.6f, 3) : ru(&r, .3f, .6f)); drop_grain(ring, n, (int)(rf(&r) * n), (int)(ru(&r, .05f, .2f) * RATE), m, p + rf(&r) * RATE * .2, a, b, gl * 1.3f, gr * 1.3f); }
        break; }
    case LIFE_SWARM: {
        static const float O[4] = { 2, 3, 4, 6 };
        int c = (int)(sec * 85) + 3;
        for (int i = 0; i < c; i++) { float a = note * O[ri(&r, 0, 4)], swell = .4f + .6f * (.5f - .5f * cosf(2 * (float)M_PI * 2 * i / c)), q = ru(&r, .4f, 1.6f); drop_grain(ring, n, (int)((double)n * i / c), (int)(ru(&r, .008f, .028f) * RATE), m, p + rf(&r) * RATE * .6, a, a, gl * swell * q, gr * swell * (2 - q)); }
        break; }
    default: {                                   /* breath: backwards, in and out */
        int c = (int)(sec / .24f) + 1;
        for (int i = 0; i < c; i++) { float g = 1.3f * (.12f + .88f * (.5f - .5f * cosf(2 * (float)M_PI * i / c))); drop_grain(ring, n, (int)((double)n * i / c), RATE * 9 / 10, m, p + rf(&r) * RATE * .3, -note, -note * .97f, gl * g, gr * g); }
    } }
}

/* dark or thin, crushed, echoing. It goes round until the echoes have settled, so the end still meets the start */
static int bend(float *s, int n, const Shape *k, volatile int *drop)
{
    enum { WAIT = 16800 };
    if (!k->echo && !k->light && !k->crush) return 1;
    float *o = malloc((size_t)n * 2 * sizeof(float)), (*d)[2] = calloc(WAIT, sizeof(*d)), (*rm)[4] = calloc(ROOM, sizeof(*rm)), lp[4] = { 0 }, damp[4] = { 0 }, held[2] = { 0 };
    static const int len[4] = { 3571, 4513, 5779, 7349 };
    if (!o || !d || !rm) { free(o); free(d); free(rm); return 0; }
    float hz = k->light < 0 ? 7000 * powf(2, 1.05f * (k->light + 1)) : 90 * powf(2, 1.02f * (k->light - 1)), a = 1 - expf(-2 * (float)M_PI * hz / RATE), fb = .30f + .105f * k->echo, wet = .13f * k->echo, q = powf(2, 7.5f - 1.15f * k->crush);
    int every = 1 + k->crush * k->crush, dp = 0, at = 0, settle = k->echo ? 7 * RATE / 2 : RATE / 4;
    for (int i = -settle; i < n; i++) {
        int j = ((i % n) + n) % n;
        if (!(i & 4095) && *drop) break;
        float x[2] = { s[2 * j], s[2 * j + 1] };
        if (k->crush) { if (j % every == 0) { held[0] = roundf(x[0] * q) / q; held[1] = roundf(x[1] * q) / q; } x[0] = held[0]; x[1] = held[1]; }
        for (int c = 0; k->light && c < 2; c++) { lp[c] += (x[c] - lp[c]) * a; lp[c + 2] += (lp[c] - lp[c + 2]) * a; x[c] = k->light < 0 ? lp[c + 2] : x[c] - lp[c] * 1.0f; }
        if (k->echo) {
            float l = d[dp][0], r = d[dp][1], g[4], sum = 0;
            d[dp][0] = x[0] * .8f + r * fb + 1e-20f; d[dp][1] = x[1] * .8f + l * fb + 1e-20f;
            if (++dp == WAIT) dp = 0;
            x[0] += l * wet * 1.3f; x[1] += r * wet * 1.3f;
            for (int c = 0; c < 4; c++) { g[c] = rm[(at - len[c]) & (ROOM - 1)][c]; damp[c] += (g[c] - damp[c]) * .4f; sum += damp[c]; }
            for (int c = 0; c < 4; c++) rm[at][c] = x[c & 1] * .7f + (damp[c] - sum * .5f) * .9f + 1e-20f;
            at = (at + 1) & (ROOM - 1);
            x[0] = x[0] * (1 - wet * .5f) + (g[0] + g[2]) * wet; x[1] = x[1] * (1 - wet * .5f) + (g[1] + g[3]) * wet;
        }
        if (i >= 0) { o[2 * i] = x[0]; o[2 * i + 1] = x[1]; }
    }
    memcpy(s, o, (size_t)n * 2 * sizeof(float));
    free(o); free(d); free(rm);
    return 1;
}

float *voice_scan(const World *w, const float *mother, const Ear *at, float fx, float fy, float wx, float wy, int pitch, int size, const Shape *shape, uint32_t roll, int n, volatile int *drop)
{
    int warm = RATE / 2, all = warm + LEAD + n;
    Engine *e = voice_new();
    float *o = malloc((size_t)all * 2 * sizeof(float)), *ring = calloc((size_t)n * 2, sizeof(float));
    if (!e || !o || !ring) { voice_free(e); free(o); free(ring); return NULL; }
    float wide = wide_at(at->z), c = cosf(at->a), s = sinf(at->a), part = wx / wide;
    /* a smaller patch is looked at more closely */
    float z = at->z + log2f(1 / (part < .03f ? .03f : part)) * .045f;
    if (z > 1) z = 1;
    voice_world(e, w, mother); voice_shape(e, pitch, size); voice_box(e, fx, fy, wx, wy);
    voice_seed(e, w->seed ^ (uint32_t)(int32_t)(fx * 977) ^ (uint32_t)(int32_t)(fy * 1361) ^ roll * 7919u);
    e->hz = voice_hz(w, pitch);
    for (int i = 0; i < all && !*drop; i += 480) {
        float d = (float)(i - warm - LEAD) / n;
        d = (d < 0 ? 0 : d > 1 ? 1 : d) - .5f;
        d *= .64f;                               /* the head runs over the patch, its hearing reaches the edges */
        Ear a = { fx + c * d * wx, fy + s * d * wx, z, at->a };
        voice_ear(e, 0, &a, 1);
        if (!i) voice_jump(e, 0);
        voice_run(e, o + 2 * i, all - i < 480 ? all - i : 480);
    }
    voice_free(e);
    memmove(o, o + 2 * warm, (size_t)(LEAD + n) * 2 * sizeof(float));
    Spot sp[64]; int k = *drop ? 0 : world_life(w, fx, fy, wide, (wx + wy) * .75f, sp, 64), lives = 0;
    for (int i = 0; i < k && lives < 5 && !*drop; i++) {
        float dx = sp[i].x - fx, dy = sp[i].y - fy, u = (dx * c + dy * s) / wx, v = (dx * s - dy * c) / wy;
        if (fabsf(u) > .5f || fabsf(v) > .5f) continue;
        Spot q = sp[i]; q.seed += roll * 104729u;
        life(w, mother, ring, n, &q, .5f + u * .8f, ratio(pitch), .85f * (.35f + .65f * q.k));
        lives++;
    }
    if (*drop) { free(o); free(ring); return NULL; }
    for (int i = -LEAD; i < n; i++) for (int ch = 0; ch < 2; ch++) { float *x = &o[2 * (i + LEAD) + ch]; *x = *x * (lives ? .55f : 1) + ring[2 * (((i % n) + n) % n) + ch]; }
    /* the end melts into what came before the start: from here on it's a circle */
    int x = n / 4 < RATE / 20 ? n / 4 : RATE / 20;
    for (int i = 0; i < x; i++) { float t = (float)i / x, g = sqrtf(1 - t), h = sqrtf(t); for (int ch = 0; ch < 2; ch++) { float *q = &o[2 * (LEAD + n - x + i) + ch]; *q = *q * g + o[2 * (LEAD - x + i) + ch] * h; } }
    if (!bend(o + 2 * LEAD, n, shape, drop) || *drop) { free(o); free(ring); return NULL; }
    for (int i = 0; i < LEAD; i++) { int j = n - 1 - i % n; o[2 * (LEAD - 1 - i)] = o[2 * (LEAD + j)]; o[2 * (LEAD - 1 - i) + 1] = o[2 * (LEAD + j) + 1]; }
    double sq = 0;
    for (int i = 0; i < (LEAD + n) * 2; i++) sq += o[i] * o[i];
    float rms = sqrtf((float)(sq / ((LEAD + n) * 2))) + 1e-6f, g = .115f / rms;
    g = g > 2.6f ? 2.6f : g < .4f ? .4f : g;     /* bare places stay quieter than living ones */
    for (int i = 0; i < (LEAD + n) * 2; i++) o[i] *= g;
    free(ring);
    return o;
}
