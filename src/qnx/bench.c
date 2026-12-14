/* bench: direct hardware tests for the test panel (tools/testpanel). Run as root on the Pi.
 *
 * For bench testing only, with no patient line connected. These commands drive the
 * pins themselves, so they refuse to run while the Eddy processes that own those
 * pins are running (guardian for the motor lines, press_rm for the sensors,
 * clamp for the clamp lines).
 *
 *   bench stream [-hz 10]          one JSON line per sample: both sensors' raw counts,
 *                                  the power-fail pin and the motor lines, until killed
 *   bench clamp A|B close|open [ms] run one clamp motor for ms (default 700)
 *   bench enable [ms]              hold the motor request with a live heartbeat (default 2000):
 *                                  the Arduino enables both Driver Boards (motors go stiff)
 *   bench hbloss [ms]              request the motors, then freeze the heartbeat for ms (default
 *                                  2000): the Arduino must cut the Driver Boards and sound the
 *                                  buzzer for that long (also the buzzer test)
 *   bench alarm [ms]               Eddy alarm line test: hold Pi pin 12 (GPIO18 -> Arduino D4)
 *                                  high for ms (default 3000): the Arduino (new firmware) double-beeps
 *   bench dir A|B [ms]             DIR wire check: hold that motor's DIR pin HIGH (forward) for
 *                                  ms (default 10000), then LOW (back) for ms; measure it at the
 *                                  driver's DIR pin (a3 for A, a14 for B): 3.3 V, then 0 V
 *   bench status                   one JSON line: pin levels, which Eddy processes run */
#include <errno.h>
#include <signal.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>
#include <unistd.h>
#include <sys/dispatch.h>
#include <sys/neutrino.h>

#include "../core/config.h"
#include "../core/hx710b.h"
#include "gpio_bcm2711.h"
#include "ipc.h"

static volatile sig_atomic_t stop_flag;
static void on_signal(int s) { (void)s; stop_flag = 1; }

static long mono_ms(void) {
    struct timespec ts;
    clock_gettime(CLOCK_MONOTONIC, &ts);
    return ts.tv_sec * 1000L + ts.tv_nsec / 1000000L;
}
static void sleep_ms(long ms) {
    struct timespec ts = {ms / 1000, (ms % 1000) * 1000000L};
    nanosleep(&ts, NULL);
}

static int name_running(const char *name) {
    int c = name_open(name, 0);
    if (c == -1) return 0;
    name_close(c);
    return 1;
}
static int press_running(void) { return access("/dev/eddy/press0", F_OK) == 0; }

static int need_free(int guardian, int press, int clamp) {
    if (guardian && name_running(EDDY_NAME_GUARDIAN)) {
        fprintf(stderr, "bench: the guardian is running; switch the panel to Bench mode first\n");
        return 1;
    }
    if (press && press_running()) {
        fprintf(stderr, "bench: press_rm is running; switch the panel to Bench mode first\n");
        return 1;
    }
    if (clamp && name_running(EDDY_NAME_CLAMP)) {
        fprintf(stderr, "bench: the clamp process is running; switch the panel to Bench mode first\n");
        return 1;
    }
    return 0;
}

/* One frame from one sensor. Writes "null" when the chip never became ready or
 * the frame looks like a floating or shorted data line. */
static void read_sensor(int clk, int data, char *out, size_t n) {
    uint32_t raw = 0, high = 0;
    if (hx_read_frame(clk, data, 25, 120, &raw, &high) != 0 || !hx710b_raw_ok(raw)) {
        snprintf(out, n, "null");
        return;
    }
    snprintf(out, n, "%d", (int)hx710b_decode(raw));
}

