/* HX710B bench tool for the day-one tests (T2 pressure range, T3 timing under load).
 *
 *   hxbench [-c clk] [-d data] [-n frames] [-s stress_threads] [-z zero_counts -k counts_per_mmhg] [--dry]
 *
 * Prints one CSV line per frame:  ms,raw,counts,mmhg,max_high_ns,ok
 * and a summary at the end:       frames,bad,timeouts,max_high_ns
 * A frame is "ok" when every clock-high phase was 40 us or shorter (the chip powers
 * down above about 60 us, which is how Linux corrupts HX711-family readings).
 * Defaults: channel A pins (CLK 23, DATA 24), 100 frames, no stress. */
#include <pthread.h>
#include <sched.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>

#include "../core/config.h"
#include "../core/hx710b.h"
#include "gpio_bcm2711.h"

static volatile int stop_stress;

static void *stress(void *arg) {
    (void)arg;
    volatile double x = 1.0;
    char *buf = malloc(1 << 20);
    while (!stop_stress) {
        for (int i = 0; i < 100000; i++) x = x * 1.0000001 + 0.5;
        if (buf) memset(buf, (int)x, 1 << 20); /* memory traffic too */
    }
    free(buf);
    return NULL;
}

static long now_ms(void) {
    struct timespec t;
    clock_gettime(CLOCK_MONOTONIC, &t);
    return t.tv_sec * 1000L + t.tv_nsec / 1000000L;
}

int main(int argc, char **argv) {
    int clk = PIN_HX_A_CLK, data = PIN_HX_A_DATA, frames = 100, nstress = 0, dry = 0;
    hx_cal_t cal = {0, 0};
    for (int i = 1; i < argc; i++) {
        if (!strcmp(argv[i], "-c") && i + 1 < argc) clk = atoi(argv[++i]);
        else if (!strcmp(argv[i], "-d") && i + 1 < argc) data = atoi(argv[++i]);
        else if (!strcmp(argv[i], "-n") && i + 1 < argc) frames = atoi(argv[++i]);
        else if (!strcmp(argv[i], "-s") && i + 1 < argc) nstress = atoi(argv[++i]);
        else if (!strcmp(argv[i], "-z") && i + 1 < argc) cal.zero_counts = atoi(argv[++i]);
        else if (!strcmp(argv[i], "-k") && i + 1 < argc) cal.counts_per_mmhg = atof(argv[++i]);
        else if (!strcmp(argv[i], "--dry")) dry = 1;
        else {
            fprintf(stderr, "usage: hxbench [-c clk] [-d data] [-n frames] [-s stress] [-z zero -k counts_per_mmhg] [--dry]\n");
            return 2;
        }
    }

    /* the sampling thread runs at high FIFO priority; stress threads stay below it */
    struct sched_param sp = {.sched_priority = 50};
    if (pthread_setschedparam(pthread_self(), SCHED_FIFO, &sp) != 0)
        fprintf(stderr, "warning: could not set SCHED_FIFO 50 (run as root)\n");

    if (gpio_open() != 0 && !dry) {
        fprintf(stderr, "gpio_open failed: needs root (I/O privity and physical memory abilities)\n");
        return 1;
    }
    if (!dry) {
        gpio_mode(clk, 1);
        gpio_clr(clk); /* clock low = chip awake */
        gpio_mode(data, 0);
        gpio_pull(data, GPIO_PULL_UP); /* no sensor: DATA stays high, the read times out */
    }

    pthread_t th[16];
    if (nstress > 16) nstress = 16;
    for (int i = 0; i < nstress; i++) pthread_create(&th[i], NULL, stress, NULL);

    long t0 = now_ms();
    int bad = 0, timeouts = 0;
    uint32_t worst = 0;
    printf("ms,raw,counts,mmhg,max_high_ns,ok\n");
    for (int f = 0; f < frames; f++) {
        uint32_t raw = 0, high = 0;
        int rc = dry ? hx_read_frame_dry(25, &high) : hx_read_frame(clk, data, 25, 500, &raw, &high);
        if (rc != 0) {
            timeouts++;
            printf("%ld,,,,,timeout\n", now_ms() - t0);
            continue;
        }
        int ok = hx710b_frame_ok(high) && hx710b_raw_ok(raw);
        if (!ok) bad++;
        if (high > worst) worst = high;
        int32_t counts = hx710b_decode(raw);
        if (cal.counts_per_mmhg != 0)
            printf("%ld,%06X,%d,%.2f,%u,%d\n", now_ms() - t0, raw, counts, hx_to_mmhg(&cal, counts), high, ok);
        else
            printf("%ld,%06X,%d,,%u,%d\n", now_ms() - t0, raw, counts, high, ok);
        if (dry) {
            struct timespec ts = {0, 100000000L};
            nanosleep(&ts, NULL); /* pretend 10 Hz */
        }
    }
    stop_stress = 1;
    for (int i = 0; i < nstress; i++) pthread_join(th[i], NULL);
    fprintf(stderr, "frames,bad,timeouts,max_high_ns\n%d,%d,%d,%u\n", frames, bad, timeouts, worst);
    return bad || timeouts ? 3 : 0;
}
