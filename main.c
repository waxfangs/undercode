/* UNDERCODE - scan a code, fall into it, play what's there, carve pieces out.
 * world.c is the place, fly.c the eye, voice.c the sound, play.c the sound card, sliver.c the pieces.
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
#include "world.h"

static uint32_t screen[SW * SH], land[SW * SH];
static volatile sig_atomic_t stop;
static void on_signal(int s) { (void)s; stop = 1; }
static double now(void) { return (double)SDL_GetPerformanceCounter() / (double)SDL_GetPerformanceFrequency(); }
static float clamp(float x, float a, float b) { return x < a ? a : x > b ? b : x; }
static float ease(float a, float b, float x) { x = clamp((x - a) / (b - a), 0, 1); return x * x * (3 - 2 * x); }

/* ---------- settings.txt ---------- */

enum { SET_OUT, SET_DIRECT, SET_VOLUME, SET_DIM, SET_TIME, SETS };
static const struct { const char *name; int lo, hi, first; } SET[SETS] = { { "output", 0, OUT_COUNT - 1, 0 }, { "direct", 0, 1, 0 }, { "volume", 0, 20, 10 }, { "dim_after", 0, 4, 2 }, { "carve_time", 0, 4, 2 } };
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

static const int TIME_S[5] = { 1, 2, 4, 8, 16 };
enum { J_MOTHER = 1, J_CARVE };
typedef struct { int what, body, pitch, size, seconds; Ear at; const float *mother; char code[CODE_MAX]; } Job;
static pthread_mutex_t jl = PTHREAD_MUTEX_INITIALIZER;
static pthread_cond_t jgo = PTHREAD_COND_INITIALIZER, jover = PTHREAD_COND_INITIALIZER;
static Job jwant; static int jnew, jbusy, jquit, jout_what, jout_n; static float *jout;
static volatile int jdrop;

static float *carve(const World *w, const Job *j, int *n)        /* flies along the line across the screen, listening closely */
{
    int N = j->seconds * RATE, warm = RATE / 2, all = warm + LEAD + N;
    Engine *e = voice_new();
    float *o = malloc((size_t)all * 2 * sizeof(float));
    if (!e || !o) { voice_free(e); free(o); return NULL; }
    float wide = fly_wide(j->at.z), c = cosf(j->at.a), s = sinf(j->at.a);
    voice_world(e, w, j->mother);
    voice_shape(e, j->pitch, j->size);
    voice_narrow(e, .30f);
    voice_seed(e, w->seed ^ (uint32_t)(int32_t)(j->at.x * 977) ^ (uint32_t)(int32_t)(j->at.y * 1361));
    for (int i = 0; i < all && !jdrop; i += 480) {
        float d = clamp((float)(i - warm - LEAD) / N, 0, 1) - .5f;
        Ear at = { j->at.x + c * d * wide, j->at.y + s * d * wide, j->at.z, j->at.a };
        voice_ear(e, 0, &at, 1);
        if (!i) voice_jump(e, 0);
        voice_run(e, o + 2 * i, all - i < 480 ? all - i : 480);
    }
    voice_free(e);
    if (jdrop) { free(o); return NULL; }
    memmove(o, o + 2 * warm, (size_t)(LEAD + N) * 2 * sizeof(float));
    *n = N;
    return o;
}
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
        float *o = j.what == J_MOTHER ? voice_mother(&w) : carve(&w, &j, &n);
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

enum { AT_WAIT, AT_WORLD, AT_CARVE, AT_SHELF, AT_MENU, AT_HELP };
static World world;
static Engine *eng;
static float *mother;
static int calm;                                 /* it went quiet by itself: not a sound until the sticks are let go */
static int mode = AT_WAIT, code_at = -1, pitch, size_, awake, body = -1;
static Eye eye;
static float vx, vy, vz, va;                     /* gliding */
static double T, born, hint_until, said_until, shape_until, vol_until;
static char title[80], more[100], said[90];
static struct { int on; Ear at; float ground; double since; } cloud[CLOUDS];
static struct { float x, y, h, k, life; } spark[64]; static int spark_at;
static float *piece; static int piece_n, once; static float edge0 = .25f, edge1 = .75f;
static int carving;                              /* a piece is on its way */
static Ear carve_from;

