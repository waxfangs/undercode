/* UNDERCODE - see par.h. The helpers stay around between jobs: starting threads for each picture costs too much */
#include <pthread.h>
#include <time.h>
#include <unistd.h>
#include "par.h"
int par_cores;
static pthread_mutex_t m = PTHREAD_MUTEX_INITIALIZER;
static pthread_cond_t go = PTHREAD_COND_INITIALIZER, over = PTHREAD_COND_INITIALIZER;
static int serial, jobs, busy, started;
static volatile int next_i;
static void (*job)(int, void *);
static void *job_arg;
static void work(void) { int i; while ((i = __sync_fetch_and_add(&next_i, 1)) < jobs) job(i, job_arg); }
static void *helper(void *x)
{
    int seen = 0; (void)x;
    pthread_mutex_lock(&m);
    for (;;) {
        while (serial == seen) pthread_cond_wait(&go, &m);
        seen = serial;
        pthread_mutex_unlock(&m);
        work();
        pthread_mutex_lock(&m);
        if (--busy == 0) pthread_cond_signal(&over);
    }
    return NULL;
}
void par(int n, void (*fn)(int, void *), void *arg)      /* only ever called from the main thread */
{
    if (!started) {
        if (!par_cores) { long c = sysconf(_SC_NPROCESSORS_ONLN); par_cores = c < 1 ? 1 : c > 4 ? 4 : (int)c; }
        for (int i = 0; i < par_cores - 1; i++) { pthread_t t; if (pthread_create(&t, NULL, helper, NULL)) break; pthread_detach(t); started++; }
        if (!started) started = -1;
    }
    if (started < 0 || n < 2) { for (int i = 0; i < n; i++) fn(i, arg); return; }
    pthread_mutex_lock(&m);
    job = fn; job_arg = arg; jobs = n; next_i = 0; busy = started; serial++;
    pthread_cond_broadcast(&go);
    pthread_mutex_unlock(&m);
    work();
    pthread_mutex_lock(&m);
    while (busy) pthread_cond_wait(&over, &m);
    pthread_mutex_unlock(&m);
}
double now_s(void) { struct timespec t; clock_gettime(CLOCK_MONOTONIC, &t); return t.tv_sec + t.tv_nsec * 1e-9; }
