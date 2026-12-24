/* UNDERCODE - a measuring stick, not part of the app. Scans many spots on many planets through the real voice_scan:
 *   probe out.f32 planets spots [seconds] [size]     every scan as seconds of stereo floats, one after another; the time it all took on stderr
 * See measure.py for how far apart they are */
#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "../species.h"
#include "../voice.h"
static void code_of(int i, char *o, int n)
{
    Rnd r; rnd_seed(&r, 0xC0DE, (uint32_t)i);
    if (i % 5 == 4) { snprintf(o, (size_t)n, "https://example.com/place/%d", ri(&r, 1000, 999999)); return; }
    for (int k = 0; k < 12; k++) o[k] = (char)('0' + ri(&r, 0, 10));
    int s = 0; for (int k = 0; k < 12; k++) s += (o[k] - '0') * (k & 1 ? 3 : 1);
    o[12] = (char)('0' + (10 - s % 10) % 10); o[13] = 0;
}
int main(int argc, char **argv)
{
    if (argc < 4) return 2;
    int planets = atoi(argv[2]), spots = atoi(argv[3]), n = (int)((argc > 4 ? atof(argv[4]) : 2.0) * RATE), size = argc > 5 ? atoi(argv[5]) : 0;
    FILE *f = fopen(argv[1], "wb"); if (!f) return 1;
    double sum = 0, worst = 0;
    for (int p = 0; p < planets; p++) {
        char code[64]; code_of(p, code, sizeof(code));
        World w; world_make(&w, code, -1);
        float *mother = voice_mother(&w);
        Rnd r; rnd_seed(&r, 7777, (uint32_t)p);
        for (int s = 0; s < spots; s++) {
            float x = ru(&r, -.4f, .4f) * w.w, y = ru(&r, -.4f, .4f) * w.h, z = ru(&r, .35f, .85f), a = ru(&r, -3.14f, 3.14f), wide = 132 * powf(2, -6.1f * z);
            Ear at = { x, y, z, a }; Shape sh = { 0, 0, 0 }; char name[40] = ""; volatile int drop = 0;
            double t0 = now_s();
            float *o = voice_scan(&w, mother, &at, x, y, .26f * wide, .30f * wide, 0, size, &sh, 0, n, name, sizeof(name), &drop);
            double d = now_s() - t0; sum += d; if (d > worst) worst = d;
            if (!o) return 1;
            fwrite(o + 2 * LEAD, sizeof(float), (size_t)n * 2, f); free(o);
            printf("%d\t%d\t%s\t%s\t%.3f\n", p, s, code, name, d);
        }
        free(mother); world_free(&w);
    }
    fclose(f);
    fprintf(stderr, "scans %d, %.2f s each on average, worst %.2f s, total %.1f s\n", planets * spots, sum / (planets * spots), worst, sum);
    return 0;
}
