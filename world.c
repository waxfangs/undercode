/* UNDERCODE - see world.h */
#include <math.h>
#include <stdlib.h>
#include <string.h>
#include "about.h"
#include "moods.h"
#include "par.h"
#include "qr.h"
#include "world.h"

static inline uint32_t hash3(uint32_t s, int x, int y)
{
    uint32_t h = s ^ (uint32_t)x * 0x9e3779b1u ^ (uint32_t)y * 0x85ebca77u;
    h ^= h >> 15; h *= 0x2c1b3c6du; h ^= h >> 12; h *= 0x297a2d39u; h ^= h >> 15;
    return h;
}
static inline float h01(uint32_t h) { return (h >> 8) * (1.f / 16777216.f); }
static inline int ifl(float x) { int i = (int)x; return i - (x < i); }
static inline float clamp01(float x) { return x < 0 ? 0 : x > 1 ? 1 : x; }
static inline float noise(uint32_t s, float x, float y)          /* 0..1, soft */
{
    int i = ifl(x), j = ifl(y);
    float u = x - i, v = y - j;
    u = u * u * (3 - 2 * u); v = v * v * (3 - 2 * v);
    float a = h01(hash3(s, i, j)), b = h01(hash3(s, i + 1, j)), c = h01(hash3(s, i, j + 1)), d = h01(hash3(s, i + 1, j + 1));
    return a + (b - a) * u + (c - a) * v + (a - b - c + d) * u * v;
}

void world_free(World *w) { free(w->ink); free(w->tiny); memset(w, 0, sizeof(*w)); w->empty = 1; }

void world_make(World *w, const char *code, int body)
{
    unsigned char bars[240];
    int modules = 0, len = (int)strlen(code), n;
    memset(w, 0, sizeof(*w));
    if (!len) { w->empty = 1; return; }
    memcpy(w->code, code, (size_t)len + 1);
    w->seed = 2166136261u;
    for (int i = 0; i < len; i++) w->seed = (w->seed ^ (uint8_t)code[i]) * 16777619u;
    w->mood = mood_of(w->seed);
    n = stripes(code, bars, 220, &modules);
    w->can_stripe = n > 0;
    /* a product is certainly a barcode. Words might have been either: short and plain, stripes */
    if (body < 0) body = n > 0 && !strstr(code, "://") ? BODY_STRIPES : BODY_SQUARES;
    if (!n) body = BODY_SQUARES;
    w->body = body;
    if (body == BODY_STRIPES) {
        w->cols = modules; w->rows = 1; w->w = 100; w->h = 58; w->cell = 100.f / modules;
        w->ink = calloc((size_t)modules, 1);
        for (int i = 0, at = 0; i < n; i++) for (int k = 0; k < bars[i]; k++) w->ink[at++] = !(i & 1);
    } else {
        uint8_t *m = calloc(QR_SIDE, QR_SIDE);
        int S = qr_make(code, len, m);
        if (!S) {                                /* too long for that: its letters themselves, eight squares each */
            S = (int)ceilf(sqrtf(len * 8.f));
            free(m); m = calloc((size_t)S, (size_t)S);
            for (int i = 0; i < len * 8; i++) m[i] = (uint8_t)code[i / 8] >> (7 - i % 8) & 1;
        }
        w->cols = w->rows = S; w->w = w->h = 66; w->cell = 66.f / S; w->ink = m;
    }
    w->tiny_n = len * 8;
    w->tiny = malloc((size_t)w->tiny_n);
    for (int i = 0; i < w->tiny_n; i++) w->tiny[i] = (uint8_t)code[i / 8] >> (7 - i % 8) & 1;
}

int world_ink(const World *w, float x, float y)
{
    if (w->empty) return 0;
    x += w->w / 2; y += w->h / 2;
    if (x < 0 || y < 0 || x >= w->w || y >= w->h) return 0;
    int c = (int)(x / w->cell), r = w->rows == 1 ? 0 : (int)(y / w->cell);
    if (c >= w->cols) c = w->cols - 1;
    if (r >= w->rows) r = w->rows - 1;
    return w->ink[r * w->cols + c];
}

