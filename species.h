/* UNDERCODE - how a planet sounds. Every code has its own root, scale, materials and air, and five of the thirteen species live there.
 * The land is the score: five lines are read across a patch, each step in the ground is a note, high ground is high.
 * Everything is made in a circle: what rings over the end comes in at the start. */
#ifndef SPECIES_H
#define SPECIES_H
#include "par.h"
#include "voice.h"
enum { S_GROUND, S_BELLS, S_STRINGS, S_CHOIR, S_AURORA, S_CREATURES, S_RAIN, S_MACHINE, S_SIGNAL, S_BOWED, S_GROWL, S_STORM, S_DUST, SPECIES };
typedef struct {
    float root;                          /* Hz */
    int scale, home[5], stuff[3];        /* which species live here, and what things are made of */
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
int   species_near(const World *w, const Planet *p, float x, float y, float wide);      /* who's at home in this region */
/* adds one species to a ring of n stereo frames. x, y, a, wx, wy: the patch. busy: -4 still .. 4 wild */
void  species_sing(int kind, const World *w, const Planet *p, uint32_t seed, float x, float y, float a, float wx, float wy, float up, int busy, float *ring, int n, float gain, volatile int *drop);
#endif