static int cmd_stream(int hz) {
    if (need_free(0, 1, 0)) return 1;
    gpio_mode(PIN_HX_A_CLK, 1); gpio_clr(PIN_HX_A_CLK);
    gpio_mode(PIN_HX_B_CLK, 1); gpio_clr(PIN_HX_B_CLK);
    gpio_mode(PIN_HX_A_DATA, 0); gpio_mode(PIN_HX_B_DATA, 0);
    gpio_mode(PIN_POWER_FAIL, 0);
    setvbuf(stdout, NULL, _IOLBF, 0);
    long period = 1000 / hz, t0 = mono_ms(), next = t0;
    while (!stop_flag) {
        char a[16], b[16];
        read_sensor(PIN_HX_A_CLK, PIN_HX_A_DATA, a, sizeof a);
        read_sensor(PIN_HX_B_CLK, PIN_HX_B_DATA, b, sizeof b);
        if (printf("{\"t\":\"bench\",\"ms\":%ld,\"a\":%s,\"b\":%s,\"mains\":%d,\"req\":%d}\n", mono_ms() - t0, a, b,
                   gpio_get(PIN_POWER_FAIL), gpio_get(PIN_MOTOR_ENABLE_REQ)) < 0)
            break; /* the panel went away */
        next += period;
        long wait = next - mono_ms();
        if (wait > 0) sleep_ms(wait);
        else next = mono_ms();
    }
    return 0;
}

static int cmd_clamp(int ch, int close, int ms) {
    if (need_free(0, 0, 1)) return 1;
    int in1 = ch ? PIN_CLAMP_B_IN1 : PIN_CLAMP_A_IN1, in2 = ch ? PIN_CLAMP_B_IN2 : PIN_CLAMP_A_IN2;
    gpio_clr(in1); gpio_clr(in2);
    gpio_mode(in1, 1); gpio_mode(in2, 1);
    if (close) gpio_set(in1); else gpio_set(in2);
    long end = mono_ms() + ms;
    while (!stop_flag && mono_ms() < end) sleep_ms(5);
    gpio_clr(in1); gpio_clr(in2);
    printf("clamp %c %s for %d ms%s\n", 'A' + ch, close ? "closed" : "opened", ms, stop_flag ? " (stopped early)" : "");
    return 0;
}

/* REQ high with the heartbeat toggling every 20 ms for ms; returns early on a signal. */
static void hold_enabled(long ms) {
    int lvl = 0;
    gpio_set(PIN_MOTOR_ENABLE_REQ);
    long end = mono_ms() + ms;
    while (!stop_flag && mono_ms() < end) {
        lvl = !lvl;
        if (lvl) gpio_set(PIN_HEARTBEAT); else gpio_clr(PIN_HEARTBEAT);
        sleep_ms(20);
    }
}

static void motor_lines_out(void) {
    gpio_clr(PIN_MOTOR_ENABLE_REQ); gpio_clr(PIN_HEARTBEAT);
    gpio_mode(PIN_MOTOR_ENABLE_REQ, 1); gpio_mode(PIN_HEARTBEAT, 1);
}

static int cmd_enable(long ms) {
    if (need_free(1, 0, 0)) return 1;
    motor_lines_out();
    hold_enabled(ms);
    gpio_clr(PIN_MOTOR_ENABLE_REQ); gpio_clr(PIN_HEARTBEAT);
    printf("motors enabled for %ld ms, then released\n", ms);
    return 0;
}

static int cmd_hbloss(long ms) {
    if (need_free(1, 0, 0)) return 1;
    motor_lines_out();
    hold_enabled(1000);
    if (!stop_flag) {
        printf("heartbeat frozen with the request still high: the Arduino should cut the motors and beep\n");
        fflush(stdout);
        long end = mono_ms() + ms;
        while (!stop_flag && mono_ms() < end) sleep_ms(10);
    }
    gpio_clr(PIN_MOTOR_ENABLE_REQ); gpio_clr(PIN_HEARTBEAT);
    printf("request released\n");
    return 0;
}

static int cmd_alarm(long ms) {
    if (need_free(1, 0, 0)) return 1;
    gpio_mode(PIN_BUZZER, 1);
    gpio_set(PIN_BUZZER);
    printf("alarm line high: the Arduino should double-beep\n");
    fflush(stdout);
    long end = mono_ms() + ms;
    while (!stop_flag && mono_ms() < end) sleep_ms(10);
    gpio_clr(PIN_BUZZER);
    printf("alarm line low\n");
    return 0;
}

