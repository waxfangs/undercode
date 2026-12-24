/* UNDERCODE - playing (see play.h). What's here was learned the hard way in ETHER, STITCH and SKIFF:
 *  - the Brick's chip keeps its own volume at 0 until something raises it (trimui/sound.sh does)
 *  - the speaker only plays through the system's own output, so that is tried first
 *  - a dongle is opened by name, with its volume all the way up, and the app does the rest */
#include <SDL.h>
#include <dirent.h>
#include <fcntl.h>
#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <strings.h>
#include <sys/ioctl.h>
#include <unistd.h>
#include <linux/input.h>
#include "linemix.h"
#include "log.h"
#include "par.h"
#include "play.h"
#include "volkeys.h"

#define STEPS 20

static Engine *eng;
/* shared with the callback, only touched with the device locked */
static float *piece, *old_piece; static int piece_n, pa, pb, ponce; static long ppos; static float pmix;
static int jumped; static float la, lb, oa, ob;   /* cut from one spot to another: the step is smoothed away */
static int stopping;
/* what was just played, the last minute of it */
#define TAKE (60 * RATE)
static float *take; static volatile int take_w, take_n, take_hold;
static float level;                              /* the volume, gliding */
static volatile float want_level;
static volatile int at_end;

static SDL_AudioDeviceID dev;
static int vol = 9, choice, direct, dongle, jack_was = -2, have_audio;
static char full_card[32], where[40] = "", card_now[32];
static double looked;
static int lost;

static float soft(float x) { float a = fabsf(x); if (a <= .7f) return x; a = .7f + .29f * tanhf((a - .7f) / .29f); return x < 0 ? -a : a; }

void piece_at(const float *s, int a, int b, int once, int p, float *l, float *r)
{
    const float *q = s + 2 * (LEAD + a + p);
    int n = b - a;
    *l = q[0]; *r = q[1];
    if (once == 2) return;
    if (once) {
        int up = 96, dn = n / 3 < RATE / 8 ? n / 3 : RATE / 8;
        float g = p < up ? (float)p / up : 1;
        if (n - p < dn) g *= (float)(n - p) / dn;
        *l *= g; *r *= g;
    } else {
        int x = n / 4 < RATE / 25 ? n / 4 : RATE / 25;       /* the end melts into what came before the start */
        if (p >= n - x) { float t = (float)(p - (n - x)) / x, g = sqrtf(1 - t), h = sqrtf(t); const float *w = q - 2 * n; *l = *l * g + w[0] * h; *r = *r * g + w[1] * h; }
    }
}

static void callback(void *u, Uint8 *stream, int len)
{
    (void)u;
    float *o = (float *)stream;
    int n = len / (int)(2 * sizeof(float));
    if (eng && pmix < 1) voice_run(eng, o, n); else memset(o, 0, (size_t)len);
    for (int i = 0; i < n; i++) {
        float l = o[2 * i], r = o[2 * i + 1];
        if (take && !take_hold && !piece && pmix <= 0 && !stopping) { take[2 * take_w] = l; take[2 * take_w + 1] = r; take_w = take_w + 1 < TAKE ? take_w + 1 : 0; if (take_n < TAKE) take_n++; }
        if (piece || pmix > 0) {
            pmix += piece ? .0004f : -.0004f;
            if (pmix > 1) pmix = 1;
            if (pmix < 0) pmix = 0;
            const float *s = piece ? piece : old_piece;
            float a = 0, b = 0;
            int m = pb - pa, rest = ponce == 1 ? RATE / 2 : 0;
            if (s && m > 0) {
                if (ppos >= m + rest || ppos < 0) ppos = 0;
                if (ponce && ppos == 0) jumped = 0;
                if (ppos < m) piece_at(s, pa, pb, ponce, (int)ppos, &a, &b);
                ppos++;
            }
            if (jumped) { oa = la - a; ob = lb - b; jumped = 0; }
            a += oa; b += ob; oa *= .985f; ob *= .985f; la = a; lb = b;
            l = l * (1 - pmix) + a * pmix; r = r * (1 - pmix) + b * pmix;
        }
        float to = stopping ? 0 : want_level;
        level += (to - level) * (stopping ? .0002f : .001f);
        if (stopping && level < .0004f) { level = 0; at_end = 1; }
        o[2 * i] = soft(l * level); o[2 * i + 1] = soft(r * level);
    }
}

static void set_level(void) { float k = (float)vol / STEPS; want_level = k * k * 2.6f; }

/* ---------- where to ---------- */

static int play_jack(void)
{
    for (int i = 0; i < 32; i++) {
        char p[40]; unsigned char can[SW_MAX / 8 + 1] = { 0 }, is[SW_MAX / 8 + 1] = { 0 };
        snprintf(p, sizeof(p), "/dev/input/event%d", i);
        int f = open(p, O_RDONLY | O_NONBLOCK | O_CLOEXEC), r = -1;
        if (f < 0) continue;
        if (ioctl(f, EVIOCGBIT(EV_SW, sizeof(can)), can) >= 0 && (can[SW_HEADPHONE_INSERT / 8] >> SW_HEADPHONE_INSERT % 8 & 1) && ioctl(f, EVIOCGSW(sizeof(is)), is) >= 0)
            r = is[SW_HEADPHONE_INSERT / 8] >> SW_HEADPHONE_INSERT % 8 & 1;
        close(f);
        if (r >= 0) return r;
    }
    return -1;
}

