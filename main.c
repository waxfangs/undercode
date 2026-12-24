/* UNDERCODE - scan a code, fall into it, look for sounds on a cold white planet, collect them, bring them home.
 * world.c is the place, fly.c the eye, voice.c the sound, play.c the sound card, sliver.c the hold, voyage.c the way home.
 * This file is the hands: what the buttons do, and what's drawn on top. */
#include <SDL.h>
#include <errno.h>
#include <math.h>
#include <pthread.h>
#include <signal.h>
#include <stdarg.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>
#include <unistd.h>
#include "battery.h"
#include "codes.h"
#include "fly.h"
#include "gfx.h"
#include "input.h"
#include "light.h"
#include "log.h"
#include "par.h"
#include "play.h"
#include "scan.h"
#include "sliver.h"
#include "version.h"
#include "voice.h"
#include "volkeys.h"
#include "voyage.h"
#include "world.h"

static uint32_t screen[SW * SH], land[SW * SH];
static volatile sig_atomic_t stop;
static void on_signal(int s) { (void)s; stop = 1; }
static double now(void) { return (double)SDL_GetPerformanceCounter() / (double)SDL_GetPerformanceFrequency(); }
static float clamp(float x, float a, float b) { return x < a ? a : x > b ? b : x; }
static float ease(float a, float b, float x) { x = clamp((x - a) / (b - a), 0, 1); return x * x * (3 - 2 * x); }

/* ---------- settings.txt ---------- */

enum { SET_OUT, SET_DIRECT, SET_VOLUME, SET_DIM, SET_TIME, SET_AIR, SETS };
static const struct { const char *name; int lo, hi, first; } SET[SETS] = { { "output", 0, OUT_COUNT - 1, 0 }, { "direct", 0, 1, 0 }, { "volume", 0, 20, 10 }, { "dim_after", 0, 4, 2 }, { "scan_pace", 0, 4, 2 }, { "cold_air", 0, 3, 2 } };
static int set[SETS];
static void settings_read(void)
{
    char l[100], k[40]; int v;
    for (int i = 0; i < SETS; i++) set[i] = SET[i].first;
    FILE *f = fopen("settings.txt", "r");
    while (f && fgets(l, sizeof(l), f)) if (sscanf(l, "%39[a-z_] = %d", k, &v) == 2) for (int i = 0; i < SETS; i++) if (!strcmp(k, SET[i].name)) set[i] = v < SET[i].lo ? SET[i].lo : v > SET[i].hi ? SET[i].hi : v;
    if (f) fclose(f);
}
static void settings_write(void)
{
    FILE *f = fopen("settings.new", "w");
    if (!f) return;
    for (int i = 0; i < SETS; i++) fprintf(f, "%s = %d\n", SET[i].name, set[i]);
    int ok = fflush(f) == 0 && fsync(fileno(f)) == 0;
    if (fclose(f) == 0 && ok) rename("settings.new", "settings.txt");
}

/* ---------- slow things, in the background: only ever the newest wish ---------- */

enum { J_MOTHER = 1, J_SCAN };
typedef struct { int what, body, pitch, size, n; Shape shape; uint32_t roll; Ear at; float fx, fy, wx, wy; const float *mother; char code[CODE_MAX]; } Job;
static pthread_mutex_t jl = PTHREAD_MUTEX_INITIALIZER;
static pthread_cond_t jgo = PTHREAD_COND_INITIALIZER, jover = PTHREAD_COND_INITIALIZER;
static Job jwant; static int jnew, jbusy, jquit, jout_what, jout_n; static float *jout;
static volatile int jdrop;

static void *worker(void *x)
{
    static Job j; (void)x;
    pthread_mutex_lock(&jl);
    while (!jquit) {
        if (!jnew) { pthread_cond_wait(&jgo, &jl); continue; }
        j = jwant; jnew = 0; jbusy = 1; jdrop = 0;
        pthread_mutex_unlock(&jl);
        World w; int n = MOTHER;
        world_make(&w, j.code, j.body);
        float *o = j.what == J_MOTHER ? voice_mother(&w) : (n = j.n, voice_scan(&w, j.mother, &j.at, j.fx, j.fy, j.wx, j.wy, j.pitch, j.size, &j.shape, j.roll, j.n, &jdrop));
        world_free(&w);
        pthread_mutex_lock(&jl);
        free(jout); jout = o; jout_what = o ? j.what : 0; jout_n = n;
        if (jnew || jdrop) { free(jout); jout = NULL; jout_what = 0; }
        jbusy = 0;
        pthread_cond_broadcast(&jover);
    }
    pthread_mutex_unlock(&jl);
    return NULL;
}
static void job_none(void)                       /* nobody touches the mother after this */
{
    pthread_mutex_lock(&jl);
    jnew = 0; jdrop = 1;
    while (jbusy) pthread_cond_wait(&jover, &jl);
    free(jout); jout = NULL; jout_what = 0; jdrop = 0;
    pthread_mutex_unlock(&jl);
}
static void job(const Job *j) { pthread_mutex_lock(&jl); jwant = *j; jnew = 1; jdrop = 1; pthread_cond_signal(&jgo); pthread_mutex_unlock(&jl); }
static float *job_done(int *what, int *n) { pthread_mutex_lock(&jl); float *o = jnew || jbusy ? NULL : jout; if (o) { *what = jout_what; *n = jout_n; jout = NULL; } pthread_mutex_unlock(&jl); return o; }

/* ---------- where we are ---------- */

enum { AT_WAIT, AT_WORLD, AT_SCAN, AT_SHELF, AT_MENU, AT_HELP, AT_HOME };
static World world;
static Engine *eng;
static float *mother;
static int calm;                                 /* it went quiet by itself: not a sound until the sticks are let go */
static int air_on;
static int mode = AT_WAIT, code_at = -1, pitch, size_;
static Eye eye;
static float vx, vy, vz, va;                     /* gliding */
static double T, born, hint_until, said_until, vol_until;
static char title[80], more[100], said[90];
/* the patch the scan looks at: where from the ship and how big, in screen widths */
static struct { float x, y, w, h; double rested, asked, shown; int stale, busy; uint32_t roll; } patch;
static float *piece; static int piece_n, once;
/* what can be turned while scanning, as in the vault: up and down pick one, left and right turn it */
enum { K_NOTE, K_GRAIN, K_TIME, K_ECHO, K_LIGHT, K_CRUSH, KNOBS };
static int knob; static Shape shape;
static struct { double at; float x, y, w, h; } fetch;    /* something on its way up into the ship */
static float bank, ship_y;

static void say(const char *fmt, ...) __attribute__((format(printf, 1, 2)));
static void say(const char *fmt, ...) { va_list a; va_start(a, fmt); vsnprintf(said, sizeof(said), fmt, a); va_end(a); said_until = T + 3.2; }
static Ear ear(void) { return (Ear){ eye.x, eye.y, eye.z, eye.a }; }

static void air(float loud, float deep, float rush)      /* cold air while flying, nothing else */
{
    static const float LOUD[4] = { 0, .45f, 1, 1.9f };
    loud *= LOUD[set[SET_AIR]];
    if (loud > .01f && !air_on && !calm) { air_on = 1; play_wake(); }
    if (loud <= .01f && air_on) { air_on = 0; if (!piece) play_sleep(); }
    play_lock(); voice_air(eng, air_on ? loud : 0, deep, rush); play_unlock();
}
static void quiet(void) { play_piece(NULL, 0); free(piece); piece = NULL; }

