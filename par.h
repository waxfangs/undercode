/* UNDERCODE - work shared between the chip's cores, a clock, and dice */
#ifndef PAR_H
#define PAR_H
#include <stdint.h>
#include <math.h>
#ifndef M_PI
#define M_PI 3.14159265358979323846
#endif
extern int par_cores;                                  /* 0: ask the system */
void par(int n, void (*fn)(int i, void *arg), void *arg);   /* fn(0..n-1), spread over the cores; comes back when all are done */
double now_s(void);
typedef struct { uint64_t s; } Rnd;
static inline uint32_t rnd(Rnd *r) { r->s = r->s * 6364136223846793005ULL + 1442695040888963407ULL; uint32_t x = (uint32_t)(((r->s >> 18) ^ r->s) >> 27), k = (uint32_t)(r->s >> 59); return x >> k | x << ((32 - k) & 31); }
static inline void rnd_seed(Rnd *r, uint32_t a, uint32_t b) { r->s = (uint64_t)a << 32 ^ (uint64_t)b * 2654435761u ^ 0x9e3779b97f4a7c15ULL; rnd(r); rnd(r); rnd(r); }
static inline float rf(Rnd *r) { return (rnd(r) >> 8) * (1.f / 16777216.f); }
static inline float ru(Rnd *r, float a, float b) { return a + (b - a) * rf(r); }
static inline int ri(Rnd *r, int a, int b) { return a + (int)((uint64_t)rnd(r) * (uint32_t)(b - a) >> 32); }   /* a..b-1 */
#endif
