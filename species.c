/* UNDERCODE - see species.h */
#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "moods.h"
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

/* what each mood is made of. Planets of one mood still differ: in their family, instruments, root, scale and body */
typedef struct {
    int scale[3]; float root, reg; int echo, speed; float strict, odd, gap, slot, grit, hp, lp;
    int stuff[2], law[3];
    int pool[5], rare[2];
    uint8_t choir, storm, strings, kit;  /* which ways of those are allowed here, a bit each */
} Feel;
#define WAY(a) (1 << (a))
static const Feel FEEL[MOODS] = {
    [M_CRYSTAL] = { { 0, 2, 8 }, 78, 1.7f, 2, -1, .35f, .05f, .20f, .46f, 0, 280, 11000, { 0, 6 }, { L_CLEAR, L_THIN, L_MIRROR },
        { S_BELLS, S_MUSICBOX, S_AURORA, S_GROUND, S_BOWED }, { S_CHOIR, S_WHALES }, WAY(2) | WAY(5), WAY(5), WAY(5) | WAY(0), 1 },
    [M_ABYSS]   = { { 1, 6, 10 }, 46, .62f, 3, -2, .15f, .3f, .15f, 1.3f, .15f, 24, 1100, { 4, 3 }, { L_WATER, L_SHADOW, L_TIDE },
        { S_WHALES, S_GROWL, S_LAVA, S_ORGAN, S_CHOIR }, { S_BELLS, S_SIGNAL }, WAY(1) | WAY(5), WAY(0), WAY(4), WAY(1) },
    [M_WORKS]   = { { 7, 11, 0 }, 55, 1, 0, 1, 1, .15f, .05f, .14f, .7f, 60, 6500, { 1, 8 }, { L_RUST, L_CLEAR, L_MAGNET },
        { S_MACHINE, S_SIGNAL, S_STRINGS, S_MUSICBOX, S_STORM }, { S_SPEECH, S_BELLS }, WAY(4), WAY(3), WAY(3), WAY(0) | WAY(1) | WAY(4) },
    [M_HIVE]    = { { 12, 13, 5 }, 70, 1.5f, 0, 2, .2f, .5f, 0, .09f, .25f, 420, 7000, { 2, 5 }, { L_CLEAR, L_FLICKER, L_BENT },
        { S_INSECTS, S_CREATURES, S_RAIN, S_SPEECH, S_STRINGS }, { S_GROWL, S_DUST }, WAY(4), WAY(3), WAY(2), WAY(2) },
    [M_CHAPEL]  = { { 0, 8, 2 }, 55, 1, 3, -1, .3f, 0, .08f, 1.7f, 0, 100, 4200, { 4, 2 }, { L_CANON, L_CLEAR, L_STAIRS },
        { S_CHOIR, S_ORGAN, S_BOWED, S_BELLS, S_AURORA }, { S_MUSICBOX, S_STRINGS }, WAY(0) | WAY(1) | WAY(5), WAY(5), WAY(0) | WAY(1), 1 },
    [M_DESERT]  = { { 7, 6, 12 }, 62, 1.25f, 1, -2, .1f, .2f, .65f, .9f, .2f, 210, 12000, { 8, 7 }, { L_CLEAR, L_TIDE, L_BENT },
        { S_STORM, S_STRINGS, S_BOWED, S_SIGNAL, S_INSECTS }, { S_CHOIR, S_WHALES }, WAY(2), WAY(2) | WAY(5), WAY(4) | WAY(0), 1 },
    [M_STATIC]  = { { 12, 13, 10 }, 58, 1.2f, 0, 1, .6f, .6f, .35f, .2f, .9f, 520, 3400, { 9, 1 }, { L_BROKEN, L_FLICKER, L_BACK },
        { S_SIGNAL, S_SPEECH, S_DUST, S_MACHINE, S_STORM }, { S_CHOIR, S_CREATURES }, WAY(3) | WAY(4), WAY(3), WAY(3), WAY(2) | WAY(3) },
    [M_GARDEN]  = { { 3, 4, 0 }, 72, 1.35f, 1, 1, .5f, .02f, .12f, .28f, 0, 140, 7000, { 2, 3 }, { L_CLEAR, L_MIRROR, L_CANON },
        { S_RAIN, S_CREATURES, S_MUSICBOX, S_STRINGS, S_BELLS }, { S_SPEECH, S_ORGAN }, WAY(4), WAY(5), WAY(0) | WAY(5), 2 },
    [M_FROZEN]  = { { 2, 8, 9 }, 66, 1.55f, 2, -2, .1f, .1f, .3f, 2.2f, 0, 620, 10000, { 6, 0 }, { L_FROZEN, L_CLEAR, L_SHADOW },
        { S_AURORA, S_BOWED, S_GROUND, S_CHOIR, S_STORM }, { S_BELLS, S_SIGNAL }, WAY(2) | WAY(3), WAY(0) | WAY(5), WAY(5), 1 },
    [M_FURNACE] = { { 12, 1, 5 }, 48, .72f, 1, 0, .4f, .5f, .05f, .5f, 1.6f, 30, 4800, { 1, 7 }, { L_RUST, L_FOLD, L_HEAVY },
        { S_GROWL, S_LAVA, S_MACHINE, S_STORM, S_DUST }, { S_SIGNAL, S_CHOIR }, WAY(1), WAY(1) | WAY(3), WAY(3), WAY(0) | WAY(3) },
    [M_DREAM]   = { { 9, 4, 2 }, 52, .9f, 2, -1, .1f, .1f, .1f, 1.1f, 0, 70, 2600, { 4, 0 }, { L_BENT, L_SHADOW, L_TIDE },
        { S_GROUND, S_WHALES, S_ORGAN, S_MUSICBOX, S_AURORA }, { S_CHOIR, S_CREATURES }, WAY(0) | WAY(5), WAY(5), WAY(5), 1 },
    [M_GONG]    = { { 3, 4, 9 }, 50, .8f, 2, 0, .8f, .25f, .25f, .6f, .1f, 80, 5600, { 4, 1 }, { L_MAGNET, L_CLEAR, L_MOUTH },
        { S_BELLS, S_STRINGS, S_MACHINE, S_GROUND, S_ORGAN }, { S_CHOIR, S_RAIN }, WAY(0), WAY(5), WAY(1) | WAY(5), WAY(1) | WAY(2) },
};

/* an instrument of this kind that's played one of the ways the mood allows */
static uint32_t instrument(const Feel *f, int kind, uint32_t seed)
{
    Rnd r; rnd_seed(&r, seed, 500 + (uint32_t)kind);
    for (int i = 0; i < 96; i++) {
        uint32_t s = rnd(&r);
        if (kind == S_CHOIR && !(f->choir >> (s / 3 % 6) & 1)) continue;
        if (kind == S_STORM && !(f->storm >> (s / 5 % 6) & 1)) continue;
        if (kind == S_STRINGS && !(f->strings >> (s / 11 % 6) & 1)) continue;
        if (kind == S_MACHINE && !(f->kit >> (s / 7 % 5) & 1)) continue;
        return s;
    }
    return rnd(&r);
}

void planet_of(const World *w, Planet *p)
{
    Rnd r; rnd_seed(&r, w->seed, 7700);
    memset(p, 0, sizeof(*p));
    p->mood = mood_of(w->seed);
    const Feel *f = &FEEL[p->mood];
    p->root = f->root * powf(2, ru(&r, -.3f, .3f));
    p->scale = f->scale[ri(&r, 0, 3)];
    p->reg = f->reg * powf(2, ru(&r, -.55f, .55f));
    /* the family: two to four of the mood's own, and one rare one */
    int pool[5]; memcpy(pool, f->pool, sizeof(pool));
    int common = 2 + ri(&r, 0, 3);
    for (int i = 0; i < common; i++) { int j = ri(&r, i, 5), t = pool[i]; pool[i] = pool[j]; pool[j] = t; p->fam[i] = pool[i]; }
    p->fam[common] = f->rare[ri(&r, 0, 2)];
    p->kin = common + 1;
    for (int i = 0; i < p->kin; i++) p->inst[i] = instrument(f, p->fam[i], w->seed);
    /* who has which land: canyons and plains never the same one, and what stands in them never the one that's all around it */
    int deal[4] = { 0, 1, 2, 3 }; for (int i = 0; i < common - 1; i++) { int j = ri(&r, i, common), t = deal[i]; deal[i] = deal[j]; deal[j] = t; }
    int canyon = deal[0], plain = deal[1], small = rnd(&r) >> 9 & 1;
    p->lean[T_CANYON] = canyon; p->lean[T_PLAIN] = plain;
    p->lean[T_TOWER] = common > 3 || (common == 3 && small) ? deal[2] : plain;
    p->lean[T_CRACK] = common > 3 ? deal[3] : common == 3 && !small ? deal[2] : canyon;
    int law = ri(&r, 0, 3);
    p->law = f->law[law]; p->law2 = -1; p->law_a = rf(&r); p->law_b = rf(&r);
    p->pull = p->law == L_HEAVY ? ru(&r, .55f, .7f) : p->law == L_THIN ? ru(&r, 1.3f, 1.7f) : 1;
    p->stuff[0] = p->stuff[1] = f->stuff[0]; p->stuff[2] = f->stuff[1];
    p->strict = f->strict; p->speed = f->speed;
    p->size = powf(2, ru(&r, -.4f, .4f)) / sqrtf(p->reg);
    p->odd = f->odd * ru(&r, .5f, 1.5f);
    p->room = f->echo;
    p->wind = powf(2, ru(&r, -1, 1));
    p->gap = f->gap * ru(&r, .7f, 1.3f); if (p->gap > .9f) p->gap = .9f;
    p->slot = f->slot * powf(2, ru(&r, -.8f, .8f));
    p->grit = f->grit * ru(&r, .6f, 1.4f);
    p->hp = f->hp * powf(2, ru(&r, -.4f, .4f));
    p->lp = f->lp * powf(2, ru(&r, -.4f, .4f));
    /* two places where this planet's air rings: its own, not the mood's */
    for (int i = 0; i < 2; i++) {
        float lo = p->hp * 1.3f, hi = p->lp * .8f; if (hi > 3200) hi = 3200; if (hi < lo * 2) hi = lo * 2;     /* no higher: a sharp ring up there hurts */
        p->peak[i] = lo * powf(hi / lo, i ? ru(&r, .5f, 1) : ru(&r, 0, .5f));
        p->lift[i] = ru(&r, 3, 7);
    }
}