/* how far to the nearest edge between black and white, plus inside black. At most one square; id: which bar or square it is */
static float edge_of(const World *w, float x, float y, int *id)
{
    float X = (x + w->w / 2) / w->cell, Y = w->rows == 1 ? (y + w->h / 2) : (y + w->h / 2) / w->cell;
    int c = ifl(X), r = w->rows == 1 ? 0 : ifl(Y), N = w->cols, R = w->rows;
    float fx = X - c, fy = Y - r;
#define INK(cc, rr) ((cc) >= 0 && (rr) >= 0 && (cc) < N && (rr) < R && w->ink[(rr) * N + (cc)])
    if (R == 1) {
        float over = Y < 0 ? Y : Y > w->h ? w->h - Y : 1e9f;     /* above or below the stripes */
        int v = over > 0 && INK(c, 0), k = c;
        float d = 1;
        if (over <= 0) { *id = 0; if (!INK(c, 0)) return -1; return over < -1 ? -1 : over; }
        if (v != INK(c - 1, 0)) d = fx;
        if (v != INK(c + 1, 0) && 1 - fx < d) d = 1 - fx;
        d *= w->cell;
        if (v && over < d) d = over;
        while (v && k > 0 && INK(k - 1, 0)) k--;
        *id = k;
        return v ? d : -d;
    }
    int v = INK(c, r);
    float d = 1;
    if (v != INK(c - 1, r)) d = fx;
    if (v != INK(c + 1, r) && 1 - fx < d) d = 1 - fx;
    if (v != INK(c, r - 1) && fy < d) d = fy;
    if (v != INK(c, r + 1) && 1 - fy < d) d = 1 - fy;
    *id = r * N + c;
    return (v ? d : -d) * w->cell;
}

