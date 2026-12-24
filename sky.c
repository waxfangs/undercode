/* UNDERCODE - see sky.h */
#include <math.h>
#include <stdlib.h>
#include <string.h>
#include "moods.h"
#include "sky.h"
#define TAU 6.2831853f
static Sky *K;
static void dot(int x, int y, float v, float a) { if (y < 0 || y >= SKY_H) return; uint8_t *p = &K->s[y][x & (SKY_W - 1)]; float o = *p + (v - *p) * (a > 1 ? 1 : a < 0 ? 0 : a); *p = (uint8_t)(o < 0 ? 0 : o > 255 ? 255 : o); }
/* a moon, lit from one side. cut: in how many slices, pushed apart */
static void moon(Rnd *r, float cx, float cy, float R, float lit, float dark, float a, int cut)
{
    cy = 30 + (cy - 14) * 1.42f; R *= 1.25f;
    float push[9]; for (int i = 0; i < 9; i++) push[i] = cut ? ru(r, -.45f, .45f) * R : 0;
    for (int y = (int)(-R - 1); y <= R + 1; y++) for (int x = (int)(-R * 1.6f); x <= R * 1.6f; x++) {
        float X = x + (cut ? push[(int)((y + R + 1) / (2 * R + 3) * cut) % 9] : 0), d = R - hypotf(X, (float)y); if (d < -1) continue;
        float n = X / R, m = y / R, light = .55f - n * .6f - m * .45f, crater = .5f + .5f * sinf(X * .11f + 2 * sinf(y * .07f)) * sinf(y * .13f + 1.7f * sinf(X * .05f)); light = light < 0 ? 0 : light > 1 ? 1 : light;
        dot((int)(cx + x), (int)(cy + y), dark + (lit - dark) * light * (.82f + .18f * crater), a * (d + 1));
    }
}
/* what each kind of world has up there, over whatever the law put there */
static void of_mood(Sky *k, int mood, uint32_t seed)
{
    Rnd r; rnd_seed(&r, seed, 9090);
    float ink = k->haze > 128 ? 12 : 250;
    switch (mood) {
    case M_CRYSTAL: for (int i = 0; i < 70; i++) { float x = rf(&r) * SKY_W, y = 30 + rf(&r) * 150, L = ru(&r, 12, 70), sl = i & 1 ? .5f : -.5f; for (float q = 0; q < L; q += .7f) { float e = sinf(3.14159f * q / L); for (int t = -2; t <= 2; t++) dot((int)(x + q * sl) + t, (int)(y - q), ink, .75f * e * (1 - abs(t) / 3.f)); } } break;
    case M_ABYSS: for (int i = 0; i < 260; i++) { float x = rf(&r) * SKY_W, y = rf(&r) * SKY_H, R = powf(rf(&r), 3) * 9 + 1; for (float a = 0; a < TAU; a += .8f / (R + 1)) dot((int)(x + cosf(a) * R), (int)(y + sinf(a) * R), 205, .55f); } break;      /* bubbles going up */
    case M_WORKS: for (int x0 = ri(&r, 0, 90); x0 < SKY_W; x0 += ri(&r, 70, 190)) { int h = ri(&r, 30, 130), wdt = ri(&r, 3, 9); for (int y = SKY_H - h; y < SKY_H; y++) for (int q = 0; q < wdt; q++) dot(x0 + q, y, ink, .7f); for (int q = -26; q < 26 + wdt; q++) dot(x0 + q, SKY_H - h + (q & 1), ink, .7f); dot(x0, SKY_H - h - 6, 255, 1); dot(x0 + 1, SKY_H - h - 6, 255, 1); for (int q = 0; q < 120; q++) dot(x0 + q, SKY_H - h + (int)(14 * sinf(q * 3.14159f / 120)), ink, .45f); } break;      /* masts and wires */
    case M_HIVE: for (int c = 0; c < 11; c++) { float cx = rf(&r) * SKY_W, cy = 30 + rf(&r) * 130, R = ru(&r, 16, 70); for (int i = 0; i < R * 6; i++) { float a = rf(&r) * TAU, d = powf(rf(&r), .8f) * R; int x = (int)(cx + cosf(a) * d * 1.6f), y = (int)(cy + sinf(a) * d * .7f); dot(x, y, ink, .9f); dot(x + 1, y, ink, .7f); if (i & 1) dot(x, y + 1, ink, .6f); } } break;      /* swarms */
    case M_CHAPEL: for (int x0 = 0; x0 < SKY_W; x0 += 256) for (int ring = 0; ring < 2; ring++) { float R = 120 - ring * 26; for (float a = 0; a < 3.14159f; a += .004f) for (int t = 0; t < 5; t++) dot((int)(x0 + cosf(a) * (R + t)), (int)(150 - sinf(a) * (R + t) * 1.15f), 215, ring ? .22f : .4f); for (int y = 150; y < SKY_H; y++) for (int t = 0; t < 5; t++) { dot(x0 + (int)R + t, y, 215, ring ? .22f : .4f); dot(x0 - (int)R - t, y, 215, ring ? .22f : .4f); } } break;      /* arches */
    case M_DESERT: for (int layer = 0; layer < 3; layer++) { float ph = rf(&r) * TAU; int f1 = ri(&r, 3, 7), f2 = ri(&r, 9, 17); for (int x = 0; x < SKY_W; x++) { float top = 118 + layer * 22 + 20 * sinf(x * TAU * f1 / SKY_W + ph) + 8 * sinf(x * TAU * f2 / SKY_W + ph * 2); for (int y = (int)top; y < SKY_H; y++) dot(x, y, 150 - layer * 38, y - top < 2 ? .9f : .5f); } } break;      /* dunes, far off */
    case M_STATIC: for (int i = 0; i < 520; i++) { int x = ri(&r, 0, SKY_W), y = ri(&r, 0, SKY_H), L = ri(&r, 3, 46), h = 1 + (ri(&r, 0, 9) == 0 ? ri(&r, 2, 7) : 0); float v = rf(&r) < .5f ? 8 : 245; for (int q = 0; q < L; q++) for (int e = 0; e < h; e++) dot(x + q, y + e, v, .55f); } break;
    case M_GARDEN: for (int i = 0; i < 70; i++) { int x = ri(&r, 0, SKY_W), L = ri(&r, 14, 120); float R = ru(&r, 2, 8); for (int y = 0; y < L; y++) dot(x + (int)(5 * sinf(y * .05f + i)), y, ink, .5f); float ex = x + 5 * sinf(L * .05f + i); for (int b = (int)-R; b <= R; b++) for (int a = (int)-R; a <= R; a++) { float d = R - hypotf((float)a, (float)b); if (d > -1) dot((int)ex + a, L + b, ink, d > 1.5f ? .25f : .85f); } } break;      /* things that hang */
    case M_FROZEN: for (int c = 0; c < 3; c++) { float ph = rf(&r) * TAU, base = 40 + c * 30.f; int f1 = ri(&r, 2, 6); for (int x = 0; x < SKY_W; x++) { float y0 = base + 22 * sinf(x * TAU * f1 / SKY_W + ph), fall = 26 + 22 * sinf(x * TAU * 41 / SKY_W + ph * 3) * sinf(x * TAU * 17 / SKY_W); for (int q = 0; q < (int)fall + 8; q++) dot(x, (int)y0 - q, ink, (.5f - q * .007f) * (x % 7 < 4 ? 1 : .55f)); } } break;      /* curtains */
    case M_FURNACE: for (int c = 0; c < 14; c++) { float x = rf(&r) * SKY_W, y = SKY_H, R = ru(&r, 7, 16), lean = ru(&r, -1.6f, 1.6f); int puffs = ri(&r, 6, 13); for (int i = 0; i < puffs; i++) { for (int b = (int)-R; b <= R; b++) for (int a = (int)-R; a <= R; a++) { float d = 1 - hypotf((float)a, (float)b) / R; if (d > 0) dot((int)x + a, (int)y + b, 150 - i * 9, d * .6f); } x += lean * R * .6f + ru(&r, -6, 6); y -= R * .8f; R *= 1.09f; } } break;      /* smoke */
    case M_DREAM: for (int c = 0; c < 6; c++) { float cx = rf(&r) * SKY_W, cy = 30 + rf(&r) * 110, turn = c & 1 ? 1 : -1; for (float a = 0; a < 26; a += .006f) { float d = a * 3.1f; dot((int)(cx + cosf(a * turn) * d), (int)(cy + sinf(a * turn) * d * .55f), ink, .55f * (1 - a / 26)); dot((int)(cx + cosf(a * turn) * d) + 1, (int)(cy + sinf(a * turn) * d * .55f), ink, .3f * (1 - a / 26)); } } break;
    case M_GONG: for (int c = 0; c < 3; c++) { float cx = (c + rf(&r) * .4f) * SKY_W / 3, cy = 70 + rf(&r) * 40, R = ru(&r, 55, 92); for (int ring = 1; ring <= 6; ring++) { float q = R * ring / 6; for (float a = 0; a < TAU; a += .6f / q) for (int t = 0; t < (ring == 6 ? 4 : 2); t++) dot((int)(cx + cosf(a) * (q + t)), (int)(cy + sinf(a) * (q + t)), ink, ring == 6 ? .75f : .4f); } } break;      /* great discs */
    }
}