static void enter(const char *code, int as)      /* a new place */
{
    static Job j;
    job_none();
    play_lock(); voice_world(eng, NULL, NULL); play_unlock();
    free(mother); mother = NULL;
    world_free(&world);
    world_make(&world, code, as);
    ground_new(&world);
    memset(&eye, 0, sizeof(eye)); fetch.at = -100;
    vx = vy = vz = va = 0;
    codes_about(code, title, sizeof(title), more, sizeof(more));
    j.what = J_MOTHER; j.body = world.body; snprintf(j.code, sizeof(j.code), "%s", code);
    job(&j);
    play_lock(); voice_world(eng, &world, NULL); play_unlock();
    born = T; mode = AT_WORLD;
}
static float ground_near(const Eye *e)
{
    float g = 0, r = fly_wide(e->z) * .05f;
    for (int i = 0; i < 9; i++) g += world_height(&world, e->x + (i % 3 - 1) * r, e->y + (i / 3 - 1) * r, r);
    return g / 9 * ease(.12f, .4f, e->z);
}
/* the patch, out there */
static void patch_place(float *x, float *y) { float wide = fly_wide(eye.z), c = cosf(eye.a), s = sinf(eye.a); *x = eye.x + (patch.x * c + patch.y * s) * wide; *y = eye.y + (patch.x * s - patch.y * c) * wide; }
static float patch_s(void)                       /* how long it takes to go over it: wide ones take longer */
{
    static const float PACE[5] = { 1, 2, 4, 8, 16 };
    return clamp(PACE[set[SET_TIME]] * patch.w / .3f * .55f, .12f, 20);
}
static void ask_scan(void)
{
    static Job j; float wide = fly_wide(eye.z);
    j.what = J_SCAN; j.body = world.body; j.pitch = pitch; j.size = size_; j.shape = shape; j.n = (int)(patch_s() * RATE); j.roll = patch.roll; j.at = ear(); j.mother = mother;
    patch_place(&j.fx, &j.fy); j.wx = patch.w * wide; j.wy = patch.h * wide;
    snprintf(j.code, sizeof(j.code), "%s", world.code);
    patch.stale = 0; patch.busy = 1; patch.asked = T;
    job(&j);
}

/* ---------- drawing ---------- */

static void text_mid(int y, int f, uint32_t c, float a, const char *s) { if (a > .01f) g_text((SW - g_text_w(f, s)) / 2, y, f, c, a, s); }
static void text_fit(int y, int f, uint32_t c, float a, const char *s, int most)
{
    char b[120]; snprintf(b, sizeof(b), "%s", s);
    size_t n = strlen(b);
    while (n > 4 && g_text_w(f, b) > most) { n--; b[n] = 0; b[n - 1] = b[n - 2] = b[n - 3] = '.'; }
    text_mid(y, f, c, a, b);
}

/* asleep: one slit in a white skin, breathing. open: 0..1, it has been fed */
static struct { float cx, cy, breath, H, W, open; int alive; } SL;
static void slit_rows(int n, void *arg)
{
    (void)arg;
    float cx = SL.cx, breath = SL.breath, open = SL.open; int alive = SL.alive;
    uint32_t in_c = alive ? mix(0xffa89ca0, 0xfff08f8a, (int)(120 + 110 * breath)) : 0xffa3999d;
    for (int y = SH * n / 16; y < SH * (n + 1) / 16; y++) {
        float v = (y - SL.cy) / SL.H, q = 1 - v * v, w = q > 0 ? SL.W * q * sqrtf(q) : 0, swell = q > 0 ? q : 0;
        uint32_t *p = screen + y * SW, *from = land + y * SW;
        for (int x = 0; x < SW; x++) {
            float d = fabsf(x - cx) - w;
            if (d < 0) {
                if (open > 0) { p[x] = from[x]; if (d > -10) p[x] = mix(p[x], 0xff9a8f94, (int)((10 + d) * 9)); }
                else p[x] = mix(BONE, in_c, (int)(clamp(-d / 3, 0, 1) * 235));
            } else {
                /* the skin rises towards it; the light comes from the left */
                float k = swell / (1 + d * .022f * (1 + d * .02f));
                if (k < .02f) { p[x] = BONE; continue; }
                p[x] = mix(BONE, x < cx ? 0xffffffff : 0xffbdb3b5, (int)(k * (x < cx ? 40 : 74)));
                if (alive && d < 40) p[x] = mix(p[x], 0xffffb0aa, (int)((1 - d / 40) * swell * (16 + 26 * breath)));
            }
        }
    }
}
/* asleep: one slit in a white skin, breathing. open: 0..1 and on, it has been fed */
static void draw_slit(float t, float open, int alive)
{
    SL.cx = SW / 2; SL.cy = 340; SL.breath = .5f + .5f * sinf(t * .9f); SL.H = 205 + 6 * SL.breath + open * 500;
    SL.W = 3.2f + 5.5f * SL.breath * SL.breath + open * 900; SL.open = open; SL.alive = alive;
    par(16, slit_rows, NULL);
}

static void draw_crumbs(void)                    /* bits that have come loose and hang in the air */
{
    float wide = fly_wide(eye.z), lv = log2f(wide), show = ease(.2f, .42f, eye.z);
    if (show <= 0) return;
    for (int q = 0; q < 2; q++) {
        int L = (int)floorf(lv) + q; float cell = powf(2, L) * .16f, f = lv - floorf(lv), a = (q ? f : 1 - f) * show;
        int i0 = (int)floorf(eye.x / cell), j0 = (int)floorf(eye.y / cell);
        for (int j = j0 - 5; j <= j0 + 5; j++) for (int i = i0 - 5; i <= i0 + 5; i++) {
            Rnd r; rnd_seed(&r, world.seed ^ (uint32_t)(i * 7919 + L * 31), (uint32_t)j);
            if (rf(&r) > .5f) continue;
            float x = (i + rf(&r)) * cell, y = (j + rf(&r)) * cell, u = rf(&r) * 6.28f, up = .02f + .16f * rf(&r) * rf(&r), big = .5f + rf(&r), sx, sy, sz, t = (float)T;
            if (fabsf(x) > world.w / 2 || fabsf(y) > world.h / 2) continue;
            if (!fly_where(&eye, x, y, eye.ground, &sx, &sy, &sz)) continue;
            sy -= up * sz * wide * .5f + 7 * sinf(t * .5f + u) + 20 * show;
            float s = clamp(5.2f * big * sz * wide / SW, 1.6f, 14), turn = t * .25f * (big - 1) + u, ds = s * cosf(turn), dc = s * sinf(turn);
            float fade = a * clamp((sy - 20) / 160, 0, 1) * .85f;
            if (fade < .03f) continue;
            g_line(sx - ds, sy - dc * .6f, sx + ds, sy + dc * .6f, s * .9f, 0xff9c9095, fade * .8f);
            g_line(sx - ds, sy - dc * .6f - s * .3f, sx + ds, sy + dc * .6f - s * .3f, s * .55f, 0xfffffdfb, fade);
        }
    }
}