float world_height(const World *w, float x, float y, float fine)
{
    uint32_t s = w->seed;
    float h = 0;
    if (w->empty) return 0;
    if (fabsf(x) > w->w / 2 + 14 || fabsf(y) > w->h / 2 + 14) return 0;
    /* the edges crumble, more in some places than in others */
    float worn = noise(s + 1, x * .11f, y * .07f), X = x, Y = y;
    worn = clamp01(worn * 2.1f - .55f);
    if (fine < .3f) {
        float a = .05f + .20f * worn;
        X += (noise(s + 2, x * 1.1f, y * 1.3f) - .5f) * a; Y += (noise(s + 3, x * 1.2f, y * 1.1f) - .5f) * a;
        if (fine < .07f) { a = .03f + .10f * worn; X += (noise(s + 4, x * 5.3f, y * 5.1f) - .5f) * a; Y += (noise(s + 5, x * 5.2f, y * 5.4f) - .5f) * a; }
        if (fine < .02f) { a = .012f + .035f * worn; X += (noise(s + 6, x * 21, y * 22) - .5f) * a; Y += (noise(s + 7, x * 22, y * 21) - .5f) * a; }
    }
    int id;
    float sd = edge_of(w, X, Y, &id), soft = fine > .05f ? fine : .05f, k = clamp01(.5f + sd / soft);
    float deep = 1.55f + .75f * h01(hash3(s + 8, id, 1));
    if (w->body == BODY_SQUARES) deep = 1.3f + 1.2f * h01(hash3(s + 8, id, 1));
    if (k > 0) {                                 /* the canyon */
        float f = -deep, along = w->rows == 1 ? Y : Y + X * .5f;
        if (fine < .2f) {
            /* the code again, along the floor. Each canyon starts it somewhere else */
            int t = ifl(along * 5.2f) + (int)(hash3(s + 9, id, 0) % 997);
            t %= w->tiny_n; if (t < 0) t += w->tiny_n;
            if (w->tiny[t] && sd > .10f) f += .13f;
            /* and little towers */
            float cs = .74f;
            int i = ifl(X / cs), j = ifl(Y / cs);
            uint32_t q = hash3(s + 10, i, j);
            if ((q & 255) < 118) {
                float cx = (i + .3f + .4f * h01(q * 31)) * cs, cy = (j + .3f + .4f * h01(q * 57)) * cs, r = .07f + .15f * h01(q * 91), dx = fabsf(X - cx), dy = fabsf(Y - cy);
                float in = q & 256 ? r - sqrtf(dx * dx + dy * dy) : r - (dx > dy ? dx : dy);
                int own; float room = edge_of(w, cx, cy, &own);
                if (in > 0 && room > r + .03f) {
                    float tall = deep * (.22f + .85f * h01(q * 133) * h01(q * 77));
                    int steps = 1 + (q >> 9 & 3);        /* some have shoulders */
                    float st = 1 - .28f * (steps > 1 ? 1 - ifl(in / r * steps) / (float)(steps - 1) : 0);
                    f = -deep + tall * st;
                    if (fine < .03f && in > r * .3f && (q & 1024)) f -= .12f * (in > r * .55f);          /* hollow */
                }
            }
        }
        if (fine < .06f) {                       /* rubble */
            int i = ifl(X * 9), j = ifl(Y * 9);
            uint32_t q = hash3(s + 11, i, j);
            if ((q & 255) < 70 + 90 * worn) { float dx = fabsf(X * 9 - i - .5f), dy = fabsf(Y * 9 - j - .5f), r = .12f + .3f * h01(q * 71); if ((dx > dy ? dx : dy) < r) f += .02f + .11f * h01(q * 13); }
        }
        h = f * k;
    }
    if (k < 1) {                                 /* the plain */
        float p = 0;
        if (fine < .2f) {
            float cs = 2.1f;
            int i = ifl(x / cs), j = ifl(y / cs);
            uint32_t q = hash3(s + 12, i, j);
            if ((q & 255) < 74) {                /* a hole */
                float cx = (i + .25f + .5f * h01(q * 31)) * cs, cy = (j + .25f + .5f * h01(q * 57)) * cs, r = .06f + .30f * h01(q * 91) * h01(q * 19), d = r - hypotf(x - cx, y - cy);
                int own; float room = -edge_of(w, cx, cy, &own);
                if (d > 0 && room > r + .02f) { float e = clamp01(d / (fine > .03f ? fine : .03f)); p -= e * (.35f + 1.3f * h01(q * 133)); if (q & 512 && d > r * .45f) p -= .35f; }
            }
        }
        if (fine < .1f) {                        /* cracks: where two slow waves are level */
            float c = noise(s + 13, x * .62f, y * .62f) * .7f + noise(s + 14, x * 2.3f, y * 2.3f) * .3f, d = fabsf(c - .5f), wide = .006f + .012f * worn;
            if (d < wide) p -= (.18f + .4f * worn) * clamp01((wide - d) / (wide * .5f));
        }
        if (fine < .03f) {                       /* flakes */
            int i = ifl(x * 7), j = ifl(y * 7);
            uint32_t q = hash3(s + 15, i, j);
            if ((q & 255) < 26 + 90 * worn) { float dx = fabsf(x * 7 - i - .5f), dy = fabsf(y * 7 - j - .5f), r = .1f + .36f * h01(q * 71); if ((q & 256 ? hypotf(dx, dy) : dx > dy ? dx : dy) < r) p += (h01(q * 13) - .35f) * .07f; }
        }
        float off = fabsf(x) - w->w / 2, off2 = fabsf(y) - w->h / 2;      /* away from the code the plain is smooth */
        if (off2 > off) off = off2;
        if (off > 1) p *= off > 4 ? 0 : (4 - off) / 3;
        h += p * (1 - k);
    }
    if (fine < .012f) {                          /* the very grain of it */
        int i = ifl(x * 46), j = ifl(y * 46);
        uint32_t q = hash3(s + 16, i, j);
        if ((q & 255) < 80) h += .012f * h01(q * 5);
    }
    return h;
}

int world_life(const World *w, float x, float y, float wide, float reach, Spot *o, int max)
{
    int n = 0; float lv = log2f(wide);
    if (w->empty) return 0;
    float f = lv - floorf(lv);
    for (int turn = 0; turn < 2; turn++) {       /* the clearest first, in case there are more than fit */
        int q = turn ^ (f > .5f), L = (int)floorf(lv) + q; float cell = powf(2, L) * .32f, k = q ? f : 1 - f;
        k = clamp01(k * 1.8f);
        if (k < .04f) continue;
        for (int j = ifl((y - reach) / cell); j <= ifl((y + reach) / cell); j++) for (int i = ifl((x - reach) / cell); i <= ifl((x + reach) / cell); i++) {
            uint32_t h = hash3(w->seed + 900 + (uint32_t)(L + 40), i, j);
            if ((h & 255) > 72 || n >= max) continue;
            Spot s = { (i + .15f + .7f * h01(h * 31)) * cell, (j + .15f + .7f * h01(h * 57)) * cell, k, (int)((h >> 9) % LIFES), h };
            if (fabsf(s.x) > w->w / 2 || fabsf(s.y) > w->h / 2) continue;
            o[n++] = s;
        }
    }
    return n;
}

