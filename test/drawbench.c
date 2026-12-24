/* UNDERCODE - a measuring stick, not part of the app. How long the ground takes to make and to draw, and pictures of it.
 *   drawbench [planets]                        times
 *   drawbench shot code x y z a out.ppm        one view (also prints nothing else) */
#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "../fly.h"
#include "../gfx.h"
#include "../species.h"
static uint32_t screen[SW * SH];
static Sky sky;
static void go(const World *w) { Planet p; planet_of(w, &p); sky_paint(&sky, &p, w->seed); ground_new(w); fly_sky(&sky); }
static void view(const World *w, Eye *e)
{
    float g = 0, r = fly_wide(e->z) * .05f, t = (e->z - .12f) / .28f; t = t < 0 ? 0 : t > 1 ? 1 : t;
    for (int i = 0; i < 9; i++) g += world_height(w, e->x + (i % 3 - 1) * r, e->y + (i / 3 - 1) * r, r);
    e->ground = g / 9 * t * t * (3 - 2 * t);
    for (int i = 0; i < 40; i++) { ground_frame(); fly_draw(e, 0); if (!fly_missing()) return; ground_work(now_s() + 5, 4096); }
}
int main(int argc, char **argv)
{
    px = screen; par_cores = 1; ground_start(); fly_start();
    if (argc > 7 && !strcmp(argv[1], "shot")) {
        World w; world_make(&w, argv[2], -1); go(&w);
        Eye e = { atof(argv[3]), atof(argv[4]), atof(argv[5]), atof(argv[6]), 0 }; view(&w, &e);
        FILE *o = fopen(argv[7], "wb"); fprintf(o, "P6 %d %d 255\n", SW, SH); for (int i = 0; i < SW * SH; i++) { fputc(screen[i] >> 16 & 255, o); fputc(screen[i] >> 8 & 255, o); fputc(screen[i] & 255, o); } fclose(o);
        return 0;
    }
    int planets = argc > 1 ? atoi(argv[1]) : 24; double made = 0, drawn = 0, painted = 0; long frames = 0;
    for (int p = 0; p < planets; p++) {
        char code[32]; snprintf(code, sizeof(code), "%d%07d", 4006000 + p * 37, p * 7919);
        World w; world_make(&w, code, -1); Planet pl; planet_of(&w, &pl);
        double t0 = now_s(); sky_paint(&sky, &pl, w.seed); painted += now_s() - t0;
        ground_new(&w); fly_sky(&sky);
        for (int v = 0; v < 6; v++) {
            Eye e = { (v - 2.5f) * w.w * .12f, (v % 3 - 1) * w.h * .2f, .25f + .13f * v, v * 1.1f, 0 };
            t0 = now_s(); view(&w, &e); made += now_s() - t0;
            t0 = now_s(); for (int i = 0; i < 12; i++) { e.a += .004f; ground_frame(); fly_draw(&e, 0); if (fly_missing()) ground_work(now_s() + 5, 4096); frames++; } drawn += now_s() - t0;
        }
        world_free(&w);
    }
    printf("ground made: %.1f ms a view   drawing: %.2f ms a frame   sky: %.1f ms a planet\n", 1000 * made / (planets * 6), 1000 * drawn / frames, 1000 * painted / planets);
    return 0;
}