static void brick_ready(void)                    /* the chip's volume up, and the speaker on or off */
{
    int jack = play_jack();
    const char *how = choice == OUT_SPEAKER ? "speaker" : choice == OUT_PHONES ? "phones" : jack == 1 ? "phones" : jack == 0 ? "speaker" : "both";
    char cmd[80];
    snprintf(cmd, sizeof(cmd), "sh ./sound.sh %s >> launch-log.txt 2>&1", how);
    int r = system(cmd);
    if (jack != jack_was) nlog("headphone jack: %s", jack < 0 ? "the Brick doesn't say" : jack ? "in use" : "empty");
    jack_was = jack;
    nlog("the Brick's own sound: %s%s", how, r ? " (sound.sh had trouble)" : "");
    snprintf(where, sizeof(where), "%s", !strcmp(how, "both") ? "Brick" : !strcmp(how, "phones") ? "Headphones" : "Speaker");
}

static SDL_AudioDeviceID open_one(const char *alsa, const char *label)
{
    SDL_AudioSpec want, have;
    SDL_zero(want);
    want.freq = RATE; want.format = AUDIO_F32SYS; want.channels = 2; want.samples = 1024; want.callback = callback;
    if (alsa) setenv("AUDIODEV", alsa, 1);       /* SDL's ALSA driver opens this for the default device */
    SDL_AudioDeviceID id = SDL_OpenAudioDevice(NULL, 0, &want, &have, 0);
    if (alsa) unsetenv("AUDIODEV");
    if (id) nlog("playing on %s (%s), %d frames", label, alsa ? alsa : "default", have.samples);
    else nlog("%s (%s) wouldn't open: %s", label, alsa ? alsa : "default", SDL_GetError());
    return id;
}

typedef struct { char id[32]; int usb; } Card;
static int cards(Card *c, int max)
{
    const char *root = getenv("WAND_ROOT"), *d = SDL_GetCurrentAudioDriver();
    char p[300], line[256], kind[32];
    int n = 0, num;
    if (!root && (!d || strcmp(d, "alsa"))) return 0;
    snprintf(p, sizeof(p), "%s/proc/asound/cards", root ? root : "");
    FILE *f = fopen(p, "r");
    while (f && n < max && fgets(line, sizeof(line), f)) {
        if (sscanf(line, " %d [%31[^] ] %*[^:]: %31s", &num, c[n].id, kind) != 3) continue;
        snprintf(p, sizeof(p), "%s/proc/asound/card%d/pcm0p", root ? root : "", num);
        if (access(p, F_OK)) continue;           /* it can't play: a camera's microphone, say */
        c[n++].usb = !strncasecmp(kind, "usb", 3);
    }
    if (f) fclose(f);
    return n;
}

static void open_dev(void)
{
    Card c[8];
    char a[64];
    int n = cards(c, 8);
    dev = 0; dongle = 0; card_now[0] = 0;
    if (choice == OUT_AUTO || choice == OUT_DONGLE)
        for (int i = 0; i < n && !dev; i++) if (c[i].usb) {
            snprintf(a, sizeof(a), "plughw:CARD=%s,DEV=0", c[i].id);
            if (!(dev = open_one(a, "the dongle"))) continue;
            dongle = 1;
            snprintf(card_now, sizeof(card_now), "%s", c[i].id);
            snprintf(where, sizeof(where), "Dongle");
            if (strcmp(full_card, c[i].id)) { line_mix_full(c[i].id); snprintf(full_card, sizeof(full_card), "%s", c[i].id); }
        }
    if (!dev && choice == OUT_DONGLE) { snprintf(where, sizeof(where), "No dongle found"); return; }
    if (!dev) {
        brick_ready();
        for (int k = 0; k < 2 && !dev; k++) {
            if (k == direct) { dev = open_one(NULL, "the Brick, through the system"); continue; }
            for (int i = 0; i < n && !dev; i++) if (!c[i].usb) { snprintf(a, sizeof(a), "plughw:CARD=%s,DEV=0", c[i].id); dev = open_one(a, "the Brick, direct"); }
        }
    }
    if (!dev) { snprintf(where, sizeof(where), "No sound"); return; }
    SDL_PauseAudioDevice(dev, 0);
}

static void close_dev(void) { if (dev) SDL_CloseAudioDevice(dev); dev = 0; }
static void all_quiet(void) { close_dev(); level = 0; stopping = 0; at_end = 0; }