static void draw_life(void)                      /* something is down there: it breathes, very faintly */
{
    Spot s[160]; float wide = fly_wide(eye.z), show = ease(.06f, .2f, eye.z), sx, sy, sz;
    if (show <= 0) return;
    float c = cosf(eye.a), si = sinf(eye.a);
    int n = world_life(&world, eye.x + si * wide * .35f, eye.y - c * wide * .35f, wide, wide * 1.1f, s, 160);
    for (int i = 0; i < n; i++) {
        float h = world_height(&world, s[i].x, s[i].y, wide * .004f);
        if (!fly_where(&eye, s[i].x, s[i].y, h, &sx, &sy, &sz)) continue;
        float u = (s[i].seed >> 12 & 1023) * .0061f, b = .5f + .5f * sinf((float)T * (.7f + .1f * s[i].kind) + u), k = s[i].k * show * clamp((sy - 10) / 130, 0, 1);
        b *= b;
        fly_glow(sx, sy, clamp(36 * sz * wide / SW, 14, 72), k * (.55f + .75f * b));
        g_disc(sx, sy, 2.3f, 0xffef716b, k * (.75f + .25f * b));
    }
}

/* the ship: the same slit it all began with, on a white hull. It never leaves the middle, the world does */
static void ship_place(float *x, float *y) { *x = SW / 2; *y = ship_y + 5 * sinf((float)T * .8f); }
static void draw_ship(float glow)
{
    float X, Y, show = mode == AT_SCAN ? 1 : ease(.03f, .12f, eye.z), c = cosf(bank), s = sinf(bank);
    if (show <= 0) return;
    ship_place(&X, &Y);
    for (int y = -14; y <= 14; y++) for (int x = -46; x <= 46; x++) {       /* its shadow, on whatever is below */
        float q = 1 - x * x / 2000.f - y * y / 120.f;
        if (q > 0) g_dot((int)X + x + 10, (int)Y + y + 66, 0xff6d6468, .26f * q * show);
    }
    for (int y = -30; y <= 30; y++) for (int x = -52; x <= 52; x++) {
        float u = x * c + y * s, v = -x * s + y * c, e = 1 - u * u / (46.f * 46.f);
        if (e <= 0) continue;
        float half = 13 * e * sqrtf(e) + 1, up = 7 * e, d = half - fabsf(v - (v < 0 ? 0 : 0));      /* a lens, seen from behind and above */
        if (v < 0) d = half * .62f + up * .35f + v; else d = half - v;
        if (d <= 0) continue;
        float t = v / half, sh = 236 - 66 * (t > 0 ? t * t : 0) + 16 * (t < 0 ? 1 : 0) - 22 * (u > 0 ? u / 46 : 0);
        int g = (int)clamp(sh, 0, 255); uint32_t col = RGB((uint32_t)g << 16 | (uint32_t)(g * 247 / 250) << 8 | (uint32_t)(g * 243 / 250));
        float slit = 2.1f * e * e - fabsf(v - 1.5f);         /* the slit */
        if (slit > 0 && fabsf(u) < 30) col = mix(col, glow > 0 ? 0xffff6f69 : 0xffb9a4a6, (int)(256 * clamp(slit, 0, 1) * (glow > 0 ? clamp(.45f + glow, 0, 1) : .8f)));
        g_dot((int)X + x, (int)Y + y, col, show * clamp(d, 0, 1));
        if (d < 1.4f) g_dot((int)X + x, (int)Y + y, 0xff8e8388, .42f * show);
    }
    if (glow > 0) fly_glow(X, Y + 2, 44, .5f * glow * show);
}
static void draw_hold(void)                      /* what's aboard: a small barcode that grows */
{
    int n = sliver_count(), x = 30;
    float a = mode == AT_SCAN ? 1 : ease(.03f, .12f, eye.z);
    if (!n || a <= 0) return;
    for (int i = n > 60 ? n - 60 : 0; i < n; i++) { int f = sliver_get(n - 1 - i)->frames, w = f < RATE ? 2 : f < 3 * RATE ? 4 : 6; g_rect(x, 24, w, 30, i == n - 1 && T - fetch.at < 1.6 ? 0xfff0716a : 0xff8b8186, a * .85f); x += w + 4; }
}

/* the patch on the ground, and the light on it */
static int corner(float u, float v, float *sx, float *sy)
{
    float wide = fly_wide(eye.z), c = cosf(eye.a), s = sinf(eye.a), px_ = patch.x + u * patch.w * .5f, py = patch.y + v * patch.h * .5f, sz;
    return fly_where(&eye, eye.x + (px_ * c + py * s) * wide, eye.y + (px_ * s - py * c) * wide, eye.ground, sx, sy, &sz);
}
static void patch_box(int *x0, int *x1, int *y0, int *y1)        /* what of the screen it covers */
{
    float a = 1e9f, b = -1e9f, c = 1e9f, d = -1e9f, x, y;
    for (int i = 0; i < 4; i++) { corner(i & 1 ? 1 : -1, i & 2 ? 1 : -1, &x, &y); if (x < a) a = x; if (x > b) b = x; if (y < c) c = y; if (y > d) d = y; }
    *x0 = (int)clamp(a, 0, SW - 1); *x1 = (int)clamp(b, 1, SW); *y0 = (int)clamp(c, 0, SH - 1); *y1 = (int)clamp(d, 1, SH);
}
static void shade_rows(int n, void *arg)
{
    const float *C = arg;                        /* x and y of near left, near right, far left, far right */
    for (int y = SH * n / 16; y < SH * (n + 1) / 16; y++) {
        uint32_t *p = screen + y * SW; int a = 0, b = 0;
        if (y <= C[1] && y >= C[5] && C[1] - C[5] > .5f) { float t = (C[1] - y) / (C[1] - C[5]); a = (int)clamp(C[0] + (C[4] - C[0]) * t, 0, SW); b = (int)clamp(C[2] + (C[6] - C[2]) * t, 0, SW); }
        for (int x = 0; x < a; x++) p[x] = mix(p[x], 0xffe4dfdb, 112);
        for (int x = b; x < SW; x++) p[x] = mix(p[x], 0xffe4dfdb, 112);
    }
}
static void draw_scan(void)
{
    float C[8], X, Y, a = ease(0, .35f, (float)(T - patch.shown));
    int ok = corner(-1, -1, &C[0], &C[1]) & corner(1, -1, &C[2], &C[3]) & corner(-1, 1, &C[4], &C[5]) & corner(1, 1, &C[6], &C[7]);
    if (!ok) return;
    par(16, shade_rows, C);
    ship_place(&X, &Y);
    /* the beam: two edges of light, nothing more */
    int back = C[1] > Y;                         /* the patch is nearer than the ship */
    float *L = back ? C : C + 4;
    for (int i = 0; i < 2; i++) g_line(X + (i ? 12 : -12), Y + (back ? 8 : -6), L[2 * i], L[2 * i + 1], 1.3f, 0xffffffff, .85f * a);
    g_line(C[0], C[1], C[2], C[3], 1.6f, 0xffe5837d, a); g_line(C[4], C[5], C[6], C[7], 1.6f, 0xffe5837d, a);
    g_line(C[0], C[1], C[4], C[5], 1.6f, 0xffe5837d, a); g_line(C[2], C[3], C[6], C[7], 1.6f, 0xffe5837d, a);
    /* looking: the line sweeps up and down. Found: it runs along with the sound */
    float p = piece ? play_piece_at() : -1;
    if (patch.busy) {
        float t = fmodf((float)(T - patch.asked) * 1.8f, 2); t = t > 1 ? 2 - t : t;
        g_line(C[0] + (C[4] - C[0]) * t, C[1] + (C[5] - C[1]) * t, C[2] + (C[6] - C[2]) * t, C[3] + (C[7] - C[3]) * t, 2.4f, 0xffffffff, 1);
    } else if (p >= 0) {
        float x0 = C[0] + (C[2] - C[0]) * p, y0 = C[1], x1 = C[4] + (C[6] - C[4]) * p, y1 = C[5], h = y0 - y1;
        for (int i = 0; i < 3; i++) { float t = .2f + .3f * i; fly_glow(x0 + (x1 - x0) * t, y0 + (y1 - y0) * t, clamp(h * .42f, 26, 150), .55f); }
        g_line(x0, y0, x1, y1, 2, 0xfff0716a, .9f);
    }
}
static void draw_fetch(void)                     /* what was collected flies up into the ship */
{
    float t = (float)(T - fetch.at) / .7f, X, Y;
    if (t < 0 || t > 1) return;
    ship_place(&X, &Y);
    float k = t * t * (3 - 2 * t), x = fetch.x + (X - fetch.x) * k, y = fetch.y + (Y - fetch.y) * k - 60 * sinf(k * 3.14159f), w = fetch.w * (1 - k) + 5 * k, h = fetch.h * (1 - k) + 12 * k;
    g_rect((int)(x - w / 2), (int)(y - h / 2), (int)w, (int)h, 0xfffffdfb, .92f);
    g_rect((int)(x - w / 2), (int)(y - h / 2), 2, (int)h, 0xfff0716a, .9f); g_rect((int)(x + w / 2) - 2, (int)(y - h / 2), 2, (int)h, 0xfff0716a, .9f);
}