void sky_paint(Sky *k, const Planet *p, uint32_t seed)
{
    /*                               clear heavy thin water back mirror frozen broken rust magnet bent shadow tide canon flicker fold mouth stairs */
    static const uint8_t HAZE[LAWS] = { 74, 40, 226, 120, 208, 66, 232, 74, 150, 58, 92, 84, 110, 74, 34, 128, 90, 80 }, TOP[LAWS] = { 12, 4, 246, 40, 240, 10, 246, 12, 60, 6, 24, 14, 20, 12, 4, 10, 16, 14 };
    static const uint8_t STARS[LAWS] = { 255, 60, 26, 0, 90, 160, 0, 200, 40, 120, 60, 90, 60, 160, 255, 90, 40, 90 };
    Rnd r; rnd_seed(&r, seed, 2024); K = k; int L = p->law; float A = p->law_a, B = p->law_b;
    k->mood = p->mood;
    const Look *look = mood_look(p->mood);
    k->haze = HAZE[L]; k->top = TOP[L];
    if (look->haze >= 0) { k->haze = (uint8_t)((HAZE[L] + 3 * look->haze) / 4); k->top = (uint8_t)((TOP[L] + (look->haze > 190 ? 226 : look->haze < 50 ? 4 : TOP[L])) / 2); } k->mirror = 0; k->sway = 0; k->mist = L == L_WATER || L == L_FROZEN ? 1 : 0;
    int pale = k->top > 128; float ink = pale ? 20 : 255;
    for (int y = 0; y < SKY_H; y++) { float t = (float)(SKY_H - 1 - y) / 135; t = t > 1 ? 1 : t; t = t * (2 - t); float v = k->haze + (k->top - k->haze) * t; for (int x = 0; x < SKY_W; x++) k->s[y][x] = (uint8_t)(v + rf(&r)); }     /* the crumbs of a grey keep it from making bands */
    for (int i = 0; i < STARS[L]; i++) { int x = ri(&r, 0, SKY_W), y = (int)(powf(rf(&r), 1.2f) * 180); float b = powf(rf(&r), 2) * .8f + .2f; b *= 1 - y / 200.f; if (L == L_BACK || L == L_FLICKER) { int n = L == L_BACK ? 9 : 2; for (int q = 0; q < n; q++) dot(x + q, y, ink, b * (1 - (float)q / n)); } else { dot(x, y, ink, b); if (b > .75f) { dot(x + 1, y, ink, b * .5f); dot(x - 1, y, ink, b * .5f); dot(x, y + 1, ink, b * .5f); dot(x, y - 1, ink, b * .5f); } } }
    for (int two = 0; two < 2; two++) {
        int l = two ? p->law2 : L; if (l < 0) break;
        float cx = rf(&r) * SKY_W, small = two ? .6f : 1;
        switch (l) {
        case L_CLEAR: moon(&r, cx, 58, 22 + 12 * A, 250, 60, 1, 0); break;
        case L_HEAVY: moon(&r, cx, 250, 225 + 12 * A, 236, 26, 1, 0); break;                                      /* it fills half the sky, and it's too close */
        case L_THIN: moon(&r, cx, 48, 7, pale ? 30 : 250, pale ? 120 : 90, 1, 0); moon(&r, cx + 60, 34, 3, pale ? 30 : 250, 90, 1, 0); break;
        case L_WATER: k->sway = two ? .6f : 1; for (int y = 0; y < SKY_H; y++) for (int x = 0; x < SKY_W; x++) { float q = sinf(x * TAU * 9 / SKY_W + 2.2f * sinf(y * .07f)) + sinf(x * TAU * 14 / SKY_W - y * .08f + 1.7f * sinf(x * TAU * 5 / SKY_W)); q = 1 - fabsf(q) * 1.6f; if (q > 0) dot(x, y, 235, q * q * .5f * small * (1 - y / 215.f)); } break;
        case L_BACK: moon(&r, cx, 62, 38 * small, pale ? 6 : 0, pale ? 30 : 8, 1, 0); for (int i = 0; i < 1400; i++) { float a = i * TAU / 1400; for (int q = 0; q < 9; q++) dot((int)(cx + cosf(a) * (52 * small + q)), (int)(98 + sinf(a) * (52 * small + q)), pale ? 255 : 230, .22f * (1 - q / 9.f)); } break;      /* a black sun */
        case L_MIRROR: k->mirror = two ? .35f : .72f; break;
        case L_FROZEN: for (int i = 0; i < 26 * small; i++) { float x = rf(&r) * SKY_W, y = 20 + rf(&r) * 140, R = ru(&r, 8, 40); for (int arm = 0; arm < 3; arm++) { float a = arm * TAU / 6 + i, c = cosf(a), s = sinf(a); for (float q = -R; q < R; q += .6f) { dot((int)(x + q * c), (int)(y + q * s), pale ? 120 : 220, .5f * (1 - fabsf(q) / R)); if ((int)(fabsf(q) / 6) % 2) for (int e = -1; e < 2; e += 2) dot((int)(x + q * c + 2 * e * s), (int)(y + q * s - 2 * e * c), pale ? 140 : 220, .3f * (1 - fabsf(q) / R)); } } } break;
        case L_BROKEN: moon(&r, cx, 62, 44 * small, 246, 40, 1, 7); if (!two) for (int i = 0; i < 9; i++) { int y = ri(&r, 20, 165), h = ri(&r, 2, 14), by = ri(&r, 60, 900); uint8_t line[SKY_W]; for (int q = y; q < y + h; q++) { memcpy(line, k->s[q], SKY_W); for (int x = 0; x < SKY_W; x++) k->s[q][x] = line[(x + by) & (SKY_W - 1)]; } } break;
        case L_RUST: for (int y = 0; y < SKY_H; y++) for (int x = 0; x < SKY_W; x++) if (rf(&r) < .5f * small) dot(x, y, rf(&r) * 255, .16f * small); moon(&r, cx, 72, 30 * small, 170, 90, .8f, 0); break;
        case L_MAGNET: for (int i = 1; i < 12; i++) { float R = i * 14.f; for (float a = 0; a < TAU / 2; a += .0025f) { float X = cx + cosf(a) * R * 2.7f, Y = 189 - sinf(a) * R; dot((int)X, (int)Y, 240, .5f * small * (1 - i / 14.f)); } } break;
        case L_BENT: for (int i = 0; i < 9; i++) { float y0 = 38 + i * 15.f, ph = rf(&r) * TAU; for (int x = 0; x < SKY_W; x++) { float y = y0 + 15 * sinf(x * TAU * 3 / SKY_W + ph * .3f) * sinf(x * TAU * 7 / SKY_W + i * .35f); for (int q = -3; q <= 3; q++) dot(x, (int)y + q, 225,   .34f * small * (1 - abs(q) / 4.f)); } } break;
        case L_SHADOW: moon(&r, cx, 54, 34 * small, 250, 70, 1, 0); moon(&r, cx + 98 * small, 72, 34 * small, 70, 26, .75f, 0); break;
        case L_TIDE: moon(&r, cx, 48, 40 * small, 238, 50, 1, 0); for (int y = 146; y < SKY_H; y++) if ((y / 4) % 2) for (int q = -120; q < 120; q++) dot((int)cx + q + (int)(9 * sinf(y * .6f)), y, 225, .30f * small * (1 - abs(q) / 120.f)); break;
        case L_CANON: for (int i = 0; i < 5; i++) moon(&r, cx + i * 125 * small, 74 - i * 11, (34 - i * 6) * small, 246, 50, powf(.75f, i), 0); break;
        case L_FLICKER: for (int i = 0; i < 46 * small; i++) { int x = ri(&r, 0, SKY_W), y = ri(&r, 20, 170), w = ri(&r, 2, 60); for (int q = 0; q < w; q++) for (int e = 0; e < 2; e++) dot(x + q, y + e, 235, .55f); } break;
        case L_FOLD: for (int i = 0; i < 16; i++) { float a = rf(&r) * SKY_W, w = ru(&r, 60, 210), sl = ru(&r, -1.6f, 1.6f); float v = i & 1 ? 235 : 10; for (int y = 0; y < SKY_H; y++) for (int q = 0; q < w; q++) dot((int)(a + q + y * sl), y, v, .20f * small * (1 - q / w)); } break;
        case L_MOUTH: for (int i = 0; i < 1500; i++) { float a = i * TAU / 1500, s = sinf(a); for (int q = 0; q < 26; q++) { float t = q / 26.f; dot((int)(cx + cosf(a) * 260 * small * (1 - t * .25f)), (int)(98 + s * fabsf(s) * 60 * small * (1 - t)), 236 - 190 * t, .5f); } } break;                       /* a slit in the sky */
        case L_STAIRS: for (int y = 0; y < SKY_H - 12; y++) { int step = y / 20; float v = k->haze + (k->top - k->haze) * (1 - step / 9.f); v += (step & 1) ? 26 : 0; for (int x = 0; x < SKY_W; x++) dot(x, y, v, two ? .3f : .8f); } if (!two) moon(&r, cx, 50, 24, 246, 60, 1, 0); break;
        }
    }
    of_mood(k, p->mood, seed);
    (void)B;
}