/* ---------- the ground, square by square ---------- */

#define POOL 1500
#define DIR 32                                   /* squares kept in sight of each other, each way */
static Block *pool;
static Block *dir[LEVELS][DIR * DIR];
static struct { int level, bu, bv; } want[4096];
static volatile int nwant;
static volatile uint32_t asked[LEVELS][DIR * DIR];
static uint32_t frame = 1;
static const World *here;

void ground_start(void) { pool = calloc(POOL, sizeof(Block)); }
void ground_new(const World *w)
{
    here = w; nwant = 0;
    memset(dir, 0, sizeof(dir)); memset((void *)asked, 0, sizeof(asked));
    for (int i = 0; i < POOL; i++) pool[i].ready = 0, pool[i].used = 0;
}
void ground_frame(void) { frame++; nwant = 0; }

Block *ground_get(int L, int bu, int bv)         /* from any thread while drawing: nothing is made then */
{
    int at = (bv & (DIR - 1)) * DIR + (bu & (DIR - 1));
    Block *b = dir[L][at];
    if (b && b->ready && b->bu == bu && b->bv == bv && b->level == L) { b->used = frame; return b; }
    uint32_t key = frame ^ (uint32_t)bu * 73856093u ^ (uint32_t)bv * 19349663u;
    if (asked[L][at] != key) {
        asked[L][at] = key;
        int n = __sync_fetch_and_add(&nwant, 1);
        if (n < 4096) { want[n].level = L; want[n].bu = bu; want[n].bv = bv; }
    }
    return NULL;
}

/* small print on the paper: scraps of the code itself, black, and in the scraps smaller ones. Only colour: the ground stays as it is */
static float print_at(const World *w, float x, float y, float g)
{
    float dark = 0;
    if (fabsf(x) > w->w / 2 || fabsf(y) > w->h / 2) return 0;
    static const struct { float cell, fine, bars; } P[3] = { { 5.2f, .07f, 6.5f }, { .92f, .022f, 38 }, { .17f, .005f, 210 } };
    for (int k = 0; k < 3 && g < P[k].fine; k++) {
        float cs = P[k].cell;
        int i = ifl(x / cs), j = ifl(y / cs);
        uint32_t q = hash3(w->seed + 700 + (uint32_t)k, i, j);
        if ((q & 255) > 84) continue;
        float u = x / cs - i, v = y / cs - j, a = .06f + .3f * h01(q * 31), b = a + .22f + .4f * h01(q * 57), c = .1f + .4f * h01(q * 91), d = c + .10f + .26f * h01(q * 13);
        if (q & 256) { float t = u; u = v; v = t; }
        if (u < a || u > b || v < c || v > d) continue;
        int n = ifl((q & 256 ? y : x) * P[k].bars) + (int)(q >> 9 & 1023);
        n %= w->tiny_n; if (n < 0) n += w->tiny_n;
        float worn = noise(w->seed + 720, x * 9 / cs, y * 9 / cs);
        if (w->tiny[n] && worn > .27f) { float e = 176 * clamp01((worn - .27f) * 9); if (e > dark) dark = e; }
    }
    return dark;
}

