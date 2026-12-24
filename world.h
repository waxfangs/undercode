/* UNDERCODE - the place inside a code.
 * Black is where the ground has fallen in: a canyon as wide as the bar. In it stand little towers, along its floor runs
 * the same code again, tiny. White is the plain, with cracks and holes. Nothing is random: the same code is always the same place.
 * The code lies flat, its middle at 0, 0. x to the right, y down, as on paper. Heights: 0 is the plain, down is minus. */
#ifndef WORLD_H
#define WORLD_H
#include <stdint.h>
#include "scan.h"
enum { BODY_STRIPES, BODY_SQUARES };
typedef struct {
    char code[CODE_MAX];
    int body, can_stripe;                /* can_stripe: it has both bodies */
    int mood;                            /* see moods.h */
    int cols, rows;                      /* of squares; stripes are one row */
    float cell, w, h;                    /* how big a square is; the whole code */
    uint8_t *ink;                        /* 1: black */
    uint8_t *tiny; int tiny_n;           /* the code as one long row, for the canyon floors */
    uint32_t seed;
    int empty;                           /* nothing scanned yet: only the plain */
} World;
void  world_make(World *w, const char *code, int body);   /* body -1: whichever suits it */
void  world_free(World *w);
int   world_ink(const World *w, float x, float y);        /* 1 black, 0 white, also outside */
float world_height(const World *w, float x, float y, float fine);     /* fine: the smallest thing that matters here */

/* signs of life: spots that hold a sound of their own. There are big ones and small ones; which show depends on how close you are */
enum { LIFE_SING, LIFE_PULSE, LIFE_CHIRP, LIFE_DEEP, LIFE_SWARM, LIFE_BREATH, LIFES };
typedef struct { float x, y, k; int kind; uint32_t seed; } Spot;     /* k: how well it shows, 0..1 */
int   world_life(const World *w, float x, float y, float wide, float reach, Spot *s, int max);     /* wide: how much fits across the screen; reach: how far around x, y */

/* ---- the ground as the eye sees it, made in squares of 64 x 64 when it's needed */
#define LEVELS 9
#define GRAIN0 .125f                     /* a dot at level 0; each level is twice as fine */
#define BS 64
typedef struct { int16_t h; uint8_t shade, wall; } Dot;   /* h: 1/1024 */
typedef struct { int32_t bu, bv; int level; uint32_t used; int ready; Dot d[BS * BS]; } Block;
void   ground_start(void);
void   ground_new(const World *w);       /* another code: forget it all */
Block *ground_get(int level, int bu, int bv);             /* NULL: not made yet (then it's on the list) */
int    ground_work(double until, int must);               /* makes what's on the list, roughest first. How many are left */
void   ground_frame(void);
#endif