static void draw_label(int y0)
{
    float a = 1 - ease(.02f, .10f, eye.z);
    text_fit(y0, T_MID, INK_, a, title, 860);
    text_fit(y0 + 40, T_SMALL, FAINT, a, more, 860);
}

static void draw_shelf(int at, float slide)
{
    int n = sliver_count();
    g_fill(BONE);
    if (!n) { text_mid(330, T_MID, INK_, 1, "nothing aboard yet"); text_mid(376, T_SMALL, FAINT, 1, "inside a code, A stops the ship and scans"); return; }
    /* each stands where the ones before it end */
    float x = SW / 2; int w0; sliver_look(sliver_get(at), &w0); if (!w0) w0 = 30;
    for (int dir = 1; dir >= -1; dir -= 2) {
        x = SW / 2 + slide + dir * (w0 / 2.f + 34);
        for (int i = at + dir; i >= 0 && i < n && x > -240 && x < SW + 240; i += dir) {
            int w; const uint8_t *l = sliver_look(sliver_get(i), &w); int ww = w ? w * 7 / 10 : 20, hh = SLIVER_H_PX * 7 / 10;
            int X = (int)(dir > 0 ? x : x - ww), Y = 470 - hh;
            for (int yy = 0; yy < hh; yy++) for (int xx = 0; xx < ww; xx++) { int g = l ? l[yy * 10 / 7 * w + xx * 10 / 7] : 225; g_dot(X + xx, Y + yy, RGB((uint32_t)g * 0x10101u), .62f); }
            g_rect(X, 470, ww, 2, 0xffcfc6c5, .8f);
            for (int k = 0; k < 16; k++) g_rect(X + k / 2, 472 + k, ww - k, 1, 0xffb4a9ab, .30f * (1 - k / 16.f));
            x += dir * (ww + 30);
        }
    }
    Sliver *s = sliver_get(at); int w; const uint8_t *l = sliver_look(s, &w); if (!w) w = 30;
    float p = play_piece_at(), lift = 26 + 5 * sinf((float)T * 1.1f);
    int X = (int)(SW / 2 + slide * .4f) - w / 2, Y = (int)(470 - SLIVER_H_PX - lift);
    for (int k = 0; k < 26; k++) g_rect(X - 6 + k / 3, 468 + k, w + 12 - 2 * (k / 3), 1, 0xffaa9fa2, .30f * (1 - k / 26.f));
    for (int yy = 0; yy < SLIVER_H_PX; yy++) for (int xx = 0; xx < w; xx++) { int g = l ? l[yy * w + xx] : 225; g_dot(X + xx, Y + yy, RGB((uint32_t)g * 0x10101u), 1); }
    g_rect(X - 1, Y, 1, SLIVER_H_PX, 0xffffffff, 1); g_rect(X + w, Y, 3, SLIVER_H_PX, 0xffb0a5a8, .7f); g_rect(X, Y + SLIVER_H_PX, w + 3, 2, 0xffb0a5a8, .8f);
    if (p >= 0) { fly_glow(X + p * w, Y + SLIVER_H_PX / 2, 190, .7f); g_rect(X + (int)(p * w), Y, 2, SLIVER_H_PX, 0xfff0716a, .8f); }
    char b[80]; snprintf(b, sizeof(b), "%.2f s, %s", (double)s->frames / RATE, s->once ? "once" : "loop");
    text_fit(540, T_MID, INK_, 1, s->name, 900);
    text_mid(580, T_SMALL, FAINT, 1, b);
    snprintf(b, sizeof(b), "%d aboard", n); text_mid(34, T_SMALL, FAINT, 1, b);
    text_mid(660, T_MID, 0xffd9736d, 1, "START  bring it all home");
    text_mid(712, T_SMALL, INK_, .8f, "A hear     Y fly back to it     X twice: overboard     B fly on");
}

static const char *const HELP[][2] = {
    { "left stick", "fly. Scanning: move the light" }, { "right stick", "up falls in, down rises, sideways turns. Scanning: how big the light is" }, { "A", "stop and scan here. Again: collect it" }, { "B", "fly on. Then rise all the way out, then back to waiting" },
    { "up, down", "scanning: pick a knob" }, { "left, right", "scanning: turn it. Far out: other codes" }, { "X", "scanning: again, it's never quite the same" }, { "Y", "scanning: loop or once. Far out: stripes or squares" },
    { "R1, L1", "fall, rise" }, { "SELECT", "what's aboard, and bringing it home" }, { "L2, R2", "volume" }, { "START", "sound, air, light, leaving" } };
enum { M_AIR, M_OUT, M_ROUTE, M_DIM, M_HELP, M_LEAVE, M_COUNT };
static const int DIM_S[5] = { 0, 30, 60, 120, 300 };

