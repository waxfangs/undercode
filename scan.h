/* UNDERCODE - the barcode scanner. It types like a keyboard; this reads that straight from Linux,
 * in a thread of its own, and keeps it away from everything else on the Brick (a scan ends
 * with Enter, which could otherwise press something in the menu). */
#ifndef SCAN_H
#define SCAN_H
#define CODE_MAX 4300                    /* the most a QR code can hold in letters */
typedef struct { char code[CODE_MAX]; int torn; } Scan;   /* torn: some letters were lost on the way */
typedef struct { int found; char name[80]; long keys; int odd, error; } ScanInfo;    /* keys: key presses so far; odd: the last key it couldn't read as a letter */
int  scan_start(void);
int  scan_next(Scan *s);                 /* 1: here's one */
void scan_info(ScanInfo *i);
void scan_stop(void);
int  scan_types(int fd);                 /* can this device type letters and numbers? */
#endif
