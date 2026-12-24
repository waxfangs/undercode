/* UNDERCODE - the eye. Far out, the code lies flat like on paper. Coming down, the ground gets depth and leans away,
 * until you're between the walls. One movement, no steps.
 * z: 0 the whole code, 1 as deep as it goes */
#ifndef FLY_H
#define FLY_H
#include "sky.h"
#include "world.h"
typedef struct { float x, y, z, a; float ground; } Eye;   /* a: heading, radians. ground: the height it hovers over */
float fly_wide(float z);                         /* how much of the world fits across the screen */
void  fly_draw(const Eye *e, int coarse);        /* the ground, into px. coarse: every second column */
int   fly_missing(void);                         /* pieces of ground that weren't there yet */
int   fly_where(const Eye *e, float x, float y, float h, float *sx, float *sy, float *size);     /* a place on the screen. 0: behind us. size: dots for 1 unit */
void  fly_glow(float sx, float sy, float r, float k);     /* light from inside, as through skin */
extern uint32_t BONE, INK_, FAINT, BLUSH;
void  fly_start(void);
void  fly_sky(const Sky *s);                     /* another sky. It's looked at while drawing, so it must stay */
#endif
