/* UNDERCODE - the barcode scanner (see scan.h) */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <errno.h>
#include <fcntl.h>
#include <unistd.h>
#include <dirent.h>
#include <poll.h>
#include <pthread.h>
#include <sched.h>
#include <time.h>
#include <sys/ioctl.h>
#include <linux/input.h>
#include "scan.h"
#include "log.h"

#define NDEV 8
#define NQ 64
#define QUIET 300                        /* ms without a key: that was the whole code, even without an Enter */
#define AFTER 120                        /* ms after an Enter: a QR code can have lines in it, so an Enter only ends it if nothing follows */

typedef struct { int fd, id, shift, caps, n, ended, torn; char name[80], buf[CODE_MAX]; double last; } Dev;
static Dev dev[NDEV];
static int ndev;
static Scan q[NQ];
static int qhead, qn;
static ScanInfo info;
static pthread_mutex_t lock = PTHREAD_MUTEX_INITIALIZER;
static pthread_t thread;
static volatile int running;
static int refused[64];                  /* looked at already, and it isn't a keyboard */

static double clock_s(clockid_t c) { struct timespec t; clock_gettime(c, &t); return t.tv_sec + t.tv_nsec * 1e-9; }
static const char *dir(void) { const char *d = getenv("WAND_INPUT"); return d ? d : "/dev/input"; }

/* ---------- keys to letters (US keyboard, which is what scanners pretend to be) ---------- */

static char letter(int k, int shift, int caps)
{
    static const char low[] = "\0\0" "1234567890-=\0\0qwertyuiop[]\0\0asdfghjkl;'`\0\\zxcvbnm,./";
    static const char up[]  = "\0\0" "!@#$%^&*()_+\0\0QWERTYUIOP{}\0\0ASDFGHJKL:\"~\0|ZXCVBNM<>?";
    static const char pad[] = "789-456+1230.";
    if (k == KEY_SPACE) return ' ';
    if (k == KEY_KPASTERISK) return '*';
    if (k == KEY_KPSLASH) return '/';
    if (k >= KEY_KP7 && k <= KEY_KPDOT) return pad[k - KEY_KP7];
    if (k < 0 || k >= (int)sizeof(low) - 1) return 0;
    char c = low[k];
    if (c >= 'a' && c <= 'z') return shift != caps ? up[k] : c;
    return shift ? up[k] : c;
}

static void finish(Dev *d)
{
    int a = 0, n = d->n, torn = d->torn;
    d->torn = 0;
    d->n = d->ended = 0;
    while (a < n && strchr(" \n\t", d->buf[a])) a++;
    while (n > a && strchr(" \n\t", d->buf[n - 1])) n--;
    if (n <= a) return;
    pthread_mutex_lock(&lock);
    if (qn < NQ) {
        Scan *s = &q[(qhead + qn++) % NQ];
        memcpy(s->code, d->buf + a, (size_t)(n - a)); s->code[n - a] = 0; s->torn = torn;
    } else nlog("scans are coming in too fast, one was missed");
    pthread_mutex_unlock(&lock);
}

static void key(Dev *d, int k, int v)
{
    if (k == KEY_LEFTSHIFT || k == KEY_RIGHTSHIFT) { d->shift = v != 0; return; }
    if (v != 1) return;                                      /* a press, not a release or a repeat */
    d->last = clock_s(CLOCK_MONOTONIC);
    if (k == KEY_CAPSLOCK) { d->caps = !d->caps; return; }
    char c = letter(k, d->shift, d->caps);
    int end = k == KEY_ENTER || k == KEY_KPENTER || k == KEY_TAB;
    pthread_mutex_lock(&lock);
    info.keys++;
    if (!c && !end) info.odd = k;
    pthread_mutex_unlock(&lock);
    if (end) c = k == KEY_TAB ? '\t' : '\n';
    if (!c) return;
    d->ended = end;
    if (d->n < CODE_MAX - 1) d->buf[d->n++] = c;
}

/* ---------- finding it ---------- */

#define BIT(a, b) ((a)[(b) / 8] >> ((b) % 8) & 1)
int scan_types(int fd)
{
#ifdef WAND_TEST
    if (getenv("WAND_INPUT")) return 1;
#endif
    unsigned char k[KEY_MAX / 8 + 1];
    struct input_id who;
    /* only something plugged in: the Brick's own buttons must never be taken away from it */
    if (ioctl(fd, EVIOCGID, &who) < 0 || (who.bustype != BUS_USB && who.bustype != BUS_BLUETOOTH)) return 0;
    memset(k, 0, sizeof(k));
    if (ioctl(fd, EVIOCGBIT(EV_KEY, sizeof(k)), k) < 0) return 0;
    return BIT(k, KEY_1) && BIT(k, KEY_0) && BIT(k, KEY_A) && BIT(k, KEY_Z) && BIT(k, KEY_ENTER) && !BIT(k, BTN_SOUTH);
}

