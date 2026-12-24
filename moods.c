/* UNDERCODE - see moods.h. Only colour: the ground's heights never change, or the way back to a place would be lost */
#include <math.h>
#include "moods.h"

static inline uint32_t hash(uint32_t s, int x, int y)
{
    uint32_t h = s ^ (uint32_t)x * 0x9e3779b1u ^ (uint32_t)y * 0x85ebca77u;
    h ^= h >> 15; h *= 0x2c1b3c6du; h ^= h >> 12; h *= 0x297a2d39u; h ^= h >> 15;
    return h;
}
static inline int ifl(float x) { int i = (int)x; return i - (x < i); }
static inline float frc(float x) { return x - ifl(x); }
static inline float u01(uint32_t h) { return (h >> 8) * (1.f / 16777216.f); }
static inline float noise(uint32_t s, float x, float y)
{
    int i = ifl(x), j = ifl(y); float u = x - i, v = y - j; u = u * u * (3 - 2 * u); v = v * v * (3 - 2 * v);
    float a = u01(hash(s, i, j)), b = u01(hash(s, i + 1, j)), c = u01(hash(s, i, j + 1)), d = u01(hash(s, i + 1, j + 1));
    return a + (b - a) * u + (c - a) * v + (a - b - c + d) * u * v;
}

int mood_of(uint32_t seed) { return (int)(hash(seed, 12, 34) % MOODS); }

const Look *mood_look(int m)
{
    static const Look L[MOODS] = {
        /*                lx     ly   relief black white gamma thick haze */
        { "crystal",   -.72f, .55f,  1.25f,  46, 255, .72f, 2.6f, 214 },
        { "abyss",      .20f, .88f,  .70f,    0, 176, 1.55f, 1.5f,  20 },
        { "works",      .90f, .05f,  1.35f,  14, 232, 1.10f, 2.4f, 112 },
        { "hive",       .62f, .66f,  1.05f,  20, 246, 1.00f, 1.9f, 150 },
        { "chapel",     .05f, .92f,  1.15f,   6, 238, 1.30f, 2.2f,  52 },
        { "desert",     .93f, .30f,  .80f,   70, 255, .66f, 2.6f, 236 },
        { "static",    -.60f, -.6f,  1.40f,   0, 224, .95f, 2.0f,  84 },
        { "garden",     .72f, .55f,  .95f,   26, 250, .86f, 2.3f, 176 },
        { "glacier",   -.90f, .25f,  .65f,   92, 255, .80f, 1.7f, 224 },
        { "furnace",    .15f, -.9f,  1.45f,   0, 214, 1.75f, 1.8f,  36 },
        { "dream",     -.35f, .80f,  .55f,   34, 230, 1.00f, 1.6f, 128 },
        { "gong",       .80f, .45f,  1.20f,   4, 222, 1.20f, 2.4f,  70 },
    };
    return &L[(unsigned)m % MOODS];
}

/* a line of this half width, at distance d: 1 on it, soft at its sides. Too thin for this dot: fainter, not broken */
static inline float line(float d, float w, float g) { float soft = g > w * .5f ? g : w * .5f, k = (w + soft - fabsf(d)) / (2 * soft); k = k < 0 ? 0 : k > 1 ? 1 : k; return g > w ? k * w / g * 1.4f : k; }

