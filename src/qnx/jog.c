/* jog: bench test that moves the syringe motors directly. Run as root on the Pi.
 *
 * For mechanical testing only, with no patient line connected. It drives the
 * Arduino's motor request (GPIO21) and heartbeat (GPIO26) itself, so it refuses
 * to start while the guardian is running: stop the Eddy processes first.
 * The Arduino still enforces its heartbeat rule: if jog dies mid-move, the
 * heartbeat stops and the Arduino disables both Driver Boards.
 *
 *   jog [-ch A|B|AB] [-mm 20] [-rps 3] [-mmA n] [-mmB n] [-rpsA n] [-rpsB n] [-acc 4] [-rev]
 *     -ch         which motors (default AB: both at the same time)
 *     -mm         distance in mm of carriage travel for both (default 20, max 120)
 *     -rps        top speed for both, shaft turns per second (default 3, max 8)
 *     -mmA/-mmB   distance for one motor (overrides -mm)
 *     -rpsA/-rpsB top speed for one motor (overrides -rps)
 *     -acc        ramp, turns per second per second (default 4)
 *     -rev        reverse direction (pull the carriages back)
 * Each motor runs its own speed profile; both start together.
 * Progress lines: "jog: at A=1.23 B=0.80" (mm), last line "jog: done: ..." or
 * "jog: STOPPED after: ..." with the distance each motor moved. */
#include <errno.h>
#include <math.h>
#include <pthread.h>
#include <sched.h>
#include <signal.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>
#include <sys/dispatch.h>
#include <sys/neutrino.h>
#include <sys/syspage.h>

#include "../core/config.h"
#include "gpio_bcm2711.h"
#include "ipc.h"

#define USTEPS_PER_REV (STEPS_PER_REV * MICROSTEPS)
#define HB_PERIOD_NS 20000000ull /* toggle the heartbeat every 20 ms (Arduino allows 300) */
#define START_RPS 0.5

static uint64_t cps;
static volatile sig_atomic_t stop_flag;
static void on_signal(int s) { (void)s; stop_flag = 1; }
static uint64_t now_ns(void) { return (uint64_t)((double)ClockCycles() * 1e9 / (double)cps); }
static void spin_until(uint64_t t) { while (now_ns() < t) { } }

static int hb_level;
static uint64_t hb_next;
static void heartbeat(uint64_t t) {
    if (t < hb_next) return;
    hb_level = !hb_level;
    if (hb_level) gpio_set(PIN_HEARTBEAT); else gpio_clr(PIN_HEARTBEAT);
    hb_next = t + HB_PERIOD_NS;
}

static void idle_with_heartbeat(uint64_t ns) {
    uint64_t end = now_ns() + ns;
    for (uint64_t t; (t = now_ns()) < end;) heartbeat(t);
}

typedef struct {
    int on, step_pin;
    long total, n;
    double rps;
    uint64_t next; /* time of the next step */
} motor_t;

static uint64_t period_ns(const motor_t *m, double acc) {
    /* trapezoid: speed from distance travelled and distance left */
    double done = (double)m->n / USTEPS_PER_REV, left = (double)(m->total - m->n) / USTEPS_PER_REV;
    double v = fmin(m->rps, fmin(sqrt(START_RPS * START_RPS + 2 * acc * done),
                                 sqrt(START_RPS * START_RPS + 2 * acc * left)));
    return (uint64_t)(1e9 / (v * USTEPS_PER_REV));
}
static double mm_of(const motor_t *m) { return (double)m->n / USTEPS_PER_REV * LEAD_MM_PER_REV; }

