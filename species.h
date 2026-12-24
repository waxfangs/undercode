/* UNDERCODE - how a planet sounds. Every code has its own root, scale, materials and air, and four of the thirteen species live there.
 * And its own law, that bends everything heard there. The land is the score: five lines are read across a patch, each step in the ground is a note, high ground is high.
 * Everything is made in a circle: what rings over the end comes in at the start. */
#ifndef SPECIES_H
#define SPECIES_H
#include "par.h"
#include "voice.h"
enum { S_GROUND, S_BELLS, S_STRINGS, S_CHOIR, S_AURORA, S_CREATURES, S_RAIN, S_MACHINE, S_SIGNAL, S_BOWED, S_GROWL, S_STORM, S_DUST, SPECIES };
enum { L_CLEAR, L_HEAVY, L_THIN, L_WATER, L_BACK, L_MIRROR, L_FROZEN, L_BROKEN, L_RUST, L_MAGNET, L_BENT, L_SHADOW, LAWS };
typedef struct {
    int law; float law_a, law_b;         /* which, and two numbers it may use, 0..1 */
    float pull;                          /* gravity: 2 high, .5 low */
    float root;                          /* Hz */
    int scale, home[4], stuff[3];        /* which species live here, and what things are made of */
    float strict;                        /* 0 free .. 1 on the beat */
    float size;                          /* of its creatures: big ones are low */
    float odd;                           /* how far its things are from harmonic */
    int room;                            /* 0 dry .. 2 */
    float wind;
} Planet;
void  planet_of(const World *w, Planet *p);
float planet_note(const Planet *p, int step);            /* step on its own scale, 0 the root */
/* seed ~0: just the kind */
void  species_name(const Planet *p, int kind, uint32_t seed, char *o, int n);
const char *planet_stuff(const Planet *p, int i);
int   planet_home(const Planet *p, uint32_t r);          /* one of the four, the first most often */
const char *planet_law_says(const Planet *p);
void  planet_law(const Planet *p, uint32_t seed, float *ring, int n, volatile int *drop);
int   species_near(const World *w, const Planet *p, float x, float y, float wide);      /* who's at home in this region */
/* adds one species to a ring of n stereo frames. x, y, a, wx, wy: the patch. busy: -4 still .. 4 wild */
void  species_sing(int kind, const World *w, const Planet *p, uint32_t seed, float x, float y, float a, float wx, float wy, float up, int busy, float *ring, int n, float gain, volatile int *drop);
#endif