void land_lean(const World *w, float x, float y, float a, float wx, float wy, float *out)
{
    enum { N = 11 };
    float c = cosf(a), s = sinf(a), count[TERRAINS] = { 0 }, fine = .04f;
    for (int j = 0; j < N; j++) for (int i = 0; i < N; i++) {
        float u = ((i + .5f) / N - .5f) * wx, v = ((j + .5f) / N - .5f) * wy, X = x + u * c + v * s, Y = y + u * s - v * c, h = world_height(w, X, Y, fine);
        if (world_ink(w, X, Y)) count[h > -1.1f ? T_TOWER : T_CANYON]++;
        else count[h < -.06f ? T_CRACK : T_PLAIN]++;
    }
    /* towers and cracks are small things in a big place: a few of them already set the tone */
    static const float SAYS[TERRAINS] = { 1, 2.6f, 5, .85f };
    float sum = 0;
    for (int i = 0; i < TERRAINS; i++) { out[i] = count[i] * SAYS[i]; sum += out[i]; }
    for (int i = 0; i < TERRAINS; i++) out[i] /= sum;
}

void planet_body(const Planet *p, float *ring, int n)
{
    float peak = 1e-5f;
    for (int i = 0; i < n * 2; i++) if (fabsf(ring[i]) > peak) peak = fabsf(ring[i]);
    /* silence: whole beats of it, the same beat all over the planet */
    int beats = (int)((float)n / RATE / p->slot + .5f); if (beats < 2) beats = 2;
    uint32_t bits = 0; { Rnd r; rnd_seed(&r, p->inst[0], 3); for (int i = 0; i < 16; i++) if (rf(&r) > p->gap) bits |= 1u << i; }
    if (!bits) bits = 1;
    if (p->gap > .02f) {
        float g = bits & 1 ? 1 : 1 - p->gap, step = 1.f / (RATE * (p->slot < .3f ? .012f : .07f));
        for (int turn = 0; turn < 2; turn++) for (int b = 0; b < beats; b++) {
            float to = bits >> (b % 16) & 1 ? 1 : 1 - p->gap;
            for (int i = (int)((double)n * b / beats), e = (int)((double)n * (b + 1) / beats); i < e; i++) {
                g += g < to ? (to - g < step ? to - g : step) : (g - to < step ? to - g : -step);
                if (turn) { ring[2 * i] *= g; ring[2 * i + 1] *= g; }
            }
        }
    }
    float drive = p->grit / peak * 2, back = p->grit > .05f ? peak * (1 + 2 * p->grit) / (2 * p->grit) : 0;
    float kh = 1 - expf(-TAU * p->hp / RATE), kl = 1 - expf(-TAU * (p->lp > 20000 ? 20000 : p->lp) / RATE);
    float f[2], q = .16f;
    for (int i = 0; i < 2; i++) f[i] = 2 * sinf(3.14159f * (p->peak[i] > 7000 ? 7000 : p->peak[i]) / RATE);
    for (int ch = 0; ch < 2; ch++) {
        float lo = 0, h2 = 0, l1 = 0, l2 = 0, s0 = 0, s1 = 0, t0 = 0, t1 = 0;
        /* a quarter second run-up, so the end meets the start */
        int warm = n < RATE / 4 ? n : RATE / 4;
        for (int i = -warm; i < n; i++) {
            int j = i < 0 ? i + n : i;
            float x = ring[2 * j + ch];
            if (back > 0) { float d = x * drive; x = d / (1 + fabsf(d)) * back; }
            lo += (x - lo) * kh; x -= lo; h2 += (x - h2) * kh; x -= h2;
            l1 += (x - l1) * kl; l2 += (l1 - l2) * kl; x = l2;
            s0 += f[0] * s1; s1 += f[0] * (x - s0 - q * s1);
            t0 += f[1] * t1; t1 += f[1] * (x - t0 - q * t1);
            float y = x * .14f + s1 * q * p->lift[0] + t1 * q * p->lift[1];
            if (i >= 0) ring[2 * j + ch] = y;       /* only from the second pass on: the run-up read the untouched end */
        }
    }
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
    if (seed == ~0u) { static const char *const KIND[SPECIES] = { "singing ground", "bells", "strings", "choir", "aurora", "creatures", "rain", "machines", "signals", "bowing", "growls", "storms", "dust", "organs", "insects", "whales", "music boxes", "lava", "voices" }; snprintf(o, (size_t)n, "%s", KIND[kind]); return; }
    static const char *const PLAIN[SPECIES] = { "singing ground", 0, 0, "choir", "aurora", "creatures", "rain", "machine", "signal", 0, "growl", "storm", "dust", "organ", "insects", "whales", "music box", "lava", "voices" };
    if (kind == S_BELLS) snprintf(o, (size_t)n, "%s bells", m); else if (kind == S_STRINGS) snprintf(o, (size_t)n, "%s strings", m); else if (kind == S_BOWED) snprintf(o, (size_t)n, "bowed %s", m);
    else snprintf(o, (size_t)n, "%s", PLAIN[kind]);
}
const char *law_says(int law)
{
    static const char *const SAY[LAWS] = { "clear air", "heavy: everything is low", "thin: everything is small and high", "under water", "time runs backwards", "every sound has a mirror image", "frozen: nothing ever ends", "time is broken", "rust on everything", "magnetic", "the air bends", "every sound has a shadow",
        "sound comes in tides", "everything is answered", "the light flickers", "space is folded", "the air has a mouth", "every sound climbs stairs" };
    return SAY[law];
}
const char *law_word(int law) { static const char *const WORD[LAWS] = { "clear", "heavy", "thin", "drowned", "backwards", "mirrored", "frozen", "broken", "rusty", "magnetic", "bent", "shadowed", "tidal", "answered", "flickering", "folded", "speaking", "climbing" }; return WORD[law]; }
const char *planet_stuff(const Planet *p, int i) { return STUFF[p->stuff[i % 3]].name; }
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

typedef struct { float *o; int n; const World *w; const Planet *p; Land l; Rnd r, ins; float sec, up, x, y, a, wx, wy; int busy; uint32_t seed; volatile int *drop; } Ctx;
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
        float f = pitch(c, .12f + .3f * v + .2f * c->l.note[v % c->l.n].p, c->p->root * 1.2f, c->p->root * 9), tb[2][T], rx = R * ru(&c->ins, .3f, .95f), ry = R * ru(&c->ins, .3f, .95f), ph = rf(&c->ins), gl, gr;
        int lob = ri(&c->ins, 1, 4), r = 1 + (int)(f / 70); double turns = floor((double)f * c->n / RATE + .5), inc = turns / c->n;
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
    int way = c->seed / 11 % 6, chord = way == 1 ? 3 + ri(&c->ins, 0, 3) : 1, rep = way == 2 ? 3 + ri(&c->ins, 0, 6) : 1; float reg = powf(2, ru(&c->ins, -.6f, .8f)), pickup = ru(&c->ins, .06f, .5f), body = ru(&c->ins, 180, 1900), gap = ru(&c->ins, .022f, .10f) * RATE;     /* plucked, strummed, trembling, muted, sliding, touched */
    for (int z = 0; z < c->l.n * chord * rep && !*c->drop; z++) {
        Note *q = &c->l.note[z / (chord * rep)]; int ch = z % (chord * rep); Band bd = { 0, 0 };
        float f = planet_note(c->p, step_at(c->p, c->p->root * 1.5f * reg * powf(7, q->p)) + (way == 1 ? ch * 2 : 0)) * c->up * (way == 5 ? 2 + (z & 1) : 1), gl, gr, lp = 0, L = RATE / f, ap = 0, bend = way == 4 ? ru(&c->r, -.35f, .35f) : rf(&c->r) < .3f ? ru(&c->r, -.04f, .04f) : 0, damp = way == 3 ? .02f : .05f + .62f * m->bright, dc = 0, soft = way == 2 ? .35f + .65f * ch / rep : 1; int at = (int)(q->t * c->n + ch * gap * (way == 2 ? 1.6f : 1)), w = 0;
        if (L > 4000 || L < 6) continue;
        int len = (int)((way == 3 ? .12f + .1f * m->ring : way == 2 ? .35f : .4f + 2.6f * q->len + m->ring * .5f) * RATE), from = (int)(rf(&c->r) * c->w->tiny_n), li = (int)L; if (len > 5 * RATE) len = 5 * RATE;
        float fb = powf(.001f, L / RATE / (len / (float)RATE)); if (fb > .9992f) fb = .9992f;
        for (int k = 0; k < 4096; k++) { float s = k < li ? (c->w->tiny[(from + k * 40 / li) % c->w->tiny_n] ? 1.f : -1.f) * .6f + ru(&c->r, -.5f, .5f) : 0; ap += (s - ap) * (.25f + .7f * q->v * m->bright); d[k] = ap; dc += k < li ? ap / li : 0; }
        for (int k = 0; k < li; k++) d[k] -= dc;
        { int cut = (int)(li * pickup); for (int k = li - 1; k >= cut; k--) d[k] -= .8f * d[k - cut]; }       /* where it's touched hollows it out */
        w = li;
        pan_of(q->pan, &gl, &gr);
        for (int k = 0; k < len; k++) {
            float D = L * (1 - bend * expf(-k / 9000.f)) * (1 + .0012f * sinf(k * .0007f)) - .5f, p = w - D; while (p < 0) p += 4096;
            int a = (int)p; float fr = p - a, s = d[a & 4095] + (d[(a + 1) & 4095] - d[a & 4095]) * fr;
            lp += (s - lp) * (damp + .3f); d[w] = lp * fb; w = (w + 1) & 4095;
            s += band(&bd, s, body, 5) * 1.2f; put(c, at + k, s * soft * q->v * (k > len - 2000 ? (len - k) / 2000.f : 1), gl, gr);
        }
    }
}

