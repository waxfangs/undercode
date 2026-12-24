/* UNDERCODE - the sky says what law holds here. It's painted once, when you arrive; after that it only slides past */
#ifndef UNDERCODE_SKY
#define UNDERCODE_SKY
#include <stdint.h>
#include "species.h"
#define SKY_W 2048                               /* it goes by twice for each turn round */
#define SKY_H 190                                /* as much of it as ever shows over the land */
typedef struct { uint8_t s[SKY_H][SKY_W]; uint8_t haze, top; float mirror, sway; int mist, mood; } Sky;      /* s: 0 black .. 255 white. Row 0 is the highest. mirror: how much of the land hangs in it */
void sky_paint(Sky *k, const Planet *p, uint32_t seed);
#endif
