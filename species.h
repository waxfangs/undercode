/* UNDERCODE - how a planet sounds. A code picks a mood (moods.h): that sets the scale, register, echo, speed, roughness, silence, material and law,
 * and a family of three to five of the nineteen species that live there and nowhere else on it. The land is the score: five lines are read across a patch, each step in the ground is a note, high ground is high.
 * Everything is made in a circle: what rings over the end comes in at the start. */
#ifndef SPECIES_H
#define SPECIES_H
#include "par.h"
#include "voice.h"
enum { S_GROUND, S_BELLS, S_STRINGS, S_CHOIR, S_AURORA, S_CREATURES, S_RAIN, S_MACHINE, S_SIGNAL, S_BOWED, S_GROWL, S_STORM, S_DUST, S_ORGAN, S_INSECTS, S_WHALES, S_MUSICBOX, S_LAVA, S_SPEECH, SPECIES };
enum { L_CLEAR, L_HEAVY, L_THIN, L_WATER, L_BACK, L_MIRROR, L_FROZEN, L_BROKEN, L_RUST, L_MAGNET, L_BENT, L_SHADOW, L_TIDE, L_CANON, L_FLICKER, L_FOLD, L_MOUTH, L_STAIRS, LAWS };
#define FAMILY 5
enum { T_CANYON, T_TOWER, T_CRACK, T_PLAIN, TERRAINS };
typedef struct {
    int mood;                            /* see moods.h */
    int kin, fam[FAMILY];                /* 3..5 species that belong together. The last one is the rare one */
    uint32_t inst[FAMILY];               /* which instrument of that kind each is: the same all over the planet */
    int lean[TERRAINS];                  /* who of the family each kind of ground leans to */
    int speed;                           /* added to motion */
    float reg;                           /* how high everything lies */
    float gap, slot, grit, hp, lp, peak[2], lift[2];   /* silence, how long its beats are (s), roughness, and the body all its sounds go through */
    int law, law2; float law_a, law_b;   /* which, and two numbers it may use, 0..1. law2: some planets have a second one, -1: not this one */
    float pull;                          /* gravity: 2 high, .5 low */
    float root;                          /* Hz */
    int scale, stuff[3];                 /* what things are made of */
    float strict;                        /* 0 free .. 1 on the beat */
    float size;                          /* of its creatures: big ones are low */
    float odd;                           /* how far its things are from harmonic */
    int room;                            /* 0 dry .. 2 */
    float wind;
} Planet;
void  planet_of(const World *w, Planet *p);
/* how much of each kind of ground is in the patch, together 1 */
void  land_lean(const World *w, float x, float y, float a, float wx, float wy, float *out);
/* the body of the planet: its silences, roughness and colour. Goes round with the loop */
void  planet_body(const Planet *p, float *ring, int n);
float planet_note(const Planet *p, int step);            /* step on its own scale, 0 the root */
/* seed ~0: just the kind */
void  species_name(const Planet *p, int kind, uint32_t seed, char *o, int n);
const char *planet_stuff(const Planet *p, int i);
const char *law_says(int law);
const char *law_word(int law);                           /* as in: a drowned choir */
void  planet_law(const Planet *p, uint32_t seed, float *ring, int n, volatile int *drop);
/* adds one species to a ring of n stereo frames. seed: which instrument, take: what it plays. x, y, a, wx, wy: the patch. busy: -4 still .. 4 wild */
void  species_sing(int kind, const World *w, const Planet *p, uint32_t seed, uint32_t take, float x, float y, float a, float wx, float wy, float up, int busy, float *ring, int n, float gain, volatile int *drop);
#endif