static void say(const char *fmt, ...) __attribute__((format(printf, 1, 2)));
static void say(const char *fmt, ...) { va_list a; va_start(a, fmt); vsnprintf(said, sizeof(said), fmt, a); va_end(a); said_until = T + 3.2; }
static Ear ear(void) { return (Ear){ eye.x, eye.y, eye.z, eye.a }; }

static void clouds_off(void) { for (int i = 0; i < CLOUDS; i++) if (cloud[i].on) { cloud[i].on = 0; Ear a = cloud[i].at; play_lock(); voice_ear(eng, i + 1, &a, 0); play_unlock(); } }
static void hush(void) { clouds_off(); if (awake) { awake = 0; Ear a = ear(); play_lock(); voice_ear(eng, 0, &a, 0); play_unlock(); } play_sleep(); }

/* the place holds its breath (carving, the shelf), and carries on after */
static void hold_breath(void) { play_lock(); for (int i = 0; i <= CLOUDS; i++) { Ear a = i ? cloud[i - 1].at : ear(); voice_ear(eng, i, &a, 0); } play_unlock(); }
static void breathe(void)
{
    int any = awake;
    play_lock();
    for (int i = 0; i <= CLOUDS; i++) if (i ? cloud[i - 1].on : awake) { Ear a = i ? cloud[i - 1].at : ear(); voice_ear(eng, i, &a, i ? .8f : 1); any = 1; }
    play_unlock();
    if (any) play_wake(); else play_sleep();
}

static void enter(const char *code, int as)      /* a new place */
{
    static Job j;
    job_none();
    play_lock(); voice_world(eng, NULL, NULL); play_unlock();
    free(mother); mother = NULL;
    for (int i = 0; i < CLOUDS; i++) cloud[i].on = 0;
    awake = 0;
    play_forget();
    world_free(&world);
    world_make(&world, code, as);
    ground_new(&world);
    memset(&eye, 0, sizeof(eye)); memset(spark, 0, sizeof(spark));
    vx = vy = vz = va = 0;
    codes_about(code, title, sizeof(title), more, sizeof(more));
    j.what = J_MOTHER; j.body = world.body; snprintf(j.code, sizeof(j.code), "%s", code);
    job(&j);
    play_lock(); voice_world(eng, &world, NULL); voice_shape(eng, pitch, size_); play_unlock();
    born = T; mode = AT_WORLD; body = world.body;
}
static void wake(void)
{
    if (!awake) { Ear a = ear(); awake = 1; play_lock(); voice_ear(eng, 0, &a, 1); voice_jump(eng, 0); play_unlock(); }
    play_wake();
}
static float ground_near(const Eye *e)
{
    float g = 0, r = fly_wide(e->z) * .05f;
    for (int i = 0; i < 9; i++) g += world_height(&world, e->x + (i % 3 - 1) * r, e->y + (i / 3 - 1) * r, r);
    return g / 9 * ease(.12f, .4f, e->z);
}
static void ask_piece(void)
{
    static Job j;
    j.what = J_CARVE; j.body = world.body; j.pitch = pitch; j.size = size_; j.seconds = TIME_S[set[SET_TIME]]; j.at = carve_from; j.mother = mother;
    snprintf(j.code, sizeof(j.code), "%s", world.code);
    carving = 1;
    job(&j);
}
static void edges(void) { if (piece) play_edges((int)(edge0 * piece_n), (int)(edge1 * piece_n), once); }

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

