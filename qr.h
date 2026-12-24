/* UNDERCODE - a QR code that says the same thing as the one that was scanned (the scanner only passes on the words) */
#ifndef QR_H
#define QR_H
#include <stdint.h>
#define QR_SIDE 101                              /* the biggest: version 21 */
#define QR_LETTERS 929
int qr_make(const char *text, int len, uint8_t *m);      /* m: QR_SIDE * QR_SIDE, m[row * side + column] 1 for dark. Returns the side, 0: too long */
#endif
