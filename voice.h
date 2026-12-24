/* UNDERCODE - what the place sounds like. While you fly there's only cold air (voice_air). A scan hears one patch of ground (voice_scan).
 * Far out: a tone. Its wave is the line across the middle of the screen, black pushes, white pulls.
 * Further in: the tone frays and falls apart into grains. Each grain is struck out of the ground somewhere near you:
 * high things are high, holes are low, left is left. */
#ifndef VOICE_H
#define VOICE_H
#include "world.h"
#define RATE 48000
#define CLOUDS 0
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
void voice_box(Engine *e, float cx, float cy, float wx, float wy);        /* hears only what's in this patch, turned the way the ear is. wx 0: no patch */
void voice_air(Engine *e, float loud, float deep, float rush);           /* 0..1 each */
void voice_seed(Engine *e, uint32_t s);
void voice_run(Engine *e, float *o, int n);      /* stereo, adds nothing: overwrites */
int  voice_spark(Engine *e, Spark *s);           /* 1: here's one (from the main thread, no lock) */
typedef struct { int echo, light, crush; } Shape;         /* echo 0..5, light -5 dark .. 5 thin, crush 0..5. All 0: as it was found */
/* a patch of ground as a loop whose end already meets its start, LEAD frames of what comes before its loop, then n. at: the eye. fx, fy: the patch's middle, wx, wy: its size */
float *voice_scan(const World *w, const float *mother, const Ear *at, float fx, float fy, float wx, float wy, int pitch, int size, const Shape *shape, uint32_t roll, int n, char *name, int name_n, volatile int *drop);     /* pitch: steps on the planet's own scale. size: -4 still .. 4 wild. roll: 0 as it is, more: heard by another ear. name: what it was */
#define LEAD (RATE / 10)
float voice_hz(const World *w, int pitch);
#define PITCH_LO (-14)
#define PITCH_HI 14
#endif