float mood_mark(int mood, uint32_t s, float x, float y, float g)
{
    if (g > .2f) return 0;
    float v = 0;
    switch (mood) {
    case M_CRYSTAL: {                            /* needles of frost, lying three ways */
        int i = ifl(x / 1.3f), j = ifl(y / 1.3f); uint32_t q = hash(s + 40, i, j);
        static const float C[3] = { 1, .5f, -.5f }, S[3] = { 0, .866f, .866f };
        float u = x / 1.3f - i - .5f, w = y / 1.3f - j - .5f; int a = q % 3; float along = u * C[a] + w * S[a], off = w * C[a] - u * S[a];
        if (fabsf(along) < .46f) v = -110 * line(off, .018f, g) - 60 * line(fabsf(off) - .09f + fabsf(along) * .12f, .012f, g);
        break; }
    case M_ABYSS: {                              /* rings spreading where something fell */
        int i = ifl(x / 3.1f), j = ifl(y / 3.1f); uint32_t q = hash(s + 41, i, j);
        float u = x - (i + .25f + .5f * u01(q)) * 3.1f, w = y - (j + .25f + .5f * u01(q * 31)) * 3.1f, d = sqrtf(u * u + w * w);
        if (d < 1.5f) v = 74 * (1 - d / 1.5f) * line(frc(d * 3.2f) - .5f, .11f, g * 3.2f);
        v -= 18;
        break; }
    case M_WORKS: {                              /* plates, seams and rivets */
        float u = frc(x / 1.6f + (ifl(y / 1.6f) & 1) * .5f) * 1.6f, w = frc(y / 1.6f) * 1.6f;
        float seam = line(u - .8f, .022f, g), flat = line(w - .8f, .022f, g); v = -130 * (seam > flat ? seam : flat);
        float a = fabsf(u - .8f) - .12f, b = fabsf(w - .8f) - .12f; if (a * a + b * b < .0022f) v = -150;
        if (hash(s + 42, ifl(x / 1.6f), ifl(y / 1.6f)) % 5 == 0) v -= 60 * line(frc((x + y) * 4) - .5f, .2f, g * 4);
        break; }
    case M_HIVE: {                               /* cells */
        float Y = y / .52f, X = x / .6f + (ifl(Y) & 1) * .5f; int i = ifl(X), j = ifl(Y);
        float u = (X - i - .5f) * .6f, w = (Y - j - .5f) * .52f, d = fabsf(u) * .866f + fabsf(w) * .5f; if (fabsf(u) > d) d = fabsf(u);
        uint32_t q = hash(s + 43, i, j);
        v = -95 * line(d - .25f, .02f, g); if ((q & 7) == 0 && d < .2f) v = -140; if ((q & 7) == 1 && u * u + w * w < .006f) v = -110;
        break; }
    case M_CHAPEL: {                             /* ribs, and arches between them */
        float u = frc(x / 2.2f) - .5f, w = frc(y / 2.9f) - .5f, d = sqrtf(u * u * 4.84f + (w > 0 ? 0 : w * w * 8.41f));
        v = -105 * line(d - .72f, .028f, g) - 80 * line(d - .50f, .018f, g) - 70 * line(u * 2.2f, .02f, g);
        break; }
    case M_DESERT: {                             /* what the wind left */
        float bend = noise(s + 45, x * .35f, y * .35f) * 3.2f, t = frc(y * 2.6f + x * .5f + bend);
        v = (-74 * line(t - .5f, .07f, g * 2.6f) + 16) * (.3f + noise(s + 46, x * .8f, y * .2f));
        break; }
    case M_STATIC: {                             /* lines that don't get through */
        int row = ifl(y * 11); uint32_t q = hash(s + 47, row, 0); float t = frc(x * (.4f + 1.4f * u01(q)) + u01(q * 7));
        float on = line(frc(y * 11) - .5f, .24f, g * 11);
        v = -125 * on * (t < .18f + .4f * u01(q * 13));
        uint32_t b = hash(s + 48, ifl(x * 2.5f), ifl(y * 5)); if (b % 17 == 0) v = b & 32 ? -170 : 60;
        break; }
    case M_GARDEN: {                             /* spores, in rosettes */
        int i = ifl(x / .9f), j = ifl(y / .9f); uint32_t q = hash(s + 49, i, j);
        if ((q & 255) < 150) {
            float u = x / .9f - i - .3f - .4f * u01(q * 31), w = y / .9f - j - .3f - .4f * u01(q * 57), d = sqrtf(u * u + w * w) * .9f, R = .05f + .17f * u01(q * 91);
            v = -120 * line(d - R, .016f, g) - (d < R * .35f ? 110 : 0);
            if (d > R && d < R * 1.9f) { float a = u * u - w * w, b = 2 * u * w; if (a * b > 0) v -= 45; }
        }
        break; }
    case M_FROZEN: {                             /* crackle: where two cells meet */
        int i = ifl(x / .85f), j = ifl(y / .85f); float X = x / .85f, Y = y / .85f, a = 9, b = 9;
        for (int dj = -1; dj <= 1; dj++) for (int di = -1; di <= 1; di++) { uint32_t q = hash(s + 50, i + di, j + dj); float u = i + di + u01(q) - X, w = j + dj + u01(q * 31) - Y, d = u * u + w * w; if (d < a) { b = a; a = d; } else if (d < b) b = d; }
        v = -100 * line((sqrtf(b) - sqrtf(a)) * .42f, .014f, g) + (a < .09f ? 24 : 0);
        break; }
    case M_FURNACE: {                            /* veins that still glow, and ash */
        float n = noise(s + 51, x * 1.1f, y * 1.1f) * .72f + noise(s + 52, x * 3.7f, y * 3.7f) * .28f;
        v = 150 * line(n - .5f, .022f, g) - 46;
        uint32_t q = hash(s + 53, ifl(x * 14), ifl(y * 14)); if ((q & 31) == 0) v -= 70;
        break; }
    case M_DREAM: {                              /* lines of a map of somewhere else */
        float n = noise(s + 54, x * .42f, y * .42f) + .35f * noise(s + 55, x * 1.2f, y * 1.2f);
        v = -92 * line(frc(n * 9) - .5f, .09f, g * 5);
        break; }
    case M_GONG: {                               /* struck metal: great rings, and dents */
        float u = frc(x / 4.2f + .5f * (ifl(y / 4.2f) & 1)) * 4.2f - 2.1f, w = frc(y / 4.2f) * 4.2f - 2.1f, d = sqrtf(u * u + w * w);
        if (d < 1.95f) v = -100 * line(frc(d * 1.9f) - .5f, .06f, g * 1.9f) + (d < .26f ? 38 : 0);
        float a = frc(x * 3) - .5f, b = frc(y * 3) - .5f; if (a * a + b * b < .05f) v += d < 1.95f ? -16 : -42;
        break; }
    }
    return v;
}
