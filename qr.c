/* UNDERCODE - see qr.h. Bytes, error correction L, versions 1 to 21 */
#include <stdlib.h>
#include <string.h>
#include "qr.h"
#define VMAX 21
static const uint8_t ECCN[VMAX + 1] = { 0, 7, 10, 15, 20, 26, 18, 20, 24, 30, 18, 20, 24, 26, 30, 22, 24, 28, 30, 28, 28, 28 };
static const uint8_t BLOCKS[VMAX + 1] = { 0, 1, 1, 1, 1, 1, 2, 2, 2, 2, 4, 4, 4, 4, 4, 6, 6, 6, 6, 7, 8, 8 };

static int raw_bits(int v)
{
    int r = (16 * v + 128) * v + 64;
    if (v >= 2) { int a = v / 7 + 2; r -= (25 * a - 10) * a - 55; if (v >= 7) r -= 36; }
    return r;
}
static int data_words(int v) { return raw_bits(v) / 8 - ECCN[v] * BLOCKS[v]; }
static uint8_t mul(uint8_t a, uint8_t b) { int r = 0; for (int i = 7; i >= 0; i--) { r = (r << 1) ^ ((r >> 7) * 0x11d); if (b >> i & 1) r ^= a; } return (uint8_t)r; }
static void ecc(const uint8_t *d, int n, uint8_t *e, int en)
{
    uint8_t g[30] = { 0 }, root = 1;
    g[en - 1] = 1;
    for (int i = 0; i < en; i++) { for (int j = 0; j < en; j++) { g[j] = mul(g[j], root); if (j + 1 < en) g[j] ^= g[j + 1]; } root = mul(root, 2); }
    memset(e, 0, (size_t)en);
    for (int i = 0; i < n; i++) { uint8_t f = d[i] ^ e[0]; memmove(e, e + 1, (size_t)en - 1); e[en - 1] = 0; for (int j = 0; j < en; j++) e[j] ^= mul(g[j], f); }
}
static int masked(int k, int r, int c)
{
    switch (k) {
    case 0: return (r + c) % 2 == 0; case 1: return r % 2 == 0; case 2: return c % 3 == 0; case 3: return (r + c) % 3 == 0;
    case 4: return (r / 2 + c / 3) % 2 == 0; case 5: return r * c % 2 + r * c % 3 == 0; case 6: return (r * c % 2 + r * c % 3) % 2 == 0;
    default: return ((r + c) % 2 + r * c % 3) % 2 == 0;
    }
}
int qr_make(const char *text, int n, uint8_t *m)
{
    static uint8_t cw[1200], out[1200], fixed[QR_SIDE * QR_SIDE];
    int v = 1;
    while (v <= VMAX && 4 + (v < 10 ? 8 : 16) + n * 8 > data_words(v) * 8) v++;
    if (v > VMAX || n < 1) return 0;
    int S = v * 4 + 17, D = data_words(v), at = 0;
    memset(cw, 0, sizeof(cw)); memset(fixed, 0, sizeof(fixed)); memset(m, 0, QR_SIDE * QR_SIDE);
#define PUT(val, bits) for (int b = (bits) - 1; b >= 0; b--, at++) cw[at >> 3] |= (uint8_t)(((val) >> b & 1) << (7 - (at & 7)))
    PUT(4, 4); PUT(n, v < 10 ? 8 : 16);
    for (int i = 0; i < n; i++) PUT((uint8_t)text[i], 8);
    at += D * 8 - at < 4 ? D * 8 - at : 4;
    at = (at + 7) & ~7;
    for (int i = at / 8, k = 0; i < D; i++, k++) cw[i] = k & 1 ? 0x11 : 0xec;
    /* in blocks, woven together */
    int B = BLOCKS[v], E = ECCN[v], all = raw_bits(v) / 8, shorts = B - all % B, sl = all / B - E, k = 0, o = 0;
    uint8_t e[25][30]; const uint8_t *start[25]; int len[25];
    for (int b = 0; b < B; b++) { len[b] = sl + (b >= shorts); start[b] = cw + k; ecc(start[b], len[b], e[b], E); k += len[b]; }
    for (int i = 0; i <= sl; i++) for (int b = 0; b < B; b++) if (i < len[b]) out[o++] = start[b][i];
    for (int i = 0; i < E; i++) for (int b = 0; b < B; b++) out[o++] = e[b][i];
#define M(r, c) m[(r) * S + (c)]
#define F(r, c) fixed[(r) * S + (c)]
    for (int i = 0; i < S; i++) { M(6, i) = M(i, 6) = i % 2 == 0; F(6, i) = F(i, 6) = 1; }
    const int corner[3][2] = { { 3, 3 }, { 3, S - 4 }, { S - 4, 3 } };
    for (int q = 0; q < 3; q++) for (int y = -4; y <= 4; y++) for (int x = -4; x <= 4; x++) {
        int r = corner[q][0] + y, c = corner[q][1] + x, d = abs(x) > abs(y) ? abs(x) : abs(y);
        if (r < 0 || c < 0 || r >= S || c >= S) continue;
        M(r, c) = d != 2 && d != 4; F(r, c) = 1;
    }
    if (v > 1) {
        int na = v / 7 + 2, step = (v * 4 + na * 2 + 1) / (na * 2 - 2) * 2, pos[7];
        pos[0] = 6;
        for (int i = na - 1, p = S - 7; i > 0; i--, p -= step) pos[i] = p;
        for (int i = 0; i < na; i++) for (int j = 0; j < na; j++) {
            if ((!i && !j) || (!i && j == na - 1) || (i == na - 1 && !j)) continue;
            for (int y = -2; y <= 2; y++) for (int x = -2; x <= 2; x++) { M(pos[i] + y, pos[j] + x) = (abs(x) > abs(y) ? abs(x) : abs(y)) != 1; F(pos[i] + y, pos[j] + x) = 1; }
        }
    }
    if (v >= 7) {
        int rem = v;
        for (int i = 0; i < 12; i++) rem = (rem << 1) ^ ((rem >> 11) * 0x1f25);
        long bits = (long)v << 12 | rem;
        for (int i = 0; i < 18; i++) { int a = S - 11 + i % 3, b = i / 3; M(b, a) = M(a, b) = bits >> i & 1; F(b, a) = F(a, b) = 1; }
    }
    for (int i = 0; i < 9; i++) F(8, i) = F(i, 8) = 1;
    for (int i = 0; i < 8; i++) F(8, S - 1 - i) = F(S - 1 - i, 8) = 1;
    int bit = 0;
    for (int right = S - 1; right >= 1; right -= 2) {
        if (right == 6) right = 5;
        for (int w = 0; w < S; w++) for (int j = 0; j < 2; j++) {
            int c = right - j, r = ((right + 1) & 2) == 0 ? S - 1 - w : w;
            if (F(r, c)) continue;
            if (bit < all * 8) M(r, c) = out[bit >> 3] >> (7 - (bit & 7)) & 1;
            bit++;
        }
    }
    int mask = 2;                                /* any of the eight is allowed */
    for (int r = 0; r < S; r++) for (int c = 0; c < S; c++) if (!F(r, c) && masked(mask, r, c)) M(r, c) ^= 1;
    int d = 1 << 3 | mask, rem = d;              /* L is 01 */
    for (int i = 0; i < 10; i++) rem = (rem << 1) ^ ((rem >> 9) * 0x537);
    int bits = (d << 10 | rem) ^ 0x5412;
#define T(i) (bits >> (i) & 1)
    for (int i = 0; i <= 5; i++) M(i, 8) = T(i);
    M(7, 8) = T(6); M(8, 8) = T(7); M(8, 7) = T(8);
    for (int i = 9; i < 15; i++) M(8, 14 - i) = T(i);
    for (int i = 0; i < 8; i++) M(8, S - 1 - i) = T(i);
    for (int i = 8; i < 15; i++) M(S - 15 + i, 8) = T(i);
    M(S - 8, 8) = 1;
    return S;
}