static const float MOUTH[6][3] = { { 800, 1150, 2900 }, { 400, 1650, 2700 }, { 320, 1950, 2900 }, { 450, 800, 2830 }, { 325, 700, 2530 }, { 640, 1190, 2390 } };
/* one throat, one phrase: from f0 to f1, its mouth going from a to b. air: 0 voice, 1 whisper */
static void throat(Ctx *c, int at, int len, float f0, float f1, float a, float b, float air, float v, float pan)
{
    float gl, gr, ph = rf(&c->r), lp = 0, size = c->p->size; Band q[3] = { { 0, 0 } }; pan_of(pan, &gl, &gr);
    for (int i = 0; i < len; i++) {
        float t = (float)i / len, e = t * t * (3 - 2 * t), f = f0 * powf(f1 / f0, e), m = a + (b - a) * e, s = 0; int x = (int)m % 6, y = (x + 1) % 6; float fr = m - floorf(m);
        ph += f * (1 + .012f * t * sinf(i * .00071f)) / RATE; if (ph >= 1) ph -= 1;
        float buzz = ph < .5f ? ph * 2 : 0; buzz = (buzz * buzz - .167f) * 2 * (1 - air) + (rf(&c->r) - .5f) * (.05f + 1.7f * air); lp += (buzz - lp) * (.5f + .3f * air);
        static const float G[3] = { 1, .7f, .4f };
        for (int k = 0; k < 3; k++) s += band(&q[k], lp, (MOUTH[x][k] + (MOUTH[y][k] - MOUTH[x][k]) * fr) / size, 8 + 3 * k) * G[k];
        float env = t < .12f ? t / .12f : t > .7f ? (1 - t) / .3f : 1; put(c, at + i, s * env * v * 2, gl, gr);
    }
}
static void choir_chant(Ctx *c);
static void sing_choir(Ctx *c)
{
    int way = c->seed / 3 % 6;
    if (way == 1) {                              /* one deep throat, and the whistle in it that climbs the overtones */
        float f = pitch(c, .2f * rf(&c->r), c->p->root * 1.2f, c->p->root * 3), gl, gr; int X = more(c), steps = c->sec < 1 ? 2 : c->sec < 5 ? 6 : 14; steps += c->busy; if (steps < 1) steps = 1;
        for (int s = 0; s < 2 && !*c->drop; s++) { Band b[3] = { { 0, 0 } }; float ph = 0, h = 8, lp = 0; pan_of(.3f + .4f * s, &gl, &gr); for (int i = -RATE / 4; i < c->n + X; i++) { float t = (float)((i % c->n + c->n) % c->n) / c->n; int k = (int)(t * steps) % steps; float to = 5 + (int)(9 * line_at(&c->l, 1 + s, (k + .5f) / steps)); h += (to - h) * .0009f; ph += f * (s ? 1.004f : 1) / RATE; if (ph >= 1) ph -= 1; float z = ph < .35f ? ph / .35f : 0; lp += (z * z - .12f - lp) * .6f; float y = band(&b[0], lp, 420, 5) * .5f + band(&b[1], lp, f * h, 38) * 2.4f + band(&b[2], lp, 2700, 8) * .12f; if (i >= 0) put(c, i, y * seam(c, i, X), gl, gr); } }
        return;
    }
    if (way == 2 || way == 3 || way == 4) {      /* whispers, many small mouths, or one that babbles */
        int n = (int)(c->sec * (way == 4 ? 5.5f : 3.4f) * powf(1.45f, c->busy)) + 1, from = ri(&c->r, 0, c->w->tiny_n); float who = rf(&c->ins);
        for (int i = 0; i < n && !*c->drop; i++) {
            float t = (i + (c->w->tiny[(from + i) % c->w->tiny_n] ? .3f : 0)) / n, p = line_at(&c->l, i % LINES, t), f = pitch(c, way == 4 ? .3f + .5f * p : p, c->p->root * 2 / c->p->size, c->p->root * 11 / c->p->size); int len = (int)(RATE * (way == 2 ? ru(&c->r, .12f, .6f) : way == 3 ? ru(&c->r, .10f, .32f) : ru(&c->r, .07f, .24f)));
            throat(c, (int)(t * c->n), len, f, f * (way == 4 ? ru(&c->r, .6f, 1.7f) : ru(&c->r, .96f, 1.04f)), ru(&c->r, 0, 6), ru(&c->r, 0, 6), way == 2 ? 1 : rf(&c->r) * .2f, ru(&c->r, .4f, 1), way == 4 ? who : rf(&c->r));
        }
        return;
    }
    if (way == 5) {                              /* a lament: long slides, and others that follow */
        int n = 1 + (int)(c->sec / 2.2f * powf(1.4f, c->busy)); float f = pitch(c, .6f, c->p->root * 2, c->p->root * 9);
        for (int i = 0; i < n && !*c->drop; i++) { float g = pitch(c, line_at(&c->l, 2, (i + .5f) / n), c->p->root * 2, c->p->root * 9), len = c->n / (float)n * 1.25f; if (len > 6 * RATE) len = 6 * RATE; for (int v = 0; v < 3; v++) throat(c, (int)((i + v * .13f) * c->n / n), (int)len, f * (v == 1 ? .5f : v ? 1.5f : 1), g * (v == 1 ? .5f : v ? 1.5f : 1), v, ru(&c->r, 0, 6), .06f + .1f * v, 1 - .3f * v, .5f + (v - 1) * .3f); f = g; }
        return;
    }
    choir_chant(c);
}
/* throats: a buzz shaped by a mouth that keeps moving */
static void choir_chant(Ctx *c)
{
    int singers = c->busy < -2 ? 2 : 5, words = (c->sec < 1 ? 1 : c->sec < 5 ? 2 : 4) * (c->busy > 2 ? 8 : c->busy > 0 ? 3 : 1), puffs = c->busy > 0 ? (int)(c->sec * (1.5f + 1.6f * c->busy)) + 1 : 0; float glide = c->busy > 0 ? .0025f : .00035f;
    float whisper = rf(&c->ins) * .35f, size = c->p->size;
    for (int v = 0; v < singers && !*c->drop; v++) {
        float gl, gr, f[32], ph = rf(&c->r), jit = 0, lp = 0; Band b[3] = { { 0, 0 } }; pan_of((v + .5f) / singers, &gl, &gr);
        for (int k = 0; k < words; k++) f[k] = pitch(c, (v + .3f) / singers * .8f + .25f * line_at(&c->l, v, (k + .5f) / words), c->p->root * 1.6f, c->p->root * 9);
        float now = f[words - 1], det = ru(&c->r, -.006f, .006f);
        int m0 = ri(&c->ins, 0, 6), X = more(c);
        for (int i = -RATE / 3; i < c->n + X; i++) {
            float t = (float)((i % c->n + c->n) % c->n) / c->n; int k = (int)(t * words) % words;
            now += (f[k] - now) * glide;
            if (!(i & 255)) jit = ru(&c->r, -.004f, .004f);
            float vib = 1 + det + jit * .4f + .006f * sinf(i * (.00068f + v * .00005f)), inc = now * vib / RATE;
            ph += inc; if (ph >= 1) ph -= 1;
            float buzz = ph < .5f ? ph * 2 : 0; buzz = (buzz * buzz - .167f) * 2;        /* a soft push of air */
            buzz += (rf(&c->r) - .5f) * whisper;
            lp += (buzz - lp) * .5f;
            float mv = line_at(&c->l, v, t) * 5 + m0; int a = (int)mv % 6, bb = (a + 1) % 6; float fr = mv - floorf(mv), s = 0;
            static const float G[3] = { 1, .7f, .35f };
            for (int q = 0; q < 3; q++) s += band(&b[q], lp, (MOUTH[a][q] + (MOUTH[bb][q] - MOUTH[a][q]) * fr) / size, 8 + 3 * q) * G[q];
            if (i >= 0) put(c, i, s * 2.2f * (.35f + .65f * circle(c, 1 + v % 3, t)) * (puffs ? .08f + .92f * powf(.5f + .5f * cosf(TAU * (t * puffs + v * .2f)), 2) : 1) * seam(c, i, X), gl, gr);
        }
    }
}

