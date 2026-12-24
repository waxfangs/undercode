/* UNDERCODE - every code there is to fall into: the ones scanned here, then the ones in WAND's vault next door (only read, never touched) */
#ifndef CODES_H
#define CODES_H
void codes_open(void);
int  codes_count(void);
const char *codes_get(int i);                    /* 0: the newest */
int  codes_add(const char *code);                /* a scan. Where it is now (0, or where it was), -1: couldn't be saved, but it's here for now */
void codes_about(const char *code, char *title, int tn, char *more, int mn);
#endif
