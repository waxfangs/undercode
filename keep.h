/* UNDERCODE - the vault: scans.txt, one line for each scan, on the card before the screen says so.
 * number <tab> day <tab> * or - <tab> code
 * Only the day is kept, no time of day. Older versions kept times: they are taken out the first time it opens.
 * In the code, a new line is written \n, a tab \t and a \ is \\. Wiped ones move to wiped.txt, same lines. */
#ifndef KEEP_H
#define KEEP_H
#include "scan.h"
typedef struct { int number, star; char date[12]; char *code; } Kept;
int  keep_open(const char *path, const char *wiped);    /* how many are in it already, -1: it can't be written */
int  keep_add(const Scan *s);                    /* its number, or 0: not saved */
int  keep_count(void);
const Kept *keep_get(int i);                     /* 0: the oldest */
int  keep_seen(const char *code);                /* how many times it's in here */
int  keep_star(int i);                           /* on or off. 0: couldn't be saved */
int  keep_wipe(int i);
int  keep_undo(void);                            /* brings back the last one wiped: where it is now, -1: nothing to bring back, -2: couldn't */
const char *keep_error(void);
#endif