static void draw_life(float dt)                  /* pink where it sounds, and nowhere else */
{
    Spark s; float sx, sy, sz;
    while (voice_spark(eng, &s)) {
        int i = spark_at++ % 64;
        spark[i].x = s.x; spark[i].y = s.y; spark[i].k = s.k; spark[i].life = 1;
        spark[i].h = world_height(&world, s.x, s.y, fly_wide(eye.z) * .004f);
    }
    float loud = play_on() && set[SET_VOLUME] ? 1 : .0f;
    if (awake && loud > 0) {                     /* the tone glows all along the line it's read from */
        float tone = 1 - ease(.17f, .52f, eye.z);
        if (tone > .02f) { float b = .75f + .25f * sinf((float)T * 1.7f); fly_glow(SW / 2, 350 + 80 * eye.z, 470, .62f * tone * b * ease(0, .8f, (float)(T - born))); }
    }
    for (int i = 0; i < 64; i++) {
        if (spark[i].life <= 0) continue;
        spark[i].life -= dt * (1.1f + 2.4f * eye.z);
        if (spark[i].life <= 0 || !fly_where(&eye, spark[i].x, spark[i].y, spark[i].h, &sx, &sy, &sz)) continue;
        float l = spark[i].life * spark[i].life, r = clamp((40 + 46 * (1 - eye.z)) * sz * fly_wide(eye.z) / SW, 10, 130);
        fly_glow(sx, sy, r, 1.05f * l * spark[i].k);
        if (eye.z > .3f) { float up = (1 - spark[i].life) * 62; g_disc(sx + 4 * sinf(up * .1f + i), sy - up, 1.3f + 1.6f * l, 0xfffff4f1, l * .95f); }
    }
    for (int i = 0; i < CLOUDS; i++) {
        if (!cloud[i].on || !fly_where(&eye, cloud[i].at.x, cloud[i].at.y, cloud[i].ground, &sx, &sy, &sz)) continue;
        float r = clamp(fly_wide(cloud[i].at.z) * .16f * sz, 7, 210), b = .5f + .5f * sinf((float)(T - cloud[i].since) * 1.3f);
        fly_glow(sx, sy, r * 1.5f + 8, .34f + .22f * b);
        for (int k = 0; k < 7; k++) { float u = (float)T * .22f * (k & 1 ? 1 : -1) + k * .9f, q = r * (.8f + .12f * sinf(u * 3 + k)); g_disc(sx + q * cosf(u), sy + q * .55f * sinf(u) - 6, 2.6f, BLUSH, .9f); }
    }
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
    if (!n) { text_mid(330, T_MID, INK_, 1, "no slivers yet"); text_mid(376, T_SMALL, FAINT, 1, "inside a code, X carves one out"); return; }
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
    text_mid(706, T_SMALL, FAINT, 1, "A hear     Y fly back to it     X twice: throw away     B back");
}

static const char *const HELP[][2] = {
    { "left stick", "fly" }, { "right stick", "up falls in, down rises, sideways turns" }, { "R1, L1", "fall in, rise" }, { "A", "leave a cloud singing here, or take it back" },
    { "X", "carve a piece out" }, { "Y", "deep: keep the last minute you played. Far out: stripes, squares" }, { "up, down", "the note" }, { "left, right", "far out: other codes. Deep: shorter, longer grains" },
    { "B", "rise all the way out, then quiet, then back to waiting" }, { "SELECT", "your slivers" }, { "L2, R2", "volume" }, { "START", "sound, light, leaving" } };
enum { M_OUT, M_ROUTE, M_DIM, M_HELP, M_LEAVE, M_COUNT };
static const int DIM_S[5] = { 0, 30, 60, 120, 300 };

