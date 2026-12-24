/* UNDERCODE - what the place sounds like.
 * Far out: a tone. Its wave is the line across the middle of the screen, black pushes, white pulls.
 * Further in: the tone frays and falls apart into grains. Each grain is struck out of the ground somewhere near you:
 * high things are high, holes are low, left is left. */
#ifndef VOICE_H
#define VOICE_H
#include "world.h"
#define RATE 48000
#define CLOUDS 6
#define MOTHER (12 * RATE)
typedef struct { float x, y, z, a; } Ear;        /* like the eye: where, how deep, which way */
typedef struct { float x, y, k; int who; } Spark;        /* a grain that just started, for the eye */
typedef struct Engine Engine;

float  *voice_mother(const World *w);            /* the code struck like a row of bells and bars, 12 s: what the grains are cut from. Free it */
Engine *voice_new(void);
void    voice_free(Engine *e);
/* everything below: with the sound card locked, or on an engine nobody plays */
void voice_world(Engine *e, const World *w, const float *mother);       /* NULL: silence */
void voice_ear(Engine *e, int who, const Ear *at, float loud);          /* 0: you, 1..CLOUDS: the clouds. loud 0: fades out */
void voice_jump(Engine *e, int who);             /* be there now, don't glide */
void voice_shape(Engine *e, int pitch, int size);        /* pitch: steps on a just scale, 0 is plain. size: -4 short .. 4 long */
void voice_narrow(Engine *e, float k);           /* how much of the screen it listens to, 1: as usual */
void voice_seed(Engine *e, uint32_t s);
void voice_run(Engine *e, float *o, int n);      /* stereo, adds nothing: overwrites */
int  voice_spark(Engine *e, Spark *s);           /* 1: here's one (from the main thread, no lock) */
float voice_hz(const World *w, int pitch);
const char *voice_pitch_name(int pitch);
#define PITCH_LO (-14)
#define PITCH_HI 14
#endif
