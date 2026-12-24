/* The real app, all of it, with a pretend clock, screen, thumbs, scanner and sound card (no SDL needed).
 * Follows script.txt lines: "seconds what [value]"  what: a button name, hold/drop, scan, shot, dongle, undongle */
#include "SDL.h"
#include <fcntl.h>
#include <linux/input.h>
#include <stdio.h>
#include <stdlib.h>
#include <unistd.h>
#include "../../input.h"
static double t; static int dummy, hits[B_COUNT], held[B_COUNT], fifo = -1, frames; static unsigned *px_now;
static struct { double at; char what[20], val[4300]; } act[2000]; static int na, ai;
static SDL_AudioSpec spec; static int dev_on; static FILE *heard; static char where[80];
static const char *B[] = { "up","down","left","right","a","b","x","y","l1","r1","l2","r2","start","select","menu" };
static float st[4];
static void ev(int k, int v) { struct input_event e; memset(&e, 0, sizeof e); e.type = EV_KEY; e.code = k; e.value = v; if (write(fifo, &e, sizeof e) < 0) perror("fifo"); }
static void scan(const char *s)
{
    static const char low[] = "..1234567890-=..qwertyuiop[]..asdfghjkl;'`.\\zxcvbnm,./", up[] = "..!@#$%^&*()_+..QWERTYUIOP{}..ASDFGHJKL:\"~.|ZXCVBNM<>?";
    for (; *s; s++) { int k = *s == ' ' ? KEY_SPACE : 0, sh = 0; for (int i = 2; low[i] && !k; i++) if (low[i] == *s && (*s != '.' || i == KEY_DOT)) k = i; for (int i = 2; up[i] && !k; i++) if (up[i] == *s) k = i, sh = 1;
        if (sh) ev(KEY_LEFTSHIFT, 1); ev(k, 1); ev(k, 0); if (sh) ev(KEY_LEFTSHIFT, 0); }
    ev(KEY_ENTER, 1); ev(KEY_ENTER, 0);
}
static void shot(const char *n) { char f[100]; snprintf(f, sizeof f, "%s.ppm", n); FILE *o = fopen(f, "wb"); fprintf(o, "P6 1024 768 255\n"); for (int i = 0; px_now && i < 1024 * 768; i++) { fputc(px_now[i] >> 16 & 255, o); fputc(px_now[i] >> 8 & 255, o); fputc(px_now[i] & 255, o); } fclose(o); }
static void cards(int d) { char p[300]; const char *r = getenv("WAND_ROOT"); snprintf(p, sizeof p, "%s/proc/asound/cards", r); FILE *f = fopen(p, "w"); fprintf(f, " 0 [audiocodec     ]: audiocodec - audiocodec\n                      audiocodec\n"); if (d) fprintf(f, " 1 [Device         ]: USB-Audio - USB Audio Device\n                      C-Media\n"); fclose(f); }
static void step(double dt)
{
    t += dt; usleep(3000);
    if (dev_on) { static float b[2 * 4096]; int n = (int)(dt * 48000); if (n > 4096) n = 4096; spec.callback(0, (Uint8 *)b, n * 8); double p = 0; for (int i = 0; i < 2 * n; i++) { double a = b[i] < 0 ? -b[i] : b[i]; if (a > p) p = a; if (a > 1) { printf("TOO LOUD %f\n", a); exit(1); } } fwrite(b, 8, (size_t)n, heard); }
    while (ai < na && t >= act[ai].at) {
        char *w = act[ai].what, *v = act[ai].val; ai++;
        if (!strcmp(w, "scan")) { if (fifo < 0) { char p[200]; snprintf(p, sizeof p, "%s/event3", getenv("WAND_INPUT")); mkfifo(p, 0644); fifo = open(p, O_RDWR); usleep(1200000); } scan(v); usleep(250000); }
        else if (!strcmp(w, "shot")) shot(v);
        else if (!strcmp(w, "dongle")) cards(1); else if (!strcmp(w, "undongle")) cards(0);
        else if (!strcmp(w, "stick")) sscanf(v, "%f %f %f %f", st, st + 1, st + 2, st + 3);
        else if (!strcmp(w, "wait")) usleep(atoi(v) * 1000);
        else if (!strcmp(w, "say")) printf("%.1f --- %s\n", t, v);
        else for (int i = 0; i < B_COUNT; i++) { if (!strcmp(w, B[i])) hits[i]++; if (!strcmp(w, "hold") && !strcmp(v, B[i])) held[i] = 1; if (!strcmp(w, "drop") && !strcmp(v, B[i])) held[i] = 0; }
    }
}
Uint64 SDL_GetPerformanceCounter(void) { return (Uint64)(t * 1e6 + 1e9); } Uint64 SDL_GetPerformanceFrequency(void) { return 1000000; }
int SDL_Init(int a) { (void)a; cards(0); heard = fopen("heard.f32", "wb"); FILE *f = fopen("script.txt", "r"); static char l[4400]; while (f && fgets(l, sizeof l, f)) { l[strcspn(l, "\n")] = 0; if (sscanf(l, "%lf %19s %4299[^\n]", &act[na].at, act[na].what, act[na].val) >= 2) na++; } return 0; }
int SDL_InitSubSystem(int a) { return a * 0; } const char *SDL_GetError(void) { return "pretend"; } const char *SDL_GetCurrentVideoDriver(void) { return "pretend"; } const char *SDL_GetCurrentAudioDriver(void) { return "alsa"; }
SDL_Window *SDL_CreateWindow(const char *a, int b, int c, int d, int e, int f) { (void)a; (void)b; (void)c; (void)d; (void)e; (void)f; return (void *)&dummy; } int SDL_ShowCursor(int a) { return a; }
SDL_Renderer *SDL_CreateRenderer(SDL_Window *a, int b, int c) { (void)a; (void)b; (void)c; return (void *)&dummy; } SDL_Texture *SDL_CreateTexture(SDL_Renderer *a, int b, int c, int d, int e) { (void)a; (void)b; (void)c; (void)d; (void)e; return (void *)&dummy; }
int SDL_GetRendererOutputSize(SDL_Renderer *a, int *w, int *h) { (void)a; *w = 1024; *h = 768; return 0; } int SDL_PollEvent(SDL_Event *e) { (void)e; return 0; }
int SDL_UpdateTexture(SDL_Texture *a, void *b, void *p, int c) { (void)a; (void)b; (void)c; px_now = p; frames++; return 0; } int SDL_RenderClear(SDL_Renderer *a) { (void)a; return 0; } int SDL_RenderCopy(SDL_Renderer *a, SDL_Texture *b, void *c, SDL_Rect *d) { (void)a; (void)b; (void)c; (void)d; return 0; } void SDL_RenderPresent(SDL_Renderer *a) { (void)a; }
void SDL_Delay(Uint32 m) { step(m / 1000. + .008); } void SDL_Quit(void) { printf("REHEARSAL DONE: %d drawings in %.0f s, last output %s\n", frames, t, where); }
SDL_AudioDeviceID SDL_OpenAudioDevice(const char *n, int c, const SDL_AudioSpec *w, SDL_AudioSpec *h, int x) { (void)n; (void)c; (void)x; const char *a = getenv("AUDIODEV"); snprintf(where, sizeof where, "%s", a ? a : "the system's"); printf("%.1f s: sound card opened: %s\n", t, where); spec = *w; *h = *w; dev_on = 1; return 5; }
void SDL_CloseAudioDevice(SDL_AudioDeviceID i) { (void)i; dev_on = 0; printf("%.1f s: sound card closed\n", t); } void SDL_PauseAudioDevice(SDL_AudioDeviceID i, int p) { (void)i; (void)p; } void SDL_LockAudioDevice(SDL_AudioDeviceID i) { (void)i; } void SDL_UnlockAudioDevice(SDL_AudioDeviceID i) { (void)i; }
void in_start(void) {} void in_stop(void) {} void in_event(const SDL_Event *e) { (void)e; }
int in_pressed(int b) { if (hits[b]) { hits[b]--; return 1; } return 0; } int in_held(int b) { return held[b]; } static float st[4];
void in_stick(int r, float *x, float *y) { *x = st[r * 2]; *y = -st[r * 2 + 1]; }