static void tell(void)
{
    pthread_mutex_lock(&lock);
    info.found = ndev;
    snprintf(info.name, sizeof(info.name), "%s", ndev ? dev[ndev - 1].name : "");
    pthread_mutex_unlock(&lock);
}

static void look(void)
{
    DIR *o = opendir(dir());
    struct dirent *e;
    char here[64] = { 0 };
    if (!o) return;
    while ((e = readdir(o))) {
        int id, known = 0;
        char p[300];
        if (sscanf(e->d_name, "event%d", &id) != 1 || id < 0 || id >= 64) continue;
        here[id] = 1;
        for (int i = 0; i < ndev; i++) if (dev[i].id == id) known = 1;
        if (known || refused[id] || ndev == NDEV) continue;
        snprintf(p, sizeof(p), "%s/%s", dir(), e->d_name);
        int fd = open(p, O_RDONLY | O_NONBLOCK | O_CLOEXEC);
        if (fd < 0) {
            int why = errno;                                 /* it may only be a moment too early: ask again next time */
            pthread_mutex_lock(&lock); int said = info.error == why; info.error = why; pthread_mutex_unlock(&lock);
            if (!said) nlog("%s: %s", p, strerror(why));
            continue;
        }
        if (!scan_types(fd)) { close(fd); refused[id] = 1; continue; }
        Dev *d = &dev[ndev];
        memset(d, 0, sizeof(*d));
        d->fd = fd; d->id = id;
        if (ioctl(fd, EVIOCGNAME(sizeof(d->name) - 1), d->name) < 0) snprintf(d->name, sizeof(d->name), "%.60s", e->d_name);
        int mine = ioctl(fd, EVIOCGRAB, 1) == 0;
        nlog("listening to %s: %s%s", e->d_name, d->name, mine ? "" : " (shared: couldn't keep it to ourselves)");
        ndev++;
        tell();
    }
    closedir(o);
    for (int i = 0; i < 64; i++) if (!here[i]) refused[i] = 0;    /* that number may be something else next time */
}

static void gone(int i)
{
    nlog("unplugged: %s", dev[i].name);
    finish(&dev[i]);
    close(dev[i].fd);
    memmove(dev + i, dev + i + 1, (size_t)(--ndev - i) * sizeof(Dev));
    tell();
}

static void *listen_to(void *x)
{
    (void)x;
    double looked = -10;
    struct sched_param sp = { 0 };
    sp.sched_priority = 20;                      /* a scanner types fast, and Linux only holds a few letters for us */
    pthread_setschedparam(pthread_self(), SCHED_FIFO, &sp);
    while (running) {
        double now = clock_s(CLOCK_MONOTONIC);
        if (now - looked >= 1) { looked = now; look(); }
        struct pollfd p[NDEV];
        int busy = 0;
        for (int i = 0; i < ndev; i++) { p[i].fd = dev[i].fd; p[i].events = POLLIN; p[i].revents = 0; busy |= dev[i].n > 0; }
        poll(p, (nfds_t)ndev, busy ? 30 : 500);
        for (int i = ndev - 1; i >= 0; i--) {
            struct input_event e[64];
            ssize_t n = 0;
            int lost = 0;
            if (p[i].revents & POLLIN) {
                while ((n = read(dev[i].fd, e, sizeof(e))) > 0)
                    for (int k = 0; k < (int)(n / (ssize_t)sizeof(e[0])); k++) {
                        if (e[k].type == EV_KEY) key(&dev[i], e[k].code, e[k].value);
                        else if (e[k].type == EV_SYN && e[k].code == SYN_DROPPED) { nlog("some keys were lost"); dev[i].torn = 1; dev[i].shift = 0; }
                    }
                if (n < 0 && errno != EAGAIN && errno != EINTR) lost = 1;
            } else if (p[i].revents & (POLLHUP | POLLERR | POLLNVAL)) lost = 1;
            if (lost) { gone(i); continue; }
            if (dev[i].n && clock_s(CLOCK_MONOTONIC) - dev[i].last > (dev[i].ended ? AFTER : QUIET) / 1000.) finish(&dev[i]);
        }
    }
    while (ndev) { close(dev[ndev - 1].fd); ndev--; }
    return NULL;
}

int scan_start(void)
{
    running = 1;
    if (pthread_create(&thread, NULL, listen_to, NULL)) { running = 0; nlog("no thread for the scanner"); return 0; }
    return 1;
}
void scan_stop(void) { if (running) { running = 0; pthread_join(thread, NULL); } }

int scan_next(Scan *s)
{
    int ok = 0;
    pthread_mutex_lock(&lock);
    if (qn) { *s = q[qhead]; qhead = (qhead + 1) % NQ; qn--; ok = 1; }
    pthread_mutex_unlock(&lock);
    return ok;
}
void scan_info(ScanInfo *i) { pthread_mutex_lock(&lock); *i = info; pthread_mutex_unlock(&lock); }