/* the patch as a picture of sound: across is time, away is pitch, and what stands out shines */
static void sing_aurora(Ctx *c)
{
    enum { P = 44, C = 64 };
    float ca = cosf(c->a), sa = sinf(c->a), fine = c->wx * .006f, sharp = 1.6f + rf(&c->ins) * 1.6f; int passes = c->busy > 0 ? 1 + c->busy : 1, hop = c->busy < 0 ? 1 - c->busy : 1; int base = step_at(c->p, c->p->root * 2.4f), skip = SCALE[c->p->scale].n > 6 ? 2 : 1;
    for (int k = 0; k < P && !*c->drop; k++) {
        float f = planet_note(c->p, base + k * skip) * c->up, e[C], mean = 0, pk = 1e-4f, gl, gr; if (f > 9000) break;
        for (int j = 0; j < C; j++) { float u = ((j + .5f) / C - .5f) * c->wx, v = ((k + .5f) / P - .5f) * c->wy; e[j] = world_height(c->w, c->x + u * ca + v * sa, c->y + u * sa - v * ca, fine); mean += e[j] / C; }
        for (int j = 0; j < C; j++) { e[j] = fabsf(e[j] - mean) + .3f * fabsf(e[j] - e[(j + 1) % C]); if (e[j] > pk) pk = e[j]; }
        for (int again = 1; again < hop; again++) { float e2[C]; for (int j = 0; j < C; j++) e2[j] = (e[(j + C - 2) % C] + e[(j + C - 1) % C] + e[j] * 2 + e[(j + 1) % C] + e[(j + 2) % C]) / 6; memcpy(e, e2, sizeof(e)); }
        double turns = floor((double)f * c->n / RATE + .5), w = turns / c->n * 6.283185307179586, p = rf(&c->r) * 6.28; float g = .16f / powf(1 + k, .42f) * ru(&c->r, .4f, 1);
        pan_of(rf(&c->r), &gl, &gr);
        double cr = cos(w), ci = sin(w), xr = cos(p), xi = sin(p); float env = 0;
        for (int i = 0; i < c->n; i++) {
            if (!(i & 63)) { float t = fmodf((float)i / c->n * passes + (passes > 1 ? k * .012f : 0), 1) * C; int a = (int)t % C; float fr = t - floorf(t); fr = fr * fr * (3 - 2 * fr); env = powf((e[a] + (e[(a + 1) % C] - e[a]) * fr) / pk, sharp); if (pk < .012f) env *= pk / .012f; }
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
        float f0 = pitch(c, rf(&c->ins), 260 / c->p->size, 2600 / c->p->size), rate = ru(&c->ins, .04f, .19f) * c->p->size, buzz = rf(&c->ins) < .5f ? 0 : ru(&c->ins, .5f, 5), ratio = ru(&c->ins, .25f, 3.1f), pan = (k + ru(&c->ins, .2f, .8f)) / who; int kind = ri(&c->ins, 0, 5), from = ri(&c->r, 0, c->w->tiny_n), syl = ri(&c->ins, 2, 8);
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
    float deep = powf(2, ru(&c->ins, -2.2f, .8f)) / c->p->size, way = rf(&c->ins) < .35f ? -.6f : rf(&c->ins) < .5f ? .15f : 1.3f, slow = powf(2, ru(&c->ins, -1, 2.2f)); int n = (int)(c->sec * (14 + 90 * c->l.rough) * powf(1.5f, c->busy) / sqrtf(slow)) + 2; const Stuff *m = stuff(c);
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
    float kick = ru(&c->ins, 1200, 9000), snap = ru(&c->ins, 1, 9), dirt = ru(&c->ins, .8f, 6), swing = ru(&c->ins, 0, .3f), low = pitch(c, 0, c->p->root * 1.1f, c->p->root * 2), one = (float)c->n / steps, hiss = ru(&c->ins, 1500, 7000), blipr = ru(&c->ins, .5f, 4.2f);
    float dens = .55f + .13f * c->busy; int kit = c->seed / 7 % 5;
    for (int s = 0; s < steps && !*c->drop; s++) {
        int at = (int)((s + (s & 1 ? swing : 0)) * one), i0 = s % 16 * stride + from; float h = line_at(&c->l, s % LINES, (float)s / steps);
        if ((s % 8 == 0 || (b[i0 % tn] && b[(i0 + 3) % tn])) && rf(&c->r) < dens + .4f) {
            if (kit == 1) strike(c, &STUFF[(c->seed >> 4) % 10], low * 2.5f, at, 1, .5f, .4f);
            else if (kit == 2) { double p = 0; float d = kick * 1.6f; for (int i = 0; i < (int)(d * 3); i++) { p += low * 2 * powf(9, 1 - (float)i / (d * 3)) / RATE; put(c, at + i, (p - floor(p) < .5 ? .5f : -.5f) * (1 - i / (d * 3)), .7f, .7f); } }
            else if (kit == 3) { Band q = { 0, 0 }; for (int i = 0; i < (int)(kick * 3); i++) put(c, at + i, band(&q, ru(&c->r, -1, 1), low * 5, 9) * expf(-i / kick) * 2.6f, .7f, .7f); }
            else { double p = 0; int len = (int)(kick * 5); for (int i = 0; i < len; i++) { p += low * (1 + snap * expf(-i / 600.f)) / RATE; put(c, at + i, tanhf((dirt + 1.5f) * sinf(TAU * (float)(p - floor(p)))) * expf(-i / kick) * .7f, .7f, .7f); } } }
        if (b[(i0 + 7) % tn] && rf(&c->r) < dens + .15f) { Band q = { 0, 0 }; float gl, gr, d = 250 + 2600 * h * h; pan_of(rf(&c->r), &gl, &gr); for (int i = 0; i < (int)d * 5; i++) put(c, at + i, band(&q, ru(&c->r, -1, 1), hiss, 1.6f) * expf(-i / d) * .7f, gl, gr); }
        if (b[(i0 + 11) % tn] && rf(&c->r) < dens) { float f = pitch(c, h, c->p->root * 3, c->p->root * 16), gl, gr, d = one * .3f; double p = 0, q = 0; pan_of((float)(s % 5) / 4, &gl, &gr); for (int i = 0; i < (int)(d * 4); i++) { p += f / RATE; q += f * blipr / RATE; float e = expf(-i / d); put(c, at + i, sinf(TAU * (float)(p - floor(p)) + 3 * e * sinf(TAU * (float)(q - floor(q)))) * e * .32f * (i < 40 ? i / 40.f : 1), gl, gr); } }
        if (s % 4 == 2 && b[(i0 + 5) % tn]) strike(c, m, pitch(c, h, c->p->root * 4, c->p->root * 12), at, .4f, .3f + .4f * h, .25f);
    }
}

/* somebody is sending. What they send is the code */
static void sing_signal(Ctx *c)
{
    float f0 = pitch(c, rf(&c->ins), 300, 1500), f1 = f0 * planet_note(c->p, 2) / planet_note(c->p, 0), baud = ru(&c->ins, 7, 26) * powf(1.75f, c->busy), fine = ru(&c->ins, .3f, 7); int bits = (int)(baud * c->sec) + 1, from = ri(&c->r, 0, c->w->tiny_n), way = ri(&c->ins, 0, 3);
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
    const Stuff *m = stuff(c); int notes = ri(&c->ins, 2, 6); float reg = powf(2, ru(&c->ins, -.4f, 1.4f)), air = powf(6, ru(&c->ins, -1, 1.2f));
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
    int parts = (c->sec < 1 ? 1 : c->sec < 5 ? 2 : 4) * (c->busy > 0 ? 1 << (c->busy + 1) / 2 : 1); float R = ru(&c->ins, .24f, 3.6f), drive = ru(&c->ins, 1.2f, 4), fb = ru(&c->ins, 0, .9f), pulse = rf(&c->ins) < .5f && c->busy <= 0 ? 0 : ru(&c->ins, 3, 11) * powf(1.6f, c->busy); if (c->busy < -1) drive *= .5f;
    if (rf(&c->ins) < .5f) R = roundf(R * 2) / 2 + .001f;
    if (pulse > 0) pulse = roundf(pulse * c->sec) / c->sec;
    for (int side = 0; side < 2 && !*c->drop; side++) {
        double p = 0, q = 0; float last = 0, f = 0, lp = 0, gl = side ? .35f : 1, gr = side ? 1 : .35f; int X = more(c);
        for (int i = -RATE / 4; i < c->n + X; i++) {
            float t = (float)((i % c->n + c->n) % c->n) / c->n, to; int k = (int)(t * parts) % parts;
            if (!(i & 63)) { to = pitch(c, .1f + .8f * line_at(&c->l, 1, (k + .5f) / parts), c->p->root * 1.1f, c->p->root * 4.5f) * (side ? 1.004f : 1); f = f ? f + (to - f) * .05f : to; }
            float idx = .4f + 7 * powf(line_at(&c->l, side ? 3 : 2, t), 1.4f), amp = pulse > 0 ? .25f + .75f * powf(.5f + .5f * cosf(TAU * pulse * t * c->sec), 3) : .5f + .5f * circle(c, 1, t);
            p += f / RATE; q += f * R / RATE;
            float x = sinf(TAU * (float)(p - floor(p)) + idx * sinf(TAU * (float)(q - floor(q)) + fb * last)); last = x;
            x = tanhf(x * drive * amp) * .42f; lp += (x - lp) * .45f;
            if (i >= 0) put(c, i, (lp + .2f * sinf(TAU * (float)(p - floor(p)))) * seam(c, i, X), gl, gr);
        }
    }
}

/* wind caught in pipes that change their length */
static void storm_pipes(Ctx *c);
static void sing_storm(Ctx *c)
{
    int way = c->seed / 5 % 6, X = more(c); float gl, gr;
    if (way == 1) {                              /* thunder: a crack, and then the hills answer */
        int n = 1 + (int)(c->sec * .45f * powf(1.5f, c->busy));
        for (int k = 0; k < n && !*c->drop; k++) { int at = (int)(c->n * (k + rf(&c->r) * .5f) / n), len = (int)(RATE * ru(&c->r, 1.2f, 3.6f)); float roll = 0, a = 0, b = 0, f = (90 + (c->seed % 331)) * ru(&c->r, .85f, 1.18f); Band q = { 0, 0 }; pan_of(rf(&c->r), &gl, &gr);
            for (int i = 0; i < len; i++) { float t = (float)i / len, x = ru(&c->r, -1, 1); if (!(i % 900)) roll = powf(rf(&c->r), 2); a += (roll - a) * .0012f; float cut = .008f + .12f * expf(-i / 5000.f); b += (x - b) * cut; float y = tanhf(b * 7) * (a + .9f * expf(-i / 3000.f)) * (1 - t) + band(&q, x, f, 6) * expf(-i / 9000.f) * .5f + (i < 1400 ? x * expf(-i / 260.f) * .8f : 0); put(c, at + i, y, gl, gr); } }
        return;
    }
    if (way == 2) {                              /* sand, thrown in handfuls */
        for (int v = 0; v < 3 && !*c->drop; v++) { Band q = { 0, 0 }; float g = 0, gust = 0, f0 = ru(&c->ins, 700, 5200), th = .9f - .1f * v; pan_of((v + .5f) / 3, &gl, &gr);
            for (int i = 0; i < c->n + X; i++) { float t = (float)(i % c->n) / c->n; if (!(i & 63)) gust = powf(circle(c, 2 + v + (c->busy > 0 ? c->busy * 3 : 0), t), 3) * (.2f + line_at(&c->l, v, t)); float x = ru(&c->r, -1, 1); g = fabsf(x) > th + .09f - gust * .12f ? x : g * .4f; put(c, i, band(&q, g, f0 * (.6f + 1.6f * gust), 1.4f) * (gust + .03f) * 3 * seam(c, i, X), gl, gr); } }
        return;
    }
    if (way == 3) {                              /* arcs: something is charged */
        float hum = 50 * (1 + (int)(3 * rf(&c->ins))) * c->p->pull; int n = (int)(c->sec * 4 * powf(1.7f, c->busy) * (.5f + 3 * c->l.rough)) + 1; double k = floor(hum * c->sec + .5) / c->n;
        for (int i = 0; i < c->n; i++) { float t = (float)i / c->n, a = .25f + .75f * powf(circle(c, 2, t), 2), s = sinf(TAU * (float)fmod(k * i, 1)); s = tanhf(s * 6 + 2 * s * s) * .16f * a; put(c, i, s, 1, .8f); }
        for (int z = 0; z < n && !*c->drop; z++) { int at = (int)(rf(&c->r) * c->n), len = (int)(RATE * ru(&c->r, .02f, .35f)); float p = ru(&c->r, 90, 900), h = 0; Band q = { 0, 0 }; pan_of(rf(&c->r), &gl, &gr); for (int i = 0; i < len; i++) { if (rf(&c->r) < p / RATE) h = ru(&c->r, .5f, 1) * (rf(&c->r) < .5f ? -1 : 1); put(c, at + i, (h * .5f + band(&q, h, 1500 + 6 * p, 3)) * (1 - (float)i / len), gl, gr); h *= .82f; } }
        return;
    }
    if (way == 4) {                              /* sirens, far away, never quite together */
        int n = 3 + c->seed % 3;
        for (int v = 0; v < n && !*c->drop; v++) { float a = pitch(c, (float)v / n, c->p->root * 2, c->p->root * 9), b = a * planet_note(c->p, 3) / c->p->root; int k = 1 + v % 3 + (c->busy > 0 ? c->busy : 0); double p = rf(&c->r); float lp = 0; pan_of((v + .5f) / n, &gl, &gr);
            for (int i = 0; i < c->n + X; i++) { float t = (float)(i % c->n) / c->n, m = circle(c, k, t + v * .17f); p += a * powf(b / a, m) / RATE; float s = 2 * (float)(p - floor(p)) - 1; lp += (tanhf(s * 2.4f) - lp) * (.05f + .16f * m); put(c, i, lp * (.25f + .75f * circle(c, 1 + v % 2, t)) * .5f * seam(c, i, X), gl, gr); } }
        return;
    }
    if (way == 5) {                              /* wires stretched across the canyon: the wind plays their overtones */
        float f = pitch(c, .1f, c->p->root * 1.5f, c->p->root * 4);
        for (int k = 2; k < 15 && !*c->drop; k++) { float q = f * k * (1 + c->p->odd * .01f * k), R = expf(-3.14159f * 5 / RATE), w = TAU * q / RATE, k1 = 2 * R * cosf(w), k2 = -R * R, y1 = 0, y2 = 0, e = 0; if (q > 9000) break; pan_of(rf(&c->r), &gl, &gr);
            for (int turn = 0; turn < 2; turn++) { Rnd z; rnd_seed(&z, c->seed, (uint32_t)k); for (int i = 0; i < c->n; i++) { if (!(i & 63)) { float t = (float)i / c->n, wind = 15 * line_at(&c->l, 2, t * (c->busy > 0 ? 1 + c->busy : 1)) * circle(c, 1, t) + 2, d = (wind - k) * .7f; e = expf(-d * d) + .02f; } float y = (rf(&z) - .5f) * e * (1 - R) * 14 + k1 * y1 + k2 * y2 + 1e-18f; y2 = y1; y1 = y; if (turn) put(c, i, y, gl, gr); } } }
        return;
    }
    storm_pipes(c);
}
static void storm_pipes(Ctx *c)
{
    static float d[4096]; float reg = powf(2, ru(&c->ins, -1, 2)), hold = ru(&c->ins, .93f, .995f), hard = ru(&c->ins, .25f, 1.4f), far = rf(&c->ins); int pipes = ri(&c->ins, 1, 5);
    for (int v = 0; v < pipes && !*c->drop; v++) {
        float f0 = pitch(c, (v + rf(&c->r) * (1 + far * 2)) / pipes * .8f, c->p->root * 1.5f * reg, c->p->root * 7 * reg), f1 = pitch(c, (v + rf(&c->r) * (1 + far * 2)) / pipes * .8f, c->p->root * 1.5f * reg, c->p->root * 7 * reg), gl, gr, lp = 0, hp = 0; int w = 0, turns = 1 + v % 2 + (c->busy > 0 ? c->busy * 2 : 0); Band b = { 0, 0 };
        pan_of((v + .5f) / pipes, &gl, &gr); memset(d, 0, sizeof(d)); int X = more(c);
        for (int i = -RATE; i < c->n + X; i++) {
            float t = (float)((i % c->n + c->n) % c->n) / c->n, h = line_at(&c->l, v, t), f = f0 * powf(f1 / f0, circle(c, turns, t)), L = RATE / f; if (L > 4000) L = 4000;
            float gust = c->busy < 0 ? .5f + .2f * c->busy * (.5f - h) * .5f : powf(circle(c, 1 + v + c->busy * 3, t + .2f * v), 2 + c->busy) * (.3f + h), x = band(&b, ru(&c->r, -1, 1), f * (1.5f + 5 * h), 1.5f) * gust, p = w - L; if (p < 0) p += 4096;
            int a = (int)p; float s = d[a & 4095] + (d[(a + 1) & 4095] - d[a & 4095]) * (p - a);
            lp += (s - lp) * .55f; hp += (lp - hp) * .004f; s = tanhf((lp - hp) * hold + x * hard); d[w] = s; w = (w + 1) & 4095;
            if (i >= 0) put(c, i, s * .5f * seam(c, i, X), gl, gr);
        }
    }
}

/* pipes and bellows. Each code has its own stops pulled */
static void sing_organ(Ctx *c)
{
    static const float FOOT[9] = { .5f, 1, 1.5f, 2, 3, 4, 5, 6, 8 };
    float stop[9], sum = 0, gl, gr, shake = ru(&c->ins, 0, .22f), wheeze = ru(&c->ins, .005f, .05f); int chords = (c->sec < 1 ? 1 : c->sec < 5 ? 2 : 4) << (c->busy > 0 ? (c->busy + 1) / 2 : 0), k6 = (int)(c->sec * ru(&c->ins, 3.5f, 7)) + 1; if (chords > 16) chords = 16;
    for (int i = 0; i < 9; i++) { stop[i] = rf(&c->ins) < .5f ? ru(&c->ins, .2f, 1) : 0; sum += stop[i]; } if (sum < .5f) stop[1] = stop[4] = 1;
    for (int ch = 0; ch < chords; ch++) for (int v = 0; v < 4 && !*c->drop; v++) {
        float f = pitch(c, (v + .8f * line_at(&c->l, v, (ch + .5f) / chords)) / 4, c->p->root * 1.5f, c->p->root * 9); int at = (int)((double)c->n * ch / chords), hold = c->n / chords, tail = hold / 3 < RATE / 6 ? hold / 3 : RATE / 6, len = hold + tail; float ph[9] = { 0 }, w[9], lp = 0; pan_of((v + .5f) / 4, &gl, &gr);
        for (int j = 0; j < 9; j++) { w[j] = f * FOOT[j] * (1 + ru(&c->r, -.0025f, .0025f)) / RATE; if (f * FOOT[j] > 9000) w[j] = 0; ph[j] = rf(&c->r); }
        for (int i = 0; i < len; i++) { float s = 0, e = i < tail ? sinf(TAU / 4 * i / tail) : i >= hold ? cosf(TAU / 4 * (i - hold) / tail) : 1, trem = 1 - shake * (.5f + .5f * sinf(TAU * k6 * (float)((at + i) % c->n) / c->n)); for (int j = 0; j < 9; j++) if (stop[j] > 0 && w[j] > 0) { ph[j] += w[j]; if (ph[j] >= 1) ph[j] -= 1; float x = ph[j] * 2 - 1; s += 4 * x * (1 - fabsf(x)) * stop[j]; } lp += (ru(&c->r, -1, 1) - lp) * .3f; put(c, at + i, (s * .3f + lp * wheeze * 4) * e * trem, gl, gr); }
    }
}

/* thousands of legs */
static void sing_insects(Ctx *c)
{
    int kinds = 3 + ri(&c->ins, 0, 3);
    for (int v = 0; v < kinds && !*c->drop; v++) {
        float f = pitch(c, rf(&c->ins), 700, 4200) , buzz = ru(&c->ins, 16, 140) * powf(1.35f, c->busy), gl, gr, duty = ru(&c->ins, .2f, .6f), g = 0, wob = ru(&c->ins, .002f, .03f); if (f > 5200) f = 5200; int songs = 1 + (int)(c->sec * ru(&c->ins, .3f, 3.2f)); double p = 0; buzz = floorf(buzz * c->sec + 1) / c->n; f = floorf(f * c->sec) / c->n; pan_of((v + rf(&c->r)) / kinds, &gl, &gr); float o = rf(&c->r); int X = more(c);
        for (int i = 0; i < c->n + X; i++) { float t = (float)(i % c->n) / c->n, b = fmodf(buzz * i, 1), s = fmodf(t * songs + o, 1); g += ((b < duty && s < .62f ? 1.f : 0) - g) * .03f; p += f * (1 + wob * sinf(TAU * t * songs * 3)); float x = sinf(TAU * (float)(p - floor(p)) + .8f * g * sinf(TAU * b)); put(c, i, x * g * (.35f + .65f * line_at(&c->l, v % LINES, t)) * .4f * seam(c, i, X), gl, gr); }
    }
}

/* very large, very slow, a long way down */
static void sing_whales(Ctx *c)
{
    int n = 1 + (int)(c->sec * .55f * powf(1.4f, c->busy));
    float beast[3][6]; for (int i = 0; i < 3; i++) { float *B = beast[i]; B[0] = pitch(c, rf(&c->ins), 70, 520); B[1] = ru(&c->ins, .45f, 2.4f); B[2] = ru(&c->ins, .7f, 1.8f); B[3] = rf(&c->ins) < .35f ? ru(&c->ins, 12, 60) : 0; B[4] = ru(&c->ins, .3f, 2.4f); B[5] = rf(&c->ins) < .5f ? 1 : ru(&c->ins, .5f, 3.1f); }
    for (int k = 0; k < n + 1 && !*c->drop; k++) {
        const float *B = beast[ri(&c->r, 0, 3)];
        float a = B[0] * (ri(&c->r, 0, 3) ? 1 : 1.5f), b = a * B[1], m = a * B[2], gl, gr, creak = B[3], fm = B[4], r = B[5]; int len = (int)(RATE * ru(&c->r, .9f, 3.4f) * (c->sec < 1.5f ? .4f : 1)), at = (int)(c->n * (k + .5f * rf(&c->r)) / (n + 1)); double p = 0, q = 0; pan_of(rf(&c->r), &gl, &gr);
        for (int i = 0; i < len; i++) { float t = (float)i / len, f = (1 - t) * (1 - t) * a + 2 * t * (1 - t) * m + t * t * b, e = sinf(3.14159f * powf(t, .7f)); p += f / RATE; q += f * r / RATE; float s = sinf(TAU * (float)(p - floor(p)) + fm * e * sinf(TAU * (float)(q - floor(q)))); if (creak > 0) s *= powf(.5f + .5f * sinf(TAU * creak * (1 + t) * i / RATE), 4); for (int ec = 0; ec < 3; ec++) put(c, at + i + ec * 15500, s * e * e * .5f * powf(.42f, ec), ec & 1 ? gr : gl, ec & 1 ? gl : gr); }
    }
}

/* a little machine that knows one tune: the heights of the land */
static void sing_musicbox(Ctx *c)
{
    const Stuff *m = stuff(c); int per = c->sec < .4f ? 4 : c->sec < 1.4f ? 8 : c->sec < 3 ? 16 : c->sec < 6 ? 32 : 64, hands = 1 + c->seed % 3, base = step_at(c->p, c->p->root * (5 + 6 * rf(&c->ins))), span = 9 + ri(&c->ins, 0, 8), was = 99; per = per * (c->busy < 0 ? 4 + c->busy / 2 : 4 + c->busy) / 4; if (per < 2) per = 2;
    for (int h = 0; h < hands; h++) { int cyc = h ? per * (h + 1) / (h + 2) : per; if (cyc < 2) cyc = 2; for (int i = 0; i < cyc && !*c->drop; i++) { float t = (float)i / cyc, y = line_at(&c->l, (h * 2 + 1) % LINES, t); int st = base + (int)(y * span) - h * SCALE[c->p->scale].n, on = c->w->tiny[(c->seed % 97 + (uint32_t)i * (h + 1)) % (uint32_t)c->w->tiny_n]; if (!on && (st == was || h)) continue; was = st; Stuff q = *m; q.ring = .5f + .3f * m->ring; if (q.ring > 1.3f) q.ring = 1.3f; strike(c, &q, planet_note(c->p, st) * c->up, (int)(t * c->n), (on ? .8f : .4f) * (h ? .6f : 1), .25f + .5f * y, .5f); } }
}

/* something thick, boiling slowly */
static void sing_lava(Ctx *c)
{
    int n = (int)(c->sec * 5 * powf(1.55f, c->busy) * (.6f + 2 * c->l.rough)) + 2; float thick = powf(2, ru(&c->ins, -2.6f, 1.1f)), glue = ru(&c->ins, .3f, 9), ring = ru(&c->ins, 1.5f, 16), floor_ = rf(&c->ins) * rf(&c->ins) * 4; int fizz = rf(&c->ins) < .35f, clusters = 1 + ri(&c->ins, 0, 5); if (fizz) n = n * 5 / 2;
    for (int k = 0; k < n && !*c->drop; k++) {
        float t = (float)k / n + ru(&c->r, 0, .7f) / n, h = line_at(&c->l, k % LINES, t), f = pitch(c, h, 75, 640) / thick, gl, gr, up = ru(&c->r, .5f, 5); int len = (int)(RATE * ru(&c->r, .05f, .30f) * (fizz ? .3f : 1) * sqrtf(thick)); if (circle(c, clusters, t) < .35f) continue; double p = 0; Band b = { 0, 0 }; pan_of(rf(&c->r), &gl, &gr);
        for (int i = 0; i < len; i++) { float x = (float)i / len, q = f * (1 + (up - 1) * powf(x, glue * .5f + .5f)); p += q / RATE; float s = 2 * (float)(p - floor(p)) - 1; s = band(&b, tanhf(s * 2), q * (2 + 5 * x), ring); put(c, (int)(t * c->n) + i, s * sinf(3.14159f * powf(x, .5f)) * (.4f + .6f * h), gl, gr); }
    }
    float lp = 0, l2 = 0; int X = more(c); for (int i = 0; i < c->n + X; i++) { float t = (float)(i % c->n) / c->n; lp += (ru(&c->r, -1, 1) - lp) * .02f; l2 += (lp - l2) * .03f; put(c, i, l2 * floor_ * (.4f + .6f * circle(c, 2, t)) * seam(c, i, X), .7f, .7f); }
}

/* someone reads the code aloud, in a language we don't have */
static void sing_speech(Ctx *c)
{
    const char *z = c->w->code; int len = (int)strlen(z), from = ri(&c->r, 0, len), n = (int)(c->sec * (2.2f + 5 * rf(&c->r)) * powf(1.4f, c->busy)) + 1, robot = rf(&c->ins) < .4f; float big = powf(2, ru(&c->ins, -1.1f, 1.1f)), hush = rf(&c->ins) < .25f ? .9f : .08f, sing = rf(&c->ins) < .3f ? 1 : 0, voice = pitch(c, .4f * rf(&c->ins), 95 / big, 280 / big), at = 0, unit = (float)c->n / n, f = voice, pan = ru(&c->ins, .35f, .65f);
    for (int i = 0; i < n && !*c->drop; i++, at += unit) {
        int k = (unsigned char)z[(from + i) % len]; if (k % 11 == 0) continue;                               /* a breath */
        float g = sing > 0 ? pitch(c, line_at(&c->l, 2, (float)i / n), voice, voice * 4) : voice * (1 + .5f * line_at(&c->l, 2, (float)i / n)) * (robot ? 1 : 1.06f - .12f * (i % 5) / 5); int L = (int)(unit * (.55f + .5f * (k % 3) / 2.f)); if (L > RATE / 2) L = RATE / 2;
        if (k % 3 == 0) { Band q = { 0, 0 }; float gl, gr; pan_of(pan, &gl, &gr); int s = (int)(RATE * (.02f + .05f * (k % 4) / 3)); for (int j = 0; j < s; j++) put(c, (int)at - s / 2 + j, band(&q, ru(&c->r, -1, 1), 1800 + 900 * (k % 6), 2) * sinf(3.14159f * j / s) * .7f, gl, gr); }        /* s, sh, f */
        else if (k % 3 == 1) { float gl, gr; pan_of(pan, &gl, &gr); for (int j = 0; j < 500; j++) put(c, (int)at + j, ru(&c->r, -1, 1) * expf(-j / 90.f) * .5f, gl, gr); }                       /* t, k, p */
        throat(c, (int)at, L, robot ? g : f, g, k % 6, (k * 7 + 3) % 6 + .4f, robot ? 0 : hush, .9f, pan); f = g;
    }
}

/* ---------- the laws. All of them go round with the loop ---------- */

static inline float at_ring(const float *r, int n, int ch, double p) { if (p < 0 || p >= n) { p -= n * (double)(long)(p / n); if (p < 0) p += n; } int a = (int)p; if (a >= n) a = 0; int b = a + 1 < n ? a + 1 : 0; float f = (float)(p - a); return r[2 * a + ch] + (r[2 * b + ch] - r[2 * a + ch]) * f; }
static void fft(float *re, float *im, int n, const float *tw)      /* tw: n/2 turns, cos and sin, worked out once */
{
    for (int i = 1, j = 0; i < n; i++) { int b = n >> 1; for (; j & b; b >>= 1) j ^= b; j ^= b; if (i < j) { float t = re[i]; re[i] = re[j]; re[j] = t; t = im[i]; im[i] = im[j]; im[j] = t; } }
    for (int l = 2; l <= n; l <<= 1) {
        int step = n / l;
        for (int i = 0; i < n; i += l) for (int k = 0; k < l / 2; k++) { int x = i + k, y = x + l / 2; float cr = tw[2 * k * step], ci = tw[2 * k * step + 1], r = re[y] * cr - im[y] * ci, m = re[y] * ci + im[y] * cr; re[y] = re[x] - r; im[y] = im[x] - m; re[x] += r; im[x] += m; }
    }
}
static int more_n(int n) { return n / 8 < 400 ? n / 8 : 400; }
static void one_law(const Planet *p, uint32_t seed, float *ring, int n, volatile int *drop)
{
    if (p->law == L_CLEAR || p->law == L_HEAVY || n < 64) return;
    float *o = calloc((size_t)n * 2, sizeof(float)); if (!o) return;
    Rnd r; rnd_seed(&r, seed, 31); float sec = (float)n / RATE, A = p->law_a, B = p->law_b; double was = 0, is = 0;
    for (int i = 0; i < n * 2; i++) was += ring[i] * ring[i];
    switch (p->law) {
    case L_THIN: for (int ch = 0; ch < 2; ch++) { float lp = 0, k = .06f + .05f * A; for (int i = -n / 4; i < n; i++) { float x = ring[2 * ((i + n) % n) + ch]; lp += (x - lp) * k; if (i >= 0) o[2 * i + ch] = x - lp; } } break;
    case L_WATER: {                              /* everything through something that moves */
        int k1 = 1 + (int)(sec * .4f), k2 = 1 + (int)(sec * 1.3f); float lo = 160 + 240 * A;
        for (int ch = 0; ch < 2; ch++) { Band b = { 0, 0 }; float g = 0; for (int i = -RATE / 5; i < n; i++) { int j = ((i % n) + n) % n; float t = (float)j / n; double d = 700 + 520 * sinf(TAU * (t * k2 + ch * .25f)); float x = ring[2 * j + ch] * .6f + at_ring(ring, n, ch, j - d) * .6f, f = lo * powf(6, .5f + .5f * sinf(TAU * (t * k1 + ch * .1f + B))); float bp = band(&b, x, f, 2.2f), q = 1 - expf(-TAU * f / RATE); g += (x - g) * q; if (i >= 0) o[2 * j + ch] = bp * .8f + g; } }
        break; }
    case L_BACK: for (int i = 0; i < n; i++) { o[2 * i] = ring[2 * (n - 1 - i)]; o[2 * i + 1] = ring[2 * (n - 1 - i) + 1]; } break;
    case L_MIRROR: {
        double k = floor(p->root * (2.3 + 9 * A) * sec + .5), k2 = k + 1 + floor(sec * (1 + 5 * B));
        for (int i = 0; i < n; i++) { float t = (float)i / n; float s = sinf(TAU * (float)fmod(k * t, 1)), z = sinf(TAU * (float)fmod(k2 * t, 1)); o[2 * i] = ring[2 * i] * (.18f + 1.5f * s); o[2 * i + 1] = ring[2 * i + 1] * (.18f + 1.5f * z); }
        break; }
    case L_FROZEN: {                             /* the colours stay, the moments are gone */
        int W = 1 << 15; while (W > 512 && W > n * 2) W >>= 1;
        float *re = malloc((size_t)W * sizeof(float)), *im = malloc((size_t)W * sizeof(float)), *tw = malloc((size_t)W * sizeof(float)), *win = malloc((size_t)W * sizeof(float)); int hops = n * 4 / W; if (hops < 4) hops = 4;
        for (int i = 0; tw && win && i < W / 2; i++) { tw[2 * i] = (float)cos(-6.283185307179586 * i / W); tw[2 * i + 1] = (float)sin(-6.283185307179586 * i / W); }
        for (int i = 0; win && i < W; i++) win[i] = .5f - .5f * cosf(TAU * i / W);
        for (int h = 0; re && im && tw && win && h < hops && !*drop; h++) for (int ch = 0; ch < 2; ch++) {
            int at = (int)((double)n * h / hops);
            for (int i = 0; i < W; i++) { re[i] = ring[2 * ((at + i) % n) + ch] * win[i]; im[i] = 0; }
            fft(re, im, W, tw);
            for (int i = 1; i < W / 2; i++) { float m = sqrtf(re[i] * re[i] + im[i] * im[i]), a = rf(&r) * TAU; re[i] = m * cosf(a); im[i] = -m * sinf(a); re[W - i] = re[i]; im[W - i] = -im[i]; }
            re[0] = im[0] = re[W / 2] = im[W / 2] = 0;
            fft(re, im, W, tw);
            for (int i = 0; i < W; i++) o[2 * ((at + i) % n) + ch] += re[i] / W * win[i];
        }
        free(re); free(im); free(tw); free(win); break; }
    case L_BROKEN: {                             /* moments get stuck, or lost */
        int parts = sec < .6f ? 4 : sec < 2.5f ? 8 : 16, fade = 160; parts *= 1 + (A > .6f);
        for (int s = 0; s < parts; s++) {
            int a = (int)((double)n * s / parts), b = (int)((double)n * (s + 1) / parts), what = ri(&r, 0, 10), from = a, len = b - a;
            if (what < 4) len = (b - a) >> (1 + what % 4); else if (what == 4) from = (int)(rf(&r) * n); else if (what == 5) continue;
            if (len < fade * 2 + 2) len = b - a;
            for (int i = 0; i < b - a; i++) { int k = i % len, j = (from + (what == 6 ? len - 1 - k : k)) % n; float g = k < fade ? (float)k / fade : len - 1 - k < fade ? (float)(len - 1 - k) / fade : b - a - i < fade ? (float)(b - a - i) / fade : 1; o[2 * (a + i)] = ring[2 * j] * g; o[2 * (a + i) + 1] = ring[2 * j + 1] * g; }
        }
        break; }
    case L_RUST: {
        float g = 6 + 14 * A, hold[2] = { 0, 0 }; int every = 2 + (int)(9 * B); float peak = 1e-4f; for (int i = 0; i < n * 2; i++) if (fabsf(ring[i]) > peak) peak = fabsf(ring[i]);
        for (int i = 0; i < n; i++) for (int ch = 0; ch < 2; ch++) { float x = ring[2 * i + ch] / peak; if (i % every == 0) hold[ch] = x * (1 + .35f * ru(&r, -1, 1)); float y = tanhf(g * hold[ch] + .25f) - .245f; o[2 * i + ch] = y - .45f * sinf(3 * hold[ch] * g * .3f); }
        break; }
    case L_MAGNET: {                             /* three notes that everything sets ringing */
        static float d[3][4096];
        for (int ch = 0; ch < 2; ch++) for (int v = 0; v < 3 && !*drop; v++) {
            float f = planet_note(p, 3 + v * 2 + (int)(A * 5)) * p->pull * (ch ? 1.003f : 1), L = RATE / f, lp = 0, fb = .955f + .035f * B; int w = 0; while (L > 4000) L *= .5f; memset(d[v], 0, sizeof(d[v]));
            for (int i = -RATE * 3 / 2; i < n; i++) { int j = ((i % n) + n) % n; float q = w - L; if (q < 0) q += 4096; int a = (int)q; float s = d[v][a & 4095] + (d[v][(a + 1) & 4095] - d[v][a & 4095]) * (q - a); lp += (s - lp) * .6f; d[v][w] = ring[2 * j + ch] * .3f + lp * fb; w = (w + 1) & 4095; if (i >= 0) o[2 * j + ch] += s + ring[2 * j + ch] * .06f; }
        }
        break; }
    case L_BENT: {
        int k = 1 + (int)(sec * (.3f + A * 1.6f)), k2 = k * 3 + 1; double a = (.10 + .20 * B) * n / (6.2831853 * k), a2 = .03 * n / (6.2831853 * k2);
        for (int i = 0; i < n; i++) { float t = (float)i / n; double q = i + a * sinf(TAU * k * t) + a2 * sinf(TAU * k2 * t); o[2 * i] = at_ring(ring, n, 0, q); o[2 * i + 1] = at_ring(ring, n, 1, q + 220); }
        break; }
    case L_SHADOW: {                             /* a second one, elsewhere on the scale, a moment late; and a third far below */
        double by[2] = { planet_note(p, 2 + (int)(A * 3)) / p->root, .5 };
        int G = 2880, g = (int)(n / (G / 2)); if (g < 1) g = 1;
        double hop = (double)n / g; int late = (int)((.04f + .14f * B) * RATE);
        for (int v = 0; v < 2; v++) for (int h = 0; h < g && !*drop; h++) { int at = (int)(h * hop), W = (int)(hop * 2); for (int i = 0; i < W; i++) { float w = .5f - .5f * cosf(TAU * i / W); int j = (at + i + late) % n; for (int ch = 0; ch < 2; ch++) o[2 * j + (v ? ch : !ch)] += at_ring(ring, n, ch, at + W * .5 + (i - W * .5) * by[v]) * w * (v ? .55f : .8f); } }
        for (int i = 0; i < n * 2; i++) o[i] += ring[i] * .55f;
        break; }
    case L_TIDE: {                               /* it swells, brightens, draws back */
        int k = 1 + (int)(sec * (.25f + .5f * A)); float lp[2] = { 0, 0 };
        for (int i = -RATE / 10; i < n; i++) { int j = ((i % n) + n) % n; float t = (float)j / n, w = .5f - .5f * cosf(TAU * (t * k + B)), e = powf(w, 1.6f), g = .015f + .75f * e; for (int ch = 0; ch < 2; ch++) { lp[ch] += (ring[2 * j + ch] - lp[ch]) * g; if (i >= 0) o[2 * j + ch] = lp[ch] * (.05f + .95f * e); } }
        break; }
    case L_CANON: {                              /* and again, from over there, higher each time */
        int d = n / (3 + (int)(A * 3) * 2 + 0); if (d < 1) d = 1; float s = planet_note(p, 2) / p->root, up = 1;
        for (int v = 0; v < 4; v++, up *= B < .5f ? 1 : s) for (int i = 0; i < n; i++) { float g = powf(.72f, v); double q = up == 1 ? i - (double)v * d : 0; for (int ch = 0; ch < 2; ch++) { float x; if (up == 1) x = at_ring(ring, n, ch, q); else { int W = 2400, z = i % W, z2 = (z + W / 2) % W; double b0 = i - z - (double)v * d, b1 = i - z2 - (double)v * d; float w = .5f - .5f * cosf(TAU * z / W); x = at_ring(ring, n, ch, b0 + z * up) * w + at_ring(ring, n, ch, b1 + z2 * up) * (1 - w); } o[2 * i + (v & 1 ? !ch : ch)] += x * g * (ch == (v >> 1 & 1) ? 1 : .6f); } }
        break; }
    case L_FLICKER: {                            /* on and off, faster than you can count or slower than you'd like */
        int k = (int)(sec * powf(2, 2 + 3.4f * A)) + 2; float g[2] = { 0, 0 }; uint32_t bits = seed * 2654435761u | 0x11111111u;
        for (int i = -2000; i < n; i++) { int j = ((i % n) + n) % n, st = (int)((double)j * k / n); for (int ch = 0; ch < 2; ch++) { float to = bits >> ((st + ch * (B > .5f ? 5 : 0)) & 31) & 1 ? 1 : .03f; g[ch] += (to - g[ch]) * .012f; if (i >= 0) o[2 * j + ch] = ring[2 * j + ch] * g[ch]; } }
        break; }
    case L_FOLD: {                               /* too big for the space it's in, so it folds back on itself */
        float peak = 1e-4f; int k = 1 + (int)(sec * .5f); for (int i = 0; i < n * 2; i++) if (fabsf(ring[i]) > peak) peak = fabsf(ring[i]);
        float lp[2] = { 0, 0 }; for (int i = 0; i < n; i++) { float t = (float)i / n, d = (2 + 9 * A) * (.4f + .6f * (.5f + .5f * sinf(TAU * t * k))) / peak; for (int ch = 0; ch < 2; ch++) { float y = sinf(ring[2 * i + ch] * d + .5f * B); lp[ch] += (y - .5f * B - lp[ch]) * .4f; o[2 * i + ch] = lp[ch]; } }
        break; }
    case L_MOUTH: {                              /* everything is said, not played */
        int k = 1 + (int)(sec * (1 + 3 * A));
        for (int ch = 0; ch < 2; ch++) { Band b[3] = { { 0, 0 } }; for (int i = -RATE / 20; i < n; i++) { int j = ((i % n) + n) % n; float t = (float)j / n * k, fr = t - floorf(t); int x = (int)(seed + (uint32_t)((int)t % k) * 5) % 6, y = (int)(seed + (uint32_t)(((int)t + 1) % k) * 5) % 6; if (x < 0) x += 6; if (y < 0) y += 6; fr = fr * fr * (3 - 2 * fr); float in = ring[2 * j + ch], s = 0; for (int q = 0; q < 3; q++) s += band(&b[q], in, (MOUTH[x][q] + (MOUTH[y][q] - MOUTH[x][q]) * fr) / p->size, 7) * (1.4f - .3f * q); if (i >= 0) o[2 * j + ch] = s + in * .12f; } }
        break; }
    case L_STAIRS: {                             /* each moment a step higher than the last, and then all the way down */
        int st = sec < .6f ? 3 : sec < 3 ? 4 + (int)(A * 5) : 6 + (int)(A * 7), W = 2400;
        for (int i = 0; i < n; i++) { int k = (int)((double)i * st / n), j = B < .7f ? k : st - 1 - k; float up = planet_note(p, j - st / 3) / p->root; int z = i % W, z2 = (z + W / 2) % W; float w = .5f - .5f * cosf(TAU * z / W); for (int ch = 0; ch < 2; ch++) o[2 * i + ch] = at_ring(ring, n, ch, i - z + (double)z * up) * w + at_ring(ring, n, ch, i - z2 + (double)z2 * up) * (1 - w); }
        int x = more_n(n); for (int i = 0; i < x; i++) { float t = (float)i / x; for (int ch = 0; ch < 2; ch++) o[2 * i + ch] *= t; for (int ch = 0; ch < 2; ch++) o[2 * (n - 1 - i) + ch] *= t; }
        break; }
    }
    for (int i = 0; i < n * 2; i++) is += o[i] * o[i];
    float g = is > 1e-9 ? (float)sqrt(was / is) : 1; if (g > 12) g = 12;
    for (int i = 0; i < n * 2; i++) ring[i] = o[i] * g;
    free(o);
}

void planet_law(const Planet *p, uint32_t seed, float *ring, int n, volatile int *drop)
{
    one_law(p, seed, ring, n, drop);
    if (p->law2 > 0 && !*drop) { Planet q = *p; q.law = p->law2; q.law_a = p->law_b * .8f; q.law_b = p->law_a; one_law(&q, seed + 9, ring, n, drop); }
}

void species_sing(int kind, const World *w, const Planet *p, uint32_t seed, uint32_t take, float x, float y, float a, float wx, float wy, float up, int busy, float *ring, int n, float gain, volatile int *drop)
{
    static void (*const VOICE[SPECIES])(Ctx *) = { sing_ground, sing_bells, sing_strings, sing_choir, sing_aurora, sing_creatures, sing_rain, sing_machine, sing_signal, sing_bowed, sing_growl, sing_storm, 0, sing_organ, sing_insects, sing_whales, sing_musicbox, sing_lava, sing_speech };
    if (kind < 0 || kind >= SPECIES || !VOICE[kind]) return;
    Ctx *c = calloc(1, sizeof(*c)); float *o = calloc((size_t)n * 2, sizeof(float)); double sq = 0, ml = 0, mr = 0; float pk = 1e-5f;
    if (!c || !o) { free(c); free(o); return; }
    c->o = o; c->n = n; c->w = w; c->p = p; c->sec = (float)n / RATE; c->up = up * p->pull * p->reg; c->x = x; c->y = y; c->a = a; c->wx = wx; c->wy = wy; c->busy = busy; c->seed = seed; c->drop = drop;
    rnd_seed(&c->r, take, 99); rnd_seed(&c->ins, seed, 199);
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
