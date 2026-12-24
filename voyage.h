/* UNDERCODE - bringing it home: everything in the hold becomes one folder in voyages/:
 * each finding as its own WAV, all of them woven into one long piece over the cold air (voyage.wav),
 * and a card to print (card.png) with a code on it that leads back to where most of it was found. */
#ifndef VOYAGE_H
#define VOYAGE_H
#include <stdint.h>
enum { V_NONE, V_BUSY, V_HOME, V_FAILED };
typedef struct { int state; float done; int number, count; const uint32_t *card; const float *mix; int mix_n; char why[80]; } Voyage;
int  voyage_start(void);                         /* 0: nothing to bring, or no room (why) */
void voyage_look(Voyage *v);                     /* when it says HOME or FAILED: call voyage_end when you've seen enough */
void voyage_end(void);
#define VOYAGE_MOST 40
#define CARD_X 56
#define CARD_W 912
#define CARD_Y 52
#define CARD_H 450
#endif
