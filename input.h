/* UNDERCODE - the Brick's buttons and sticks (the same reading as in Raster) */
#ifndef INPUT_H
#define INPUT_H
#include <SDL.h>
enum { B_UP, B_DOWN, B_LEFT, B_RIGHT, B_A, B_B, B_X, B_Y,
       B_L1, B_R1, B_L2, B_R2, B_START, B_SELECT, B_MENU, B_COUNT };
void in_start(void);
void in_event(const SDL_Event *e);
int  in_pressed(int b);         /* 1 once for each press */
int  in_held(int b);
void in_stick(int right, float *x, float *y);   /* -1..1, with a dead middle. y: down is 1 */
void in_stop(void);
#endif