static void draw_menu(int row)
{
    static const char *const OUT[OUT_COUNT] = { "automatic", "Brick speaker", "headphones, bottom", "USB dongle" };
    static const char *const AIR[4] = { "none", "faint", "cold", "colder" };
    static const char *const LABEL[M_COUNT] = { "the air", "sound goes to", "sound route, if it's silent", "dim the screen", "buttons", "leave" };
    g_fill(BONE);
    for (int i = 0; i < M_COUNT; i++) {
        char v[40] = "";
        if (i == M_AIR) snprintf(v, sizeof(v), "%s", AIR[set[SET_AIR]]);
        if (i == M_OUT) snprintf(v, sizeof(v), "%s", OUT[set[SET_OUT]]);
        if (i == M_ROUTE) snprintf(v, sizeof(v), "%s", set[SET_DIRECT] ? "direct" : "normal");
        if (i == M_DIM) { if (set[SET_DIM]) snprintf(v, sizeof(v), "after %d s", DIM_S[set[SET_DIM]]); else snprintf(v, sizeof(v), "never"); }
        int y = 180 + i * 66;
        if (i == row) g_disc(196, y + 17, 5, BLUSH, 1);
        g_text(222, y, T_MID, INK_, i == row ? 1 : .62f, LABEL[i]);
        g_text(820 - g_text_w(T_MID, v), y, T_MID, i == row ? 0xffd9736d : FAINT, 1, v);
    }
    int p, c; char b[80]; battery_read(&p, &c);
    if (p >= 0) snprintf(b, sizeof(b), "UNDERCODE %s     battery %d%%", VERSION, p); else snprintf(b, sizeof(b), "UNDERCODE %s", VERSION);
    text_mid(690, T_SMALL, FAINT, 1, b);
}
static void draw_home(const Voyage *v)           /* the findings become one strip, and the card is done */
{
    g_fill(BONE);
    if (!v->card) return;
    int all = v->state == V_HOME, to = all ? SW : CARD_X + (int)(CARD_W * v->done);
    for (int y = 0; y < SH; y++) { if (!all && (y < CARD_Y || y >= CARD_Y + CARD_H)) continue; for (int x = 0; x < to; x++) screen[y * SW + x] = mix(BONE, v->card[y * SW + x], all ? 256 : 235); }
    if (!all) { fly_glow(to, CARD_Y + CARD_H / 2, 230, .8f); g_rect(to, CARD_Y, 2, CARD_H, 0xfff0716a, .9f); text_mid(600, T_MID, INK_, 1, "bringing it home"); return; }
    float p = play_piece_at();
    if (p >= 0 && play_on()) { int x = CARD_X + (int)(p * CARD_W); fly_glow(x, CARD_Y + CARD_H / 2, 200, .6f); g_rect(x, CARD_Y, 2, CARD_H, 0xfff0716a, .8f); }
    char b[100]; snprintf(b, sizeof(b), "it's in voyages/voyage-%d     A hear, stop     B done", v->number);
    g_text(CARD_X, 724, T_SMALL, 0xffd9736d, 1, b);
}
static void draw_help(void)
{
    g_fill(BONE);
    int n = (int)(sizeof(HELP) / sizeof(HELP[0]));
    for (int i = 0; i < n; i++) { int y = 84 + i * 50; g_text(300 - g_text_w(T_MID, HELP[i][0]), y, T_MID, 0xffd9736d, 1, HELP[i][0]); g_text(330, y + 5, T_SMALL, INK_, 1, HELP[i][1]); }
    text_mid(712, T_SMALL, FAINT, 1, "B back");
}

/* ---------- */

