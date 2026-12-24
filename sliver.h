/* UNDERCODE - slivers: pieces carved out of a code. Each is a WAV in slivers/, a little picture of the place it was
 * cut from, and a line in slivers.txt that knows the way back. */
#ifndef SLIVER_H
#define SLIVER_H
#include <stdint.h>
#include "voice.h"
#define SLIVER_H_PX 330
typedef struct { char name[72]; int once, body, pitch, size, frames; Ear at; char *code; uint8_t *look; int lw; } Sliver;
void  sliver_open(void);
int   sliver_count(void);
Sliver *sliver_get(int i);                       /* 0: the newest */
int   sliver_keep(Sliver *s, const char *title, const float *piece, int a, int b, const uint32_t *screen, int x0, int x1);   /* fills in the name. 0: errno says why */
int   sliver_drop(int i);                        /* into slivers/gone, in case */
float *sliver_sound(const Sliver *s, int *n);    /* the WAV again, with LEAD frames in front. Free it */
const uint8_t *sliver_look(Sliver *s, int *w);   /* SLIVER_H_PX high, NULL: lost */
#endif