int main(int argc, char **argv) {
    int use_a = 1, use_b = 1, rev = 0;
    double mm = 20, rps = 3, acc = 4, mm_ch[2] = {-1, -1}, rps_ch[2] = {-1, -1};
    for (int i = 1; i < argc; i++) {
        if (!strcmp(argv[i], "-ch") && i + 1 < argc) {
            const char *c = argv[++i];
            use_a = strchr(c, 'A') != NULL;
            use_b = strchr(c, 'B') != NULL;
        } else if (!strcmp(argv[i], "-mm") && i + 1 < argc) mm = atof(argv[++i]);
        else if (!strcmp(argv[i], "-rps") && i + 1 < argc) rps = atof(argv[++i]);
        else if (!strcmp(argv[i], "-mmA") && i + 1 < argc) mm_ch[0] = atof(argv[++i]);
        else if (!strcmp(argv[i], "-mmB") && i + 1 < argc) mm_ch[1] = atof(argv[++i]);
        else if (!strcmp(argv[i], "-rpsA") && i + 1 < argc) rps_ch[0] = atof(argv[++i]);
        else if (!strcmp(argv[i], "-rpsB") && i + 1 < argc) rps_ch[1] = atof(argv[++i]);
        else if (!strcmp(argv[i], "-acc") && i + 1 < argc) acc = atof(argv[++i]);
        else if (!strcmp(argv[i], "-rev")) rev = 1;
        else {
            fprintf(stderr, "usage: jog [-ch A|B|AB] [-mm 20] [-rps 3] [-mmA n] [-mmB n] [-rpsA n] [-rpsB n] [-acc 4] [-rev]\n");
            return 2;
        }
    }
    motor_t m[2] = {{.on = use_a, .step_pin = PIN_STEP_A}, {.on = use_b, .step_pin = PIN_STEP_B}};
    for (int c = 0; c < 2; c++) {
        double d = mm_ch[c] >= 0 ? mm_ch[c] : mm, r = rps_ch[c] >= 0 ? rps_ch[c] : rps;
        if (!m[c].on) continue;
        if (d <= 0 || d > 120 || r < START_RPS || r > 8) {
            fprintf(stderr, "jog: bad arguments for %c (mm 0-120, rps 0.5-8)\n", 'A' + c);
            return 2;
        }
        m[c].total = lround(d / LEAD_MM_PER_REV * USTEPS_PER_REV);
        m[c].rps = r;
    }
    if ((!use_a && !use_b) || acc <= 0) {
        fprintf(stderr, "jog: bad arguments (ch A/B/AB, acc > 0)\n");
        return 2;
    }

    int g = name_open(EDDY_NAME_GUARDIAN, 0);
    if (g != -1) {
        name_close(g);
        fprintf(stderr, "jog: the guardian is running; stop the Eddy processes first\n");
        return 1;
    }
    if (ThreadCtl(_NTO_TCTL_IO, 0) == -1 || gpio_open() != 0) {
        fprintf(stderr, "jog: no GPIO access (run as root)\n");
        return 1;
    }
    cps = SYSPAGE_ENTRY(qtime)->cycles_per_sec;
    signal(SIGTERM, on_signal);
    signal(SIGINT, on_signal);
    signal(SIGHUP, on_signal);
    signal(SIGPIPE, SIG_IGN);
    struct sched_param sp = {.sched_priority = 40};
    pthread_setschedparam(pthread_self(), SCHED_FIFO, &sp);

    const int pins_out[] = {PIN_STEP_A, PIN_DIR_A, PIN_STEP_B, PIN_DIR_B, PIN_MOTOR_ENABLE_REQ, PIN_HEARTBEAT};
    for (unsigned i = 0; i < sizeof pins_out / sizeof pins_out[0]; i++) {
        gpio_clr(pins_out[i]);
        gpio_mode(pins_out[i], 1);
    }
    /* DIR high = push the plunger, same as the doser */
    if (!rev) { gpio_set(PIN_DIR_A); gpio_set(PIN_DIR_B); }

    for (int c = 0; c < 2; c++)
        if (m[c].on)
            printf("jog: %c %.1f mm %s, %ld microsteps, top %.1f turns/s, ramp %.1f turns/s^2\n", 'A' + c,
                   mm_of(&(motor_t){.n = m[c].total}), rev ? "back" : "forward", m[c].total, m[c].rps, acc);
    fflush(stdout);

    gpio_set(PIN_MOTOR_ENABLE_REQ);
    idle_with_heartbeat(300000000ull); /* let the Arduino see the heartbeat and enable */

    uint64_t t0 = now_ns(), next_report = t0;
    for (int c = 0; c < 2; c++) m[c].next = t0;
    for (;;) {
        if (stop_flag) break;
        int busy[2] = {m[0].on && m[0].n < m[0].total, m[1].on && m[1].n < m[1].total};
        if (!busy[0] && !busy[1]) break;
        uint64_t t = busy[0] && (!busy[1] || m[0].next <= m[1].next) ? m[0].next : m[1].next;
        if (t >= next_report) { /* progress for the test panel, 10 times a second */
            printf("jog: at A=%.2f B=%.2f\n", mm_of(&m[0]), mm_of(&m[1]));
            fflush(stdout);
            next_report = t + 100000000ull;
            uint64_t now = now_ns(); /* the print may have taken a moment: do not rush to catch up */
            for (int c = 0; c < 2; c++) if (m[c].next < now) m[c].next = now;
            continue;
        }
        spin_until(t);
        int fire[2];
        for (int c = 0; c < 2; c++) {
            fire[c] = busy[c] && m[c].next <= t + 1000; /* steps due within 1 us go out together */
            if (fire[c]) gpio_set(m[c].step_pin);
        }
        spin_until(t + 2000);
        for (int c = 0; c < 2; c++) {
            if (!fire[c]) continue;
            gpio_clr(m[c].step_pin);
            m[c].next += period_ns(&m[c], acc);
            m[c].n++;
        }
        heartbeat(now_ns());
    }
    double secs = (now_ns() - t0) / 1e9;

    gpio_clr(PIN_MOTOR_ENABLE_REQ);
    gpio_clr(PIN_DIR_A);
    gpio_clr(PIN_DIR_B);
    gpio_clr(PIN_HEARTBEAT);
    printf("jog: %s A=%.2f B=%.2f mm in %.1f s\n", stop_flag ? "STOPPED after:" : "done:", mm_of(&m[0]), mm_of(&m[1]), secs);
    return 0;
}