void play_open(Engine *e)
{
    eng = e;
    if (SDL_InitSubSystem(SDL_INIT_AUDIO) != 0) { nlog("no sound: %s", SDL_GetError()); snprintf(where, sizeof(where), "No sound"); return; }
    have_audio = 1;
    nlog("audio driver: %s", SDL_GetCurrentAudioDriver() ? SDL_GetCurrentAudioDriver() : "none");
    volkeys_open();
    set_level();
    take = malloc((size_t)TAKE * 2 * sizeof(float));
}
void play_close(void)
{
    if (dev) { stopping = 1; SDL_Delay(200); }
    all_quiet();
    free(piece); free(old_piece); free(take); take = NULL; piece = old_piece = NULL;
    line_mix_restore();
    volkeys_close();
}
void play_lock(void) { if (dev) SDL_LockAudioDevice(dev); }
void play_unlock(void) { if (dev) SDL_UnlockAudioDevice(dev); }
void play_wake(void)
{
    if (!have_audio) return;
    if (dev) { SDL_LockAudioDevice(dev); stopping = 0; at_end = 0; SDL_UnlockAudioDevice(dev); return; }
    static double tried = -100;                  /* no luck a moment ago? Don't stutter asking again and again */
    if (now_s() - tried < 1.5) return;
    tried = now_s();
    stopping = 0; at_end = 0; level = 0;
    open_dev();
    if (dev) tried = -100;
}
void play_sleep(void) { if (dev) { SDL_LockAudioDevice(dev); stopping = 1; SDL_UnlockAudioDevice(dev); } }
int play_on(void) { return dev && !stopping; }

void play_piece(const float *s, int n)
{
    float *c = NULL, *gone;
    if (s) { c = malloc((size_t)(LEAD + n) * 2 * sizeof(float)); if (!c) return; memcpy(c, s, (size_t)(LEAD + n) * 2 * sizeof(float)); }
    play_lock();
    gone = old_piece;
    old_piece = piece;
    piece = c;
    if (c) { piece_n = n; pa = 0; pb = n; ppos = 0; jumped = 1; }

    play_unlock();
    free(gone);
}
void play_edges(int a, int b, int once)
{
    play_lock();
    int at = pa + (int)ppos;                     /* stay where it was, if that's still inside */
    if (pa != a || pb != b || ponce != once) jumped = 1;
    pa = a; pb = b; ponce = once;
    ppos = at >= a && at < b ? at - a : 0;
    play_unlock();
}
float play_piece_at(void)
{
    if (!dev || !piece || !piece_n) return -1;
    long p = ppos, m = pb - pa;
    if (p >= m) return -1;
    p -= 1024; if (p < 0) p += m;                /* what's heard now was handed over a moment ago */
    if (p < 0) p = 0;
    return (float)(pa + p) / piece_n;
}

void play_tick(double now)
{
    if (!dev) return;
    if (at_end) { all_quiet(); return; }         /* the sound card sleeps when nothing plays */
    if (now - looked < 1.5) return;
    looked = now;
    Card c[8];
    int n = cards(c, 8), here = 0, usb = 0;
    for (int i = 0; i < n; i++) { if (c[i].usb) usb = 1; if (!strcmp(c[i].id, card_now)) here = 1; }
    int move = dongle ? !here : choice == OUT_AUTO && usb;
    if (!dongle && choice == OUT_AUTO && jack_was >= 0) { int j = play_jack(); if (j >= 0 && j != jack_was) { if (!j) { nlog("headphones out: quiet"); all_quiet(); lost = 1; } else { close_dev(); open_dev(); } return; } }
    if (!move) return;
    /* pulled out while it plays: go quiet, rather than carry on out loud through the speaker */
    if (dongle) { nlog("the dongle is gone: quiet"); full_card[0] = 0; all_quiet(); where[0] = 0; lost = 1; return; }
    nlog("a dongle is here");
    close_dev(); open_dev();
}
void play_removed(unsigned id) { if (dev && id == dev) { nlog("the sound output was unplugged: quiet"); full_card[0] = 0; all_quiet(); where[0] = 0; lost = 1; } }

void play_out(int out, int d)
{
    int was = dev != 0;
    if (out == choice && d == direct) return;
    choice = out; direct = d;
    close_dev();
    where[0] = 0;
    if (was) { level = 0; open_dev(); }
}
void play_set_volume(int v) { vol = v < 0 ? 0 : v > STEPS ? STEPS : v; set_level(); }
int play_volume(int by) { play_set_volume(vol + by); return vol; }
const char *play_where(void) { return where; }
int play_on_dongle(void) { return dev && dongle; }
int play_lost(void) { int l = lost; lost = 0; return l; }
float *play_taken(int *n)
{
    int m = take_n;
    if (!take || m < RATE / 2) return NULL;
    take_hold = 1;
    SDL_Delay(30);                               /* the callback is past it now */
    m = take_n;
    int from = m < TAKE ? (take_w - m + TAKE) % TAKE : take_w;
    float *o = calloc((size_t)(LEAD + m) * 2, sizeof(float));
    for (int i = 0, j = from; o && i < m; i++) { o[2 * (LEAD + i)] = take[2 * j]; o[2 * (LEAD + i) + 1] = take[2 * j + 1]; if (++j == TAKE) j = 0; }
    if (o) take_n = 0;                           /* the next one starts here */
    take_hold = 0;
    *n = m;
    return o;
}
void play_forget(void) { take_n = 0; }
