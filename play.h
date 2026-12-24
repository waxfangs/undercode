/* UNDERCODE - the sound card: the Brick's speaker, headphones in the bottom, or a USB dongle, with the app's own volume.
 * It plays the place itself (voice.c), or a piece being carved, or a sliver. */
#ifndef PLAY_H
#define PLAY_H
#include "voice.h"
#define LEAD (RATE / 10)                         /* a piece starts with this much of what came before, to melt loops with */
enum { OUT_AUTO, OUT_SPEAKER, OUT_PHONES, OUT_DONGLE, OUT_COUNT };
void play_open(Engine *e);
void play_close(void);
void play_lock(void);
void play_unlock(void);
void play_wake(void);                            /* opens the sound card if it's asleep */
void play_sleep(void);                           /* fades, then the card sleeps */
int  play_on(void);
void play_piece(const float *s, int n);          /* stereo, LEAD frames then n. Takes over (the old one is given back by play_tick's free). NULL: back to the place */
void play_edges(int a, int b, int once);         /* which part of it. once: 0 round and round, 1 once, and again after a breath, 2 round, already melted */
float play_piece_at(void);                       /* 0..1 of n */
void play_tick(double now);
void play_removed(unsigned id);
int  play_lost(void);                            /* 1 once: headphones or dongle were pulled out, so it went quiet */
void play_out(int out, int direct);
int  play_volume(int by);                        /* 0..20 */
void play_set_volume(int v);
const char *play_where(void);
int  play_on_dongle(void);
float *play_taken(int *n);                      /* what was just played, a minute at most, LEAD empty frames in front. Free it. NULL: too little */
void play_forget(void);
/* one frame of a piece between a and b, the seam melted. Also what a WAV gets */
void piece_at(const float *s, int a, int b, int once, int p, float *l, float *r);
#endif