static int cmd_dir(int ch, long ms) {
    if (need_free(1, 0, 0)) return 1;
    int pin = ch ? PIN_DIR_B : PIN_DIR_A;
    gpio_mode(pin, 1);
    gpio_set(pin);
    printf("DIR %c HIGH (forward) for %ld s: the meter at %s should read about 3.3 V\n", 'A' + ch, ms / 1000, ch ? "a14" : "a3");
    fflush(stdout);
    long end = mono_ms() + ms;
    while (!stop_flag && mono_ms() < end) sleep_ms(20);
    if (!stop_flag) {
        gpio_clr(pin);
        printf("DIR %c LOW (back) for %ld s: the meter should read 0 V\n", 'A' + ch, ms / 1000);
        fflush(stdout);
        end = mono_ms() + ms;
        while (!stop_flag && mono_ms() < end) sleep_ms(20);
    }
    gpio_clr(pin);
    printf("DIR %c check done\n", 'A' + ch);
    return 0;
}

static int cmd_status(void) {
    printf("{\"t\":\"status\",\"guardian\":%d,\"press_rm\":%d,\"clamp\":%d,\"doserA\":%d,\"doserB\":%d,"
           "\"mains\":%d,\"req\":%d,\"hb\":%d}\n",
           name_running(EDDY_NAME_GUARDIAN), press_running(), name_running(EDDY_NAME_CLAMP),
           name_running(EDDY_NAME_DOSER_A), name_running(EDDY_NAME_DOSER_B),
           gpio_get(PIN_POWER_FAIL), gpio_get(PIN_MOTOR_ENABLE_REQ), gpio_get(PIN_HEARTBEAT));
    return 0;
}

int main(int argc, char **argv) {
    if (argc < 2) goto usage;
    if (ThreadCtl(_NTO_TCTL_IO, 0) == -1 || gpio_open() != 0) {
        fprintf(stderr, "bench: no GPIO access (run as root)\n");
        return 1;
    }
    signal(SIGTERM, on_signal);
    signal(SIGINT, on_signal);
    signal(SIGHUP, on_signal);
    signal(SIGPIPE, on_signal);
    if (!strcmp(argv[1], "stream")) {
        int hz = 10;
        if (argc > 3 && !strcmp(argv[2], "-hz")) hz = atoi(argv[3]);
        if (hz < 1 || hz > 20) hz = 10;
        return cmd_stream(hz);
    }
    if (!strcmp(argv[1], "clamp") && argc >= 4) {
        int ch = argv[2][0] == 'B' ? 1 : argv[2][0] == 'A' ? 0 : -1;
        int close = !strcmp(argv[3], "close") ? 1 : !strcmp(argv[3], "open") ? 0 : -1;
        int ms = argc > 4 ? atoi(argv[4]) : 700;
        if (ch < 0 || close < 0 || ms < 50 || ms > 5000) goto usage;
        return cmd_clamp(ch, close, ms);
    }
    if (!strcmp(argv[1], "enable")) {
        long ms = argc > 2 ? atol(argv[2]) : 2000;
        if (ms < 100 || ms > 30000) goto usage;
        return cmd_enable(ms);
    }
    if (!strcmp(argv[1], "hbloss")) {
        long ms = argc > 2 ? atol(argv[2]) : 2000;
        if (ms < 500 || ms > 30000) goto usage;
        return cmd_hbloss(ms);
    }
    if (!strcmp(argv[1], "alarm")) {
        long ms = argc > 2 ? atol(argv[2]) : 3000;
        if (ms < 500 || ms > 30000) goto usage;
        return cmd_alarm(ms);
    }
    if (!strcmp(argv[1], "status")) return cmd_status();
    if (!strcmp(argv[1], "dir") && argc >= 3 && (argv[2][0] == 'A' || argv[2][0] == 'B')) {
        long ms = argc > 3 ? atol(argv[3]) : 10000;
        if (ms < 1000 || ms > 60000) goto usage;
        return cmd_dir(argv[2][0] == 'B', ms);
    }
usage:
    fprintf(stderr, "usage: bench stream [-hz n] | clamp A|B close|open [ms] | enable [ms] | hbloss [ms] | alarm [ms] | dir A|B [ms] | status\n");
    return 2;
}
