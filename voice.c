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
    /* the white room around it */
    static const int len[4] = { 3571, 4513, 5779, 7349 };
    wet = all > .001f ? wet / all : .4f;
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
