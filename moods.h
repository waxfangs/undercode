/* UNDERCODE - the twelve kinds of world. A code picks one, and everything about the place follows it:
 * how it sounds (species.c), the marks on the ground (world.c), how light and dark fall (fly.c) and what's in the sky (sky.c) */
#ifndef MOODS_H
#define MOODS_H
#include <stdint.h>
enum { M_CRYSTAL, M_ABYSS, M_WORKS, M_HIVE, M_CHAPEL, M_DESERT, M_STATIC, M_GARDEN, M_FROZEN, M_FURNACE, M_DREAM, M_GONG, MOODS };
typedef struct {
    const char *name;
    float lx, ly, relief;          /* where the light comes from, and how hard it falls on slopes */
    float black, white, gamma;     /* how greys come out on the screen */
    float thick;                   /* how far you can see: never more than 2.6 */
    int haze;                      /* the grey far away, -1: as the law has it */
} Look;
int mood_of(uint32_t seed);
const Look *mood_look(int mood);
/* the marks on the paper at x, y, where g is how big a dot is: what to add to its shade, -255..255 */
float mood_mark(int mood, uint32_t seed, float x, float y, float g);
#endif