static void build(Block *b)
{
    float g = GRAIN0 / (1 << b->level), x0 = b->bu * BS * g, y0 = b->bv * BS * g;
    enum { P = 3, N = BS + 2 * P };
    float h[N][N];
    const World *w = here;
    float mx = w->w / 2 + 14, my = w->h / 2 + 14;
    if (w->empty || x0 > mx || x0 + BS * g < -mx || y0 > my || y0 + BS * g < -my) { for (int i = 0; i < BS * BS; i++) b->d[i] = (Dot){ 0, 234, 234 }; return; }
    for (int j = 0; j < N; j++) for (int i = 0; i < N; i++) h[j][i] = world_height(w, x0 + (i - P + .5f) * g, y0 + (j - P + .5f) * g, g);
    const Look *look = mood_look(w->mood);
    /* colour only: two curves of the depth, looked up, and the shadow taken at every other dot (it's soft anyway) */
    static float P6[513], P7[513]; static volatile int curves;
    if (!curves) { for (int i = 0; i <= 512; i++) { P6[i] = powf(i / 512.f, .6f); P7[i] = powf(i / 512.f, .7f); } __sync_synchronize(); curves = 1; }
    float shadow = 0; int had = 0;
    for (int j = 0; j < BS; j++) for (int i = 0; i < BS; i++) {
        const float *c = &h[j + P][i + P];
        float z = *c, dx = c[1] - c[-1], dy = c[N] - c[-N];
        /* the light comes from where the mood has it; steep is steep, however close you are */
        float s = -(dx * look->lx + dy * look->ly) * look->relief / (fabsf(dx) + fabsf(dy) + 2.2f * g);
        /* corners are darker, rims lighter */
        float open = (c[3] + c[-3] + c[3 * N] + c[-3 * N] + c[2 * N + 2] + c[2 * N - 2] + c[-2 * N + 2] + c[-2 * N - 2]) * .125f - z;
        float cav = open / (.10f + 3 * g);
        cav = cav > 1 ? 1 : cav < -.6f ? -.6f : cav;
        /* the canyon walls throw a soft shadow */
        float sh = 0, x = x0 + (i + .5f) * g, y = y0 + (j + .5f) * g;
        if (!(i & 1)) had = 0;
        if (z < -.25f && had) sh = shadow;
        else if (z < -.25f) {
            int own;
            float e1 = edge_of(w, x - .35f, y - .2f, &own), e2 = edge_of(w, x - .8f, y - .4f, &own);
            sh = (e1 < 0 ? .6f : 0) + (e2 < 0 ? .4f : 0);
            if (e1 >= 0 && e1 < .25f) sh += (1 - e1 / .25f) * .3f;
            shadow = sh; had = 1;
        }
        float low = z < 0 ? -z / 2.4f : 0;
        if (low > 1) low = 1;
        /* the plain is paper, the canyons are ink. What stands up out of the ink is paper again */
        float ink = P6[(int)(low * 512 + .5f)], v = 234 - 206 * ink - 26 * sh * low + (58 - 8 * ink) * s * (.45f + .55f * (1 - ink * .4f)) - (30 - 12 * ink) * cav + (z > .05f ? 6 : 0);
        float X = x0 + (i + .5f) * g, Y = y0 + (j + .5f) * g;
        if (z > -.12f) v -= print_at(w, X, Y, g) * .8f;
        if (z > -.12f) v += mood_mark(w->mood, w->seed, X, Y, g);      /* only on the paper */
        v = v < 0 ? 0 : v > 255 ? 255 : v;
        Dot *d = &b->d[j * BS + i];
        float zz = z * 1024;
        d->h = (int16_t)(zz < -32000 ? -32000 : zz > 32000 ? 32000 : zz);
        d->shade = (uint8_t)v;
        float wl = 168 - 128 * P7[(int)(low * 512 + .5f)] - 14 * sh;
        d->wall = (uint8_t)(wl < 0 ? 0 : wl);
    }
}
static Block *todo[256];
static void build_one(int i, void *a) { (void)a; build(todo[i]); }

int ground_work(double until, int must)
{
    int n = nwant > 4096 ? 4096 : nwant, done = 0;
    if (!n) return 0;
    static int order[4096];
    int k = 0, scan = 0;
    for (int L = 0; L < LEVELS; L++) for (int i = 0; i < n; i++) if (want[i].level == L) order[k++] = i;
    while (done < k && (done < must || now_s() < until)) {
        int m = 0, most = par_cores > 1 ? par_cores * 2 : 2;
        while (m < most && done + m < k) {
            int i = order[done + m], L = want[i].level, at = (want[i].bv & (DIR - 1)) * DIR + (want[i].bu & (DIR - 1));
            Block *b = NULL;                     /* one nobody has looked at for a while */
            for (int tries = 0; tries < POOL; tries++) { Block *c = &pool[scan++ % POOL]; if (!c->used || frame - c->used > 1 + (unsigned)(POOL - tries) / 30) { b = c; break; } }
            if (!b) return k - done;
            if (b->ready) { int o = (b->bv & (DIR - 1)) * DIR + (b->bu & (DIR - 1)); if (dir[b->level][o] == b) dir[b->level][o] = NULL; }
            Block *was = dir[L][at];
            if (was && was != b) { was->ready = 0; was->used = 0; }
            b->level = L; b->bu = want[i].bu; b->bv = want[i].bv; b->used = frame; b->ready = 0;
            dir[L][at] = b;
            todo[m++] = b;
        }
        par(m, build_one, NULL);
        for (int i = 0; i < m; i++) todo[i]->ready = 1;
        done += m;
    }
    return k - done;
}