static void draw_menu(int row)
{
    static const char *const OUT[OUT_COUNT] = { "automatic", "Brick speaker", "headphones, bottom", "USB dongle" };
    static const char *const LABEL[M_COUNT] = { "sound goes to", "sound route, if it's silent", "dim the screen", "buttons", "leave" };
    g_fill(BONE);
    for (int i = 0; i < M_COUNT; i++) {
        char v[40] = "";
        if (i == M_OUT) snprintf(v, sizeof(v), "%s", OUT[set[SET_OUT]]);
        if (i == M_ROUTE) snprintf(v, sizeof(v), "%s", set[SET_DIRECT] ? "direct" : "normal");
        if (i == M_DIM) { if (set[SET_DIM]) snprintf(v, sizeof(v), "after %d s", DIM_S[set[SET_DIM]]); else snprintf(v, sizeof(v), "never"); }
        int y = 210 + i * 66;
        if (i == row) g_disc(196, y + 17, 5, BLUSH, 1);
        g_text(222, y, T_MID, INK_, i == row ? 1 : .62f, LABEL[i]);
        g_text(820 - g_text_w(T_MID, v), y, T_MID, i == row ? 0xffd9736d : FAINT, 1, v);
    }
    int p, c; char b[80]; battery_read(&p, &c);
    if (p >= 0) snprintf(b, sizeof(b), "UNDERCODE %s     battery %d%%", VERSION, p); else snprintf(b, sizeof(b), "UNDERCODE %s", VERSION);
    text_mid(690, T_SMALL, FAINT, 1, b);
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
    float slide = 0; Eye seen; memset(&seen, 0, sizeof(seen));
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
            play_piece(NULL, 0); free(piece); piece = NULL; carving = 0;
            play_sleep();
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
                else if (awake) { hush(); say("quiet"); }
                else { mode = AT_WAIT; born = T; world_free(&world); ground_new(&world); job_none(); }
            }
            if (fall != 0 || lx != 0 || ly != 0) { if (T - born > .5 && !calm && (!awake || !play_on())) wake(); if (fall != 0) rising = 0; }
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

            if (hit[B_A]) {
                int near = -1, spare = -1; float best = 1e9f;
                for (int i = 0; i < CLOUDS; i++) {
                    if (!cloud[i].on) { if (spare < 0) spare = i; continue; }
                    float d = hypotf(cloud[i].at.x - eye.x, cloud[i].at.y - eye.y) / wide;
                    if (d < .14f && fabsf(cloud[i].at.z - eye.z) < .25f && d < best) { best = d; near = i; }
                }
                if (near >= 0) { cloud[near].on = 0; play_lock(); voice_ear(eng, near + 1, &cloud[near].at, 0); play_unlock(); }
                else if (spare < 0) say("six clouds is all it holds. A on one takes it back");
                else {
                    wake();
                    cloud[spare].on = 1; cloud[spare].at = ear(); cloud[spare].ground = eye.ground; cloud[spare].since = T;
                    play_lock(); voice_ear(eng, spare + 1, &cloud[spare].at, .8f); voice_jump(eng, spare + 1); play_unlock();
                }
            }
            if (hit[B_UP] || hit[B_DOWN]) { pitch = (int)clamp((float)(pitch + hit[B_UP] - hit[B_DOWN]), PITCH_LO, PITCH_HI); shape_until = T + 1.6; }
            int side = hit[B_RIGHT] - hit[B_LEFT];
            if (side && eye.z > .05f) { size_ = (int)clamp((float)(size_ + side), -4, 4); shape_until = T + 1.6; }
            if (hit[B_UP] || hit[B_DOWN] || side) { play_lock(); voice_shape(eng, pitch, size_); play_unlock(); }
            if (side && eye.z <= .05f && codes_count() > 1) { code_at = (code_at + side + codes_count()) % codes_count(); play_sleep(); enter(codes_get(code_at), -1); have_land = 0; }
            if (hit[B_Y] && eye.z > .05f) {      /* deep: keep what was just played */
                int n; float *t = play_on() ? play_taken(&n) : NULL;
                if (!t) say("play a little first, then Y keeps it");
                else {
                    static Sliver s; memset(&s, 0, sizeof(s));
                    s.once = 1; s.frames = -1; s.body = world.body; s.pitch = pitch; s.size = size_; s.at = ear(); s.code = world.code;
                    if (sliver_keep(&s, title, t, 0, n, land, SW / 3, SW * 2 / 3)) { say("kept the last %d s you played", n / RATE); nlog("a take, %.1f s", n / (double)RATE); }
                    else say("couldn't keep it: %s", errno ? strerror(errno) : "no room");
                    free(t);
                }
            } else if (hit[B_Y] && T > born) {
                if (world.can_stripe) { char keep[CODE_MAX]; snprintf(keep, sizeof(keep), "%s", world.code); play_sleep(); enter(keep, !world.body); have_land = 0; }
                else say("this one only comes in squares");
            }
            if (hit[B_X]) {
                if (!mother) say("still waking up, try again");
                else {
                    mode = AT_CARVE; carve_from = ear(); edge0 = .25f; edge1 = .75f; once = 0;
                    vx = vy = vz = va = 0; rising = 0;
                    hold_breath();
                    play_wake();
                    ask_piece();
                }
            }
            if (hit[B_SELECT]) { back_to = AT_WORLD; vx = vy = vz = va = 0; hold_breath(); if (awake) play_sleep(); shelf_at = 0; mode = AT_SHELF; }
            if (awake && mode == AT_WORLD) { Ear a = ear(); play_lock(); voice_ear(eng, 0, &a, 1); play_unlock(); }
        } else if (here == AT_CARVE) {
            float a0 = edge0, a1 = edge1, slidex = (in_held(B_RIGHT) - in_held(B_LEFT)) * dt * .22f;
            edge0 += lx * dt * .42f + slidex; edge1 += rx * dt * .42f + slidex;
            if (edge0 < 0) { if (slidex < 0) edge1 -= edge0; edge0 = 0; }
            if (edge1 > 1) { if (slidex > 0) edge0 -= edge1 - 1; edge1 = 1; }
            float least = .012f;
            if (edge1 - edge0 < least) { if (a0 != edge0) edge0 = edge1 - least; else edge1 = edge0 + least; }
            edge0 = clamp(edge0, 0, 1 - least); edge1 = clamp(edge1, least, 1);
            if (a0 != edge0 || a1 != edge1) edges();
            if (hit[B_A]) { once = !once; edges(); }
            int t = hit[B_UP] - hit[B_DOWN];
            if (t) { int v = (int)clamp((float)(set[SET_TIME] + t), 0, 4); if (v != set[SET_TIME]) { set[SET_TIME] = v; changed = T + 2; ask_piece(); } }
            if (hit[B_X]) {
                if (!piece) say("still cutting, try again");
                else {
                    static Sliver s; memset(&s, 0, sizeof(s));
                    s.once = once; s.body = world.body; s.pitch = pitch; s.size = size_; s.at = carve_from; s.code = world.code;
                    if (sliver_keep(&s, title, piece, (int)(edge0 * piece_n), (int)(edge1 * piece_n), land, (int)(edge0 * SW), (int)(edge1 * SW))) { say("kept: %s", s.name); nlog("a sliver, %.2f s", s.frames / (double)RATE); }
                    else say("couldn't keep it: %s", errno ? strerror(errno) : "no room");
                }
            }
            if (hit[B_B]) {
                mode = AT_WORLD; carving = 0;
                job_none();
                play_piece(NULL, 0); free(piece); piece = NULL;
                breathe();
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
            if (hit[B_B] || hit[B_SELECT]) { play_piece(NULL, 0); mode = back_to; if (mode == AT_WORLD) breathe(); else play_sleep(); }
        } else if (here == AT_MENU) {
            row = (row + hit[B_DOWN] - hit[B_UP] + M_COUNT) % M_COUNT;
            int turn = hit[B_RIGHT] - hit[B_LEFT] + hit[B_A], i = row == M_OUT ? SET_OUT : row == M_ROUTE ? SET_DIRECT : row == M_DIM ? SET_DIM : -1;
            if (turn && i >= 0) { int all = SET[i].hi + 1; set[i] = (set[i] + turn + all) % all; play_out(set[SET_OUT], set[SET_DIRECT]); changed = T + 1; }
            if (hit[B_A] && row == M_HELP) mode = AT_HELP;
            if (hit[B_A] && row == M_LEAVE) stop = 1;
            if (hit[B_B] || hit[B_START]) { mode = menu_from; hit[B_START] = 0; }
        } else if (hit[B_B] || hit[B_A] || hit[B_START]) { mode = AT_MENU; hit[B_START] = 0; }
        if (hit[B_START] && (here == AT_WAIT || here == AT_WORLD)) { menu_from = here; mode = AT_MENU; row = 0; }
        if (hit[B_SELECT] && here == AT_WAIT) { back_to = AT_WAIT; shelf_at = 0; mode = AT_SHELF; }

        /* ---- what was being made */
        int what, n; float *o = job_done(&what, &n);
        if (o && what == J_MOTHER) { mother = o; play_lock(); { Ear a = ear(); voice_world(eng, &world, mother); voice_shape(eng, pitch, size_); if (awake) { voice_ear(eng, 0, &a, 1); voice_jump(eng, 0); } for (int i = 0; i < CLOUDS; i++) if (cloud[i].on) { voice_ear(eng, i + 1, &cloud[i].at, .8f); voice_jump(eng, i + 1); } } play_unlock(); }
        else if (o && what == J_CARVE && mode == AT_CARVE) { free(piece); piece = o; piece_n = n; carving = 0; play_piece(piece, n); edges(); play_wake(); }
        else free(o);
        play_tick(T);
        if (play_lost()) { hush(); calm = 1; say("unplugged, so it went quiet"); }     /* never suddenly out loud */
        if (awake && !play_on() && !warned && T - touched > .3 && mode == AT_WORLD) { warned = 1; say("%s. START: sound goes to", play_where()[0] ? play_where() : "no sound"); }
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
        } else if (mode == AT_WORLD || mode == AT_CARVE) {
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
                if (mode == AT_WORLD) { draw_life(dt); draw_crumbs(); }
            }
            if (mode == AT_WORLD) {
                draw_label(640);
                if (T < hint_until && T - born > 1.2) text_mid(724, T_SMALL, FAINT, clamp((float)(hint_until - T), 0, 1) * (1 - ease(.02f, .1f, eye.z)), "left stick flies     right stick falls in");
                if (T < shape_until) {
                    char b[80]; int oct = pitch >= 0 ? pitch / 7 : -((6 - pitch) / 7);
                    static const char *const LEN[9] = { "specks", "tiny grains", "short grains", "shorter grains", "", "longer grains", "long grains", "smears", "long smears" };
                    snprintf(b, sizeof(b), "note %s%s%s%s%s", voice_pitch_name(pitch), oct ? (oct > 0 ? ", up " : ", down ") : "", oct ? (abs(oct) == 1 ? "one" : "two") : "", LEN[size_ + 4][0] ? "     " : "", LEN[size_ + 4]);
                    text_mid(eye.z < .06f ? 32 : 708, T_MID, INK_, clamp((float)(shape_until - T) * 2, 0, 1), b);
                }
            } else {
                int x0 = (int)(edge0 * SW), x1 = (int)(edge1 * SW);
                g_rect(0, 0, x0, SH, BONE, .74f); g_rect(x1, 0, SW - x1, SH, BONE, .74f);
                g_rect(x0 - 1, 0, 2, SH, 0xff9d9296, 1); g_rect(x1 - 1, 0, 2, SH, 0xff9d9296, 1);
                g_disc(x0, SH / 2, 7, 0xfffffdfb, 1); g_ring(x0, SH / 2, 7, 1.6f, 0xff9d9296, 1); g_disc(x1, SH / 2, 7, 0xfffffdfb, 1); g_ring(x1, SH / 2, 7, 1.6f, 0xff9d9296, 1);
                float p = piece ? play_piece_at() : -1;
                if (p >= 0) { fly_glow(p * SW, SH / 2, 240, .85f); fly_glow(p * SW, SH / 2, 60, .8f); g_rect((int)(p * SW), 0, 2, SH, 0xfff0716a, .55f); }
                char b[120];
                g_rect(0, 668, SW, 100, BONE, .84f);
                if (carving) snprintf(b, sizeof(b), "cutting...");
                else snprintf(b, sizeof(b), "%.2f s, %s", (double)((edge1 - edge0) * TIME_S[set[SET_TIME]]), once ? "once" : "loop");
                text_mid(676, T_MID, INK_, 1, b);
                text_mid(720, T_SMALL, INK_, .8f, "the sticks pull the edges     up/down slower, quicker     A loop or once     X keep     B back");
            }
        } else if (mode == AT_SHELF) draw_shelf(shelf_at, slide);
        else if (mode == AT_MENU) draw_menu(row);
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
        double left = (dimmed ? .1 : mode == AT_WAIT ? .05 : mode >= AT_SHELF && !play_on() && fabsf(slide) < 1 ? .05 : .033) - (now() - T);
        SDL_Delay(left > .002 ? (Uint32)(left * 1000) : 1);
    }
    settings_write();
    play_close();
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
