/* UNDERCODE - what a code says about itself, with no internet: what kind it is, and its stripes */
#ifndef ABOUT_H
#define ABOUT_H
enum { K_PRODUCT, K_BOOK, K_MUSIC, K_LINK, K_WORDS, K_NUMBER, K_OTHER, K_COUNT };
enum { LOOK_NO, LOOK_PRODUCT, LOOK_BOOK };
typedef struct { int sort, look; const char *place; char kind[24], more[64]; } About;    /* look: which list knows its name; place: NULL if it doesn't say */
void about(const char *code, About *a);

/* a barcode that really scans. Fills in widths (bar, space, bar...), returns how many, 0: too long or not plain letters */
int stripes(const char *code, unsigned char *w, int max, int *modules);
#endif