int main(void)
{
    signal(SIGINT, on_signal); signal(SIGTERM, on_signal); signal(SIGHUP, on_signal);
    nlog_open("undercode-log.txt");
    nlog("UNDERCODE %s", VERSION);
    if (SDL_Init(SDL_INIT_VIDEO | SDL_INIT_GAMECONTROLLER | SDL_INIT_JOYSTICK) != 0) { nlog("SDL_Init: %s", SDL_GetError()); return 1; }
    SDL_Window *win = SDL_CreateWindow("UNDERCODE", SDL_WINDOWPOS_UNDEFINED, SDL_WINDOWPOS_UNDEFINED, SW, SH, SDL_WINDOW_FULLSCREEN_DESKTOP);
    if (!win) win = SDL_CreateWindow("UNDERCODE", 0, 0, SW, SH, 0);
    if (!win) { nlog("window: %s", SDL_GetError()); return 1; }
    SDL_ShowCursor(SDL_DISABLE);
    SDL_Renderer *ren = SDL_CreateRenderer(win, -1, SDL_RENDERER_ACCELERATED | SDL_RENDERER_PRESENTVSYNC);
    if (!ren) ren = SDL_CreateRenderer(win, -1, SDL_RENDERER_SOFTWARE);
    SDL_Texture *tex = ren ? SDL_CreateTexture(ren, SDL_PIXELFORMAT_ARGB8888, SDL_TEXTUREACCESS_STREAMING, SW, SH) : NULL;
    if (!tex) { nlog("screen: %s", SDL_GetError()); return 1; }
    int w, h;
    SDL_GetRendererOutputSize(ren, &w, &h);
    SDL_Rect to = { 0, 0, w, h };
    if (w * 3 > h * 4) to.w = h * 4 / 3; else to.h = w * 3 / 4;
    to.x = (w - to.w) / 2; to.y = (h - to.h) / 2;
    nlog("video driver %s, screen %d x %d", SDL_GetCurrentVideoDriver(), w, h);
    px = screen;
    in_start();

    static Scan scan;
    pthread_t wk;
    settings_read();
    codes_open();
    sliver_open();
    ground_start(); fly_start();
    world_free(&world);
    if (!(eng = voice_new())) return 1;
    scan_start();
    light_start();
    play_open(eng);
    play_out(set[SET_OUT], set[SET_DIRECT]);
    play_set_volume(set[SET_VOLUME]);
    int wk_on = pthread_create(&wk, NULL, worker, NULL) == 0;

    T = now();
    double was = T, touched = T, changed = 0, leave_at = -100, drop_at = -100, stat = T, busy = 0, slow = 0, cost = .010, moved_at = T;
    int back_to = AT_WAIT, row = 0, dimmed = 0, frames = 0, coarse = 0, have_land = 0, shelf_at = 0, warned = 0, menu_from = AT_WAIT;
    float slide = 0; Voyage voy; memset(&voy, 0, sizeof(voy)); Eye seen; memset(&seen, 0, sizeof(seen));
    if (!codes_count()) hint_until = 0;
    while (!stop) {
        SDL_Event e;
        while (SDL_PollEvent(&e)) {
            if (e.type == SDL_QUIT) stop = 1;
            else if (e.type == SDL_AUDIODEVICEREMOVED && !e.adevice.iscapture) play_removed(e.adevice.which);
            else in_event(&e);
        }
        T = now();
        float dt = clamp((float)(T - was), .001f, .06f);
        was = T;
        while (scan_next(&scan)) {               /* fed, whatever it was doing */
            if (mode == AT_HOME) { say("wait, it's landing"); break; }
            quiet(); air_on = 0; play_sleep();
            code_at = codes_add(scan.code);
            nlog(code_at >= 0 ? "fed" : "fed, but NOT kept");
            enter(scan.code, -1);
            have_land = 0;
            if (code_at < 0) { code_at = 0; say("the card is full: this one won't be remembered"); }
            else if (scan.torn) say("some letters were lost, scan it again");
            hint_until = T + 9; touched = T;
        }

        /* ---- the hands */
        int hit[B_COUNT], any = 0;
        for (int i = 0; i < B_COUNT; i++) { hit[i] = in_pressed(i); any |= hit[i] || in_held(i); }
        float lx, ly, rx, ry;
        in_stick(0, &lx, &ly); in_stick(1, &rx, &ry);
        if (lx != 0 || ly != 0 || rx != 0 || ry != 0) any = 1;
        if (any) { touched = T; if (dimmed) memset(hit, 0, sizeof(hit)); }
        static double vol_again;
        int vb = hit[B_R2] - hit[B_L2];
        if (vb) vol_again = T + .4; else if ((in_held(B_R2) || in_held(B_L2)) && T > vol_again) { vb = in_held(B_R2) ? 1 : -1; vol_again = T + .08; }
        int vk = volkeys_poll(T);
        if (play_on_dongle()) vb += vk;
        if (vb) { set[SET_VOLUME] = play_volume(vb); vol_until = T + 1.4; changed = T + 2; }
        if (hit[B_MENU]) { if (T - leave_at < 3) stop = 1; leave_at = T; say("MENU again to leave"); }

        int here = mode;
        if (here == AT_WAIT) {
            if ((hit[B_A] || hit[B_LEFT] || hit[B_RIGHT]) && codes_count()) { code_at = hit[B_LEFT] ? codes_count() - 1 : 0; enter(codes_get(code_at), -1); have_land = 0; hint_until = T + 9; }
        } else if (here == AT_WORLD) {
            float fall = clamp(-ry + in_held(B_R1) - in_held(B_L1), -1, 1), wide = fly_wide(eye.z), c = cosf(eye.a), s = sinf(eye.a);
            static int rising;
            if (fall == 0 && lx == 0 && ly == 0) calm = 0;
            if (hit[B_B]) {
                if (eye.z > .03f) rising = 1;
                else { mode = AT_WAIT; born = T; air(0, 0, 0); world_free(&world); ground_new(&world); job_none(); }
            }
            if (fall != 0 || lx != 0 || ly != 0) { if (fall != 0) rising = 0; }
            if (rising) { fall = -1.5f; if (eye.z < .004f) rising = 0; }
            /* everything has some weight */
            float soft = 1 - expf(-dt * 5.5f), fw = (lx * c - ly * s) * wide * .62f, gw = (lx * s + ly * c) * wide * .62f;
            vx += (fw - vx) * soft; vy += (gw - vy) * soft; vz += (fall * .17f - vz) * soft; va += (rx * .9f * ease(.05f, .25f, eye.z) - va) * soft;
            eye.x += vx * dt; eye.y += vy * dt; eye.z += vz * dt; eye.a += va * dt;
            if (eye.z < 0) { eye.z = 0; if (vz < 0) vz = 0; }
            if (eye.z > 1) { eye.z = 1; if (vz > 0) vz = 0; }
            eye.x = clamp(eye.x, -world.w / 2 - 1.5f, world.w / 2 + 1.5f); eye.y = clamp(eye.y, -world.h / 2 - 1.5f, world.h / 2 + 1.5f);
            if (eye.z < .14f) {                  /* far out it straightens itself */
                float k = 1 - expf(-dt * 3 * (1 - eye.z / .14f)), up = roundf(eye.a / 6.2831853f) * 6.2831853f;
                eye.a += (up - eye.a) * k;
                if (lx == 0 && ly == 0 && eye.z < .05f && fall <= 0) { eye.x -= eye.x * k; eye.y -= eye.y * k; }
            }
            eye.ground += (ground_near(&eye) - eye.ground) * (1 - expf(-dt * 3.2f));

            float go = clamp(hypotf(vx, vy) / wide * 1.6f + fabsf(vz) * 3, 0, 1);
            bank += (clamp(lx * .32f + rx * .30f * ease(.05f, .25f, eye.z), -.5f, .5f) - bank) * soft;
            ship_y += (468 - 10 * clamp(-ly, -1, 1) - ship_y) * soft;
            if (mode == AT_WORLD) air(ease(.004f, .16f, eye.z), eye.z, go);
            if (hit[B_A] && T - born > .9) {
                if (!mother) say("still opening, try again");
                else {
                    mode = AT_SCAN; vx = vy = vz = va = 0; rising = 0; once = 0;
                    if (patch.w <= 0) { patch.w = .24f; patch.h = .17f; }
                    patch.x = 0; patch.y = .24f; patch.roll = 0; patch.shown = T; patch.rested = T; patch.stale = 1; patch.busy = 0;
                    air(0, eye.z, 0);
                }
            }
            int side = hit[B_RIGHT] - hit[B_LEFT];
            if (side && eye.z <= .05f && codes_count() > 1) { code_at = (code_at + side + codes_count()) % codes_count(); air(0, 0, 0); enter(codes_get(code_at), -1); have_land = 0; }
            if (hit[B_Y] && eye.z < .12f && T - born > .3 && mode == AT_WORLD) {
                if (world.can_stripe) { char keep[CODE_MAX]; snprintf(keep, sizeof(keep), "%s", world.code); air(0, 0, 0); enter(keep, !world.body); have_land = 0; }
                else say("this one only comes in squares");
            }
            if (hit[B_SELECT] && mode == AT_WORLD) { back_to = AT_WORLD; vx = vy = vz = va = 0; air(0, 0, 0); shelf_at = 0; mode = AT_SHELF; }
        } else if (here == AT_SCAN) {
            /* the light: left stick moves it, right stick sizes it */
            float x = patch.x, y = patch.y, pw = patch.w, ph = patch.h;
            patch.x += lx * dt * .55f; patch.y -= ly * dt * .5f;
            patch.w *= expf(rx * dt * 1.5f); patch.h *= expf(-ry * dt * 1.5f);
            patch.w = clamp(patch.w, .03f, .8f); patch.h = clamp(patch.h, .03f, .5f);
            patch.x = clamp(patch.x, -.44f, .44f); patch.y = clamp(patch.y, -.18f, .62f);
            int moved = x != patch.x || y != patch.y || pw != patch.w || ph != patch.h;
            if (moved) { patch.rested = T; patch.stale = 1; }
            bank += (0 - bank) * (1 - expf(-dt * 4)); ship_y += (468 - ship_y) * (1 - expf(-dt * 4));
            int turn = hit[B_RIGHT] - hit[B_LEFT];
            knob = (knob + hit[B_DOWN] - hit[B_UP] + hit[B_R1] - hit[B_L1] + KNOBS) % KNOBS;
            if (turn) {
                static const int LO[KNOBS] = { PITCH_LO, -4, 0, 0, -5, 0 }, HI[KNOBS] = { PITCH_HI, 4, 4, 5, 5, 5 };
                int *k[KNOBS] = { &pitch, &size_, &set[SET_TIME], &shape.echo, &shape.light, &shape.crush }, was_k = *k[knob];
                *k[knob] = (int)clamp((float)(was_k + turn), LO[knob], HI[knob]);
                if (*k[knob] == was_k) turn = 0; else changed = T + 2;
            }
            if (hit[B_X]) patch.roll++;
            if (turn || hit[B_X]) { patch.stale = 1; patch.rested = T - .1; }
            if (hit[B_Y]) { once = !once; if (piece) play_edges(0, piece_n, once ? 1 : 2); }
            /* the sound belongs to the place: move away and it's gone */
            if (patch.stale && piece && moved) quiet();
            if (patch.stale && T - patch.rested > .22) ask_scan();
            if (hit[B_A]) {
                if (!piece || patch.stale || patch.busy) say("still listening");
                else if (sliver_count() >= VOYAGE_MOST) say("the hold is full. SELECT, then START brings it home");
                else {
                    static Sliver s; int x0, x1, y0, y1; memset(&s, 0, sizeof(s)); patch_box(&x0, &x1, &y0, &y1);
                    s.once = once; s.body = world.body; s.pitch = pitch; s.size = size_; s.at = ear(); s.code = world.code;
                    if (sliver_keep(&s, title, piece, 0, piece_n, land, x0, x1, y0, y1)) {
                        fetch.at = T; fetch.x = (x0 + x1) * .5f; fetch.y = (y0 + y1) * .5f; fetch.w = x1 - x0; fetch.h = y1 - y0;
                        say("aboard: %d", sliver_count()); nlog("collected, %.2f s", s.frames / (double)RATE);
                    } else say("couldn't keep it: %s", errno ? strerror(errno) : "no room");
                }
            }
            if (hit[B_B] || hit[B_SELECT]) {
                job_none(); patch.busy = patch.stale = 0;
                quiet(); mode = AT_WORLD;
                if (hit[B_SELECT]) { back_to = AT_WORLD; shelf_at = 0; play_sleep(); mode = AT_SHELF; hit[B_SELECT] = 0; }
                else if (eye.z < .01f) play_sleep();
            }
        } else if (here == AT_SHELF) {
            int step = hit[B_RIGHT] - hit[B_LEFT] + hit[B_R1] - hit[B_L1], n = sliver_count();
            static double st_again;
            if (lx > .4f || lx < -.4f) { if (T > st_again) { step += lx > 0 ? 1 : -1; st_again = T + .3; } } else st_again = 0;
            if (step && n) { int k = (int)clamp((float)(shelf_at + step), 0, (float)n - 1); if (k != shelf_at) { slide = (k - shelf_at) * 120.f; shelf_at = k; play_piece(NULL, 0); play_sleep(); drop_at = -100; } }
            slide -= slide * (1 - expf(-dt * 9));
            Sliver *s = sliver_get(shelf_at);
            if (hit[B_A] && s) {
                if (play_piece_at() >= 0 && play_on()) { play_piece(NULL, 0); play_sleep(); }
                else { int m; float *o = sliver_sound(s, &m); if (o) { play_piece(o, m); play_edges(0, m, s->once ? 1 : 2); play_wake(); free(o); } else say("its WAV is gone"); }
            }
            if (hit[B_Y] && s) {
                Sliver k = *s; char keep[CODE_MAX]; snprintf(keep, sizeof(keep), "%s", s->code);
                play_piece(NULL, 0); play_sleep();
                pitch = k.pitch; size_ = k.size;
                enter(keep, k.body); code_at = codes_add(keep); if (code_at < 0) code_at = 0;
                eye.x = k.at.x; eye.y = k.at.y; eye.z = k.at.z; eye.a = k.at.a; eye.ground = ground_near(&eye);
                have_land = 0; here = mode;
            }
            if (hit[B_X] && s) {
                if (T - drop_at < 3) { play_piece(NULL, 0); play_sleep(); say(sliver_drop(shelf_at) ? "gone" : "couldn't throw it away"); if (shelf_at >= sliver_count()) shelf_at = sliver_count() ? sliver_count() - 1 : 0; drop_at = -100; }
                else { drop_at = T; say("X again throws it away"); }
            }
            if (hit[B_B] || hit[B_SELECT]) { play_piece(NULL, 0); play_sleep(); air_on = 0; mode = back_to; }
            if (hit[B_START] && n) {
                play_piece(NULL, 0); play_sleep(); hit[B_START] = 0;
                if (voyage_start()) { mode = AT_HOME; nlog("bringing home %d", sliver_count()); } else { voyage_look(&voy); say("couldn't: %s", voy.why); voyage_end(); }
            }
        } else if (here == AT_MENU) {
            row = (row + hit[B_DOWN] - hit[B_UP] + M_COUNT) % M_COUNT;
            int turn = hit[B_RIGHT] - hit[B_LEFT] + hit[B_A], i = row == M_AIR ? SET_AIR : row == M_OUT ? SET_OUT : row == M_ROUTE ? SET_DIRECT : row == M_DIM ? SET_DIM : -1;
            if (turn && i >= 0) { int all = SET[i].hi + 1; set[i] = (set[i] + turn + all) % all; play_out(set[SET_OUT], set[SET_DIRECT]); changed = T + 1; }
            if (hit[B_A] && row == M_HELP) mode = AT_HELP;
            if (hit[B_A] && row == M_LEAVE) stop = 1;
            if (hit[B_B] || hit[B_START]) { mode = menu_from; hit[B_START] = 0; }
        } else if (here == AT_HOME) {
            int was_state = voy.state;
            voyage_look(&voy);
            if (voy.state == V_HOME && was_state != V_HOME) { sliver_landed(voy.count); nlog("home: voyage-%d, %.0f s", voy.number, voy.mix_n / (double)RATE); play_piece(voy.mix, voy.mix_n); play_edges(0, voy.mix_n, 1); play_wake(); }
            if (voy.state == V_HOME) {
                if (hit[B_A]) { if (play_on() && play_piece_at() >= 0) { play_piece(NULL, 0); play_sleep(); } else { play_piece(voy.mix, voy.mix_n); play_edges(0, voy.mix_n, 1); play_wake(); } }
                if (hit[B_B] || hit[B_START]) { play_piece(NULL, 0); play_sleep(); voyage_end(); memset(&voy, 0, sizeof(voy)); mode = back_to; hit[B_START] = 0; }
            }
            if (voy.state == V_FAILED) { say("%s. Everything is still aboard", voy.why); voyage_end(); memset(&voy, 0, sizeof(voy)); mode = AT_SHELF; }
        } else if (hit[B_B] || hit[B_A] || hit[B_START]) { mode = AT_MENU; hit[B_START] = 0; }
        if (hit[B_START] && ((here == AT_WAIT && mode == here) || (here == AT_WORLD && mode == here))) { menu_from = here; air(0, 0, 0); mode = AT_MENU; row = 0; }
        if (hit[B_SELECT] && here == AT_WAIT) { back_to = AT_WAIT; shelf_at = 0; mode = AT_SHELF; }

        /* ---- what was being made */
        int what, n; float *o = job_done(&what, &n);
        if (o && what == J_MOTHER) mother = o;
        else if (o && what == J_SCAN && mode == AT_SCAN) { patch.busy = 0; if (patch.stale) free(o); else { free(piece); piece = o; piece_n = n; play_piece(piece, n); play_edges(0, n, once ? 1 : 2); play_wake(); } }
        else free(o);
        play_tick(T);
        if (play_lost()) { air_on = 0; quiet(); calm = 1; if (mode == AT_SCAN) mode = AT_WORLD; say("unplugged, so it went quiet"); }     /* never suddenly out loud */
        if (piece && mode == AT_SCAN && !play_on() && !warned) { warned = 1; say("%s. START: sound goes to", play_where()[0] ? play_where() : "no sound"); }
        if (play_on()) warned = 0;
        if (changed && T > changed) { settings_write(); changed = 0; }
        int rest = set[SET_DIM] && T - touched > DIM_S[set[SET_DIM]];
        if (rest != dimmed) { dimmed = rest; light_set(rest ? LIGHT_DIM : LIGHT_ON); }

        /* ---- the picture */
        double t0 = now_s();
        if (mode == AT_WAIT) {
            ScanInfo si; memset(&si, 0, sizeof(si)); scan_info(&si);
            draw_slit((float)fmod(T, 1000), 0, si.found);
            text_mid(690, T_SMALL, FAINT, ease(1.5f, 3, (float)(T - born)), si.found ? "feed it a code" : codes_count() ? "plug in the scanner, or A for the last one" : "plug in the scanner");
        } else if (mode == AT_WORLD || mode == AT_SCAN) {
            Eye v = eye;
            float wide = fly_wide(eye.z);
            int same = have_land && fabsf(v.x - seen.x) < wide * .0004f && fabsf(v.y - seen.y) < wide * .0004f && fabsf(v.z - seen.z) < .00004f && fabsf(v.a - seen.a) < .0003f && fabsf(v.ground - seen.ground) < wide * .0004f;
            if (!same) moved_at = T;
            if (!same || have_land < 2) {
                int c = coarse && T - moved_at < .15;
                ground_frame();
                px = land;
                fly_draw(&v, c);
                px = screen;
                int left = fly_missing() ? ground_work(t0 + .017, 1) : 0;
                have_land = !left && !fly_missing() && !c ? 2 : 1;
                seen = v;
                double d = now_s() - t0;
                cost += (d - cost) * .06;
                if (!coarse && cost > .022) { coarse = 1; cost = .014; } else if (coarse && cost < .009) { coarse = 0; cost = .015; }
            }
            float open = mode == AT_WORLD ? (float)(T - born) / .95f : 1;
            if (open < 1) draw_slit(0, .002f + open * open * 1.25f, 1);
            else {
                memcpy(screen, land, sizeof(screen));
                draw_life(); if (mode == AT_WORLD) draw_crumbs(); else draw_scan();
                draw_ship(mode == AT_SCAN ? .5f + .3f * sinf((float)T * 5) : T - fetch.at < 1 ? 1 : 0); draw_fetch(); draw_hold();
            }
            if (mode == AT_WORLD) {
                draw_label(640);
                if (T < hint_until && T - born > 1.2) text_mid(724, T_SMALL, FAINT, clamp((float)(hint_until - T), 0, 1) * (1 - ease(.02f, .1f, eye.z)), "left stick flies     right stick falls in");
                if (eye.z > .13f && T - born < 40 && !sliver_count()) text_mid(724, T_SMALL, INK_, .8f * ease(.13f, .2f, eye.z), "A stops the ship and scans");
            } else {
                static const char *const LEN[9] = { "specks", "tiny", "short", "shorter", "plain", "longer", "long", "smears", "fog" }, *const NAME[KNOBS] = { "note", "grains", "time", "echo", "light", "crush" };
                char b[40]; int oct = pitch >= 0 ? pitch / 7 : -((6 - pitch) / 7);
                g_rect(0, 646, SW, 122, BONE, .88f);
                for (int i = 0; i < KNOBS; i++) {
                    int x = 112 + i * 160, on = i == knob;
                    if (i == K_NOTE) { if (oct) snprintf(b, sizeof(b), "%s  %+d", voice_pitch_name(pitch), oct); else snprintf(b, sizeof(b), "%s", voice_pitch_name(pitch)); }
                    else if (i == K_GRAIN) snprintf(b, sizeof(b), "%s", LEN[size_ + 4]);
                    else if (i == K_TIME) snprintf(b, sizeof(b), "%.2f s", (double)patch_s());
                    else if (i == K_LIGHT) { if (shape.light) snprintf(b, sizeof(b), "%s %d", shape.light < 0 ? "dark" : "thin", abs(shape.light)); else snprintf(b, sizeof(b), "plain"); }
                    else { int v2 = i == K_ECHO ? shape.echo : shape.crush; if (v2) snprintf(b, sizeof(b), "%d", v2); else snprintf(b, sizeof(b), "none"); }
                    g_text(x - g_text_w(T_SMALL, NAME[i]) / 2, 654, T_SMALL, on ? 0xffd9736d : FAINT, 1, NAME[i]);
                    g_text(x - g_text_w(T_MID, b) / 2, 678, T_MID, on ? 0xffd9736d : INK_, 1, b);
                }
                char q[120]; snprintf(q, sizeof(q), "sticks: move, size     D-pad: knobs     X again     Y %s     A collect     B fly on", once ? "once" : "loop");
                text_mid(728, T_SMALL, INK_, .85f, q);
            }
        } else if (mode == AT_SHELF) draw_shelf(shelf_at, slide);
        else if (mode == AT_MENU) draw_menu(row);
        else if (mode == AT_HOME) draw_home(&voy);
        else draw_help();
        if (T < said_until) {
            float a = clamp((float)(said_until - T) * 2, 0, 1); int tw = g_text_w(T_MID, said);
            g_rect((SW - tw) / 2 - 26, 22, tw + 52, 52, 0xfffffdfb, .9f * a);
            text_mid(32, T_MID, INK_, a, said);
        }
        if (T < vol_until) { float a = clamp((float)(vol_until - T) * 2, 0, 1); g_rect(SW / 2 - 100, 12, 200, 3, FAINT, .5f * a); g_rect(SW / 2 - 100, 12, 10 * set[SET_VOLUME], 3, 0xffee7f78, a); }
        double d = now_s() - t0;
        busy += d; frames++; if (d > slow) slow = d;
        SDL_UpdateTexture(tex, NULL, screen, SW * 4);
        SDL_RenderClear(ren); SDL_RenderCopy(ren, tex, NULL, &to); SDL_RenderPresent(ren);
        if (T - stat > 20) { nlog("screen: %.0f a second, %.1f ms of work each, slowest %.0f ms%s, depth %.2f", frames / (T - stat), busy * 1000 / frames, slow * 1000, coarse ? ", coarse" : "", (double)eye.z); stat = T; busy = slow = 0; frames = 0; }
        /* 30 pictures a second at most, fewer when it only breathes: easy on the battery */
        double left = (dimmed ? .1 : mode == AT_WAIT ? .05 : mode >= AT_SHELF && mode != AT_HOME && !play_on() && fabsf(slide) < 1 ? .05 : .033) - (now() - T);
        SDL_Delay(left > .002 ? (Uint32)(left * 1000) : 1);
    }
    settings_write();
    play_close();
    voyage_look(&voy); voyage_end();             /* in the middle of landing? Finish it */
    if (voy.state == V_BUSY) nlog("left while it was landing");
    light_back();
    scan_stop();
    job_none();
    pthread_mutex_lock(&jl); jquit = 1; pthread_cond_signal(&jgo); pthread_mutex_unlock(&jl);
    if (wk_on) pthread_join(wk, NULL);
    voice_free(eng); free(mother); free(piece); world_free(&world);
    in_stop();
    nlog("closed");
    nlog_close();
    SDL_Quit();
    return 0;
}
