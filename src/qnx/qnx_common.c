/* Small helpers shared by the Eddy QNX processes. */
#include <errno.h>
#include <pthread.h>
#include <sched.h>
#include <stdarg.h>
#include <stdio.h>
#include <string.h>
#include <time.h>

#include "ipc.h"

uint64_t now_ms(void) {
    struct timespec ts;
    clock_gettime(CLOCK_MONOTONIC, &ts);
    return (uint64_t)ts.tv_sec * 1000u + (uint64_t)ts.tv_nsec / 1000000u;
}

int set_fifo(int prio) {
    struct sched_param sp;
    memset(&sp, 0, sizeof sp);
    sp.sched_priority = prio;
    return pthread_setschedparam(pthread_self(), SCHED_FIFO, &sp);
}

int set_sporadic(int prio) {
    struct sched_param sp;
    memset(&sp, 0, sizeof sp);
    sp.sched_priority = prio;
    /* 20 ms of CPU per 100 ms at prio, then drop to prio 1: background work can
     * never starve the control loop, even if it spins. */
    sp.sched_ss_low_priority = 1;
    sp.sched_ss_max_repl = 5;
    sp.sched_ss_repl_period.tv_sec = 0;
    sp.sched_ss_repl_period.tv_nsec = 100000000;
    sp.sched_ss_init_budget.tv_sec = 0;
    sp.sched_ss_init_budget.tv_nsec = 20000000;
    if (pthread_setschedparam(pthread_self(), SCHED_SPORADIC, &sp) == 0) return 0;
    memset(&sp, 0, sizeof sp);
    sp.sched_priority = prio;
    return pthread_setschedparam(pthread_self(), SCHED_RR, &sp);
}

void log_line(const char *who, const char *fmt, ...) {
    char buf[256];
    va_list ap;
    va_start(ap, fmt);
    vsnprintf(buf, sizeof buf, fmt, ap);
    va_end(ap);
    fprintf(stderr, "[%llu] %s: %s\n", (unsigned long long)now_ms(), who, buf);
}
