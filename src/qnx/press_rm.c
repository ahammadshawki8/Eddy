/* press_rm: pressure resource manager. Publishes /dev/eddy/press0 (channel A)
 * and /dev/eddy/press1 (channel B); each read() returns the newest
 * press_sample_t for that channel. A sampler thread at SCHED_FIFO 30 refreshes
 * both channels at 10 Hz, from the HX710B chips on the Pi or from simrig.
 *
 *   press_rm -sim
 *   press_rm [-k counts_per_mmhg] [-ka n] [-kb n] [-dummyb]   (-ka/-kb: one channel's scale;
 *                                      hardware: zeroes itself over the first second,
 *                                      so start it with the lines open to air)
 *
 * -dummyb: demo stand-in for a broken sensor B. Channel B's pins are left alone and
 * B reports a steady synthetic pressure (about 0 mmHg with a small slow wobble), so
 * pump B can run. B's line is then NOT monitored: a blockage on B is not detected.
 *
 * If press_rm dies, the guardian stops getting fresh samples and raises
 * SENSOR_FAULT within 500 ms; HAM restarts press_rm. */
#include <errno.h>
#include <math.h>
#include <pthread.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>
#include <unistd.h>
#include <sys/dispatch.h>
#include <sys/iofunc.h>
#include <sys/neutrino.h>
#include <sys/stat.h>

#include "../core/config.h"
#include "../core/hx710b.h"
#include "gpio_bcm2711.h"
#include "ipc.h"

static int use_sim;
static int dummy_b; /* -dummyb: synthetic channel B, see the header */
static int sim_coid = -1;
static hx_cal_t cal[2];
static press_sample_t latest[2];
static pthread_mutex_t lk = PTHREAD_MUTEX_INITIALIZER;
static iofunc_attr_t attr[2];
static uint64_t frames_bad;

static int read_hw(int ch, float *mmhg) {
    int clk = ch ? PIN_HX_B_CLK : PIN_HX_A_CLK, data = ch ? PIN_HX_B_DATA : PIN_HX_A_DATA;
    uint32_t raw, high;
    if (hx_read_frame(clk, data, 25, 150, &raw, &high) != 0 || !hx710b_frame_ok(high) || !hx710b_raw_ok(raw)) {
        frames_bad++;
        return -1;
    }
    *mmhg = hx_to_mmhg(&cal[ch], hx710b_decode(raw));
    return 0;
}

/* Stand-in for sensor B: a line at rest, around 0 mmHg like sensor A when idle:
 * slow wobbles of 0.25 and 0.12 mmHg, a small ripple and a little noise. Its 10 s
 * means stay well inside the SD2 band and far below the blockage limit, so no
 * detector fires on it. */
static float dummy_mmhg(void) {
    static unsigned seed = 12345u;
    double t = now_ms() / 1000.0;
    seed = seed * 1103515245u + 12345u;
    double noise = ((seed >> 16) & 0x7fff) / 32767.0 - 0.5; /* -0.5 .. 0.5 */
    return (float)(0.25 * sin(2 * M_PI * t / 37.0) + 0.12 * sin(2 * M_PI * t / 11.3) + 0.05 * sin(2 * M_PI * t / 3.7) + 0.12 * noise);
}

static int read_sim(int ch, press_sample_t *s) {
    if (sim_coid == -1) sim_coid = name_open(EDDY_NAME_SIMRIG, 0);
    if (sim_coid == -1) return -1;
    msg_sim_read_t m = {MSG_SIM_READ, (int16_t)ch};
    if (MsgSend(sim_coid, &m, sizeof m, s, sizeof *s) == -1) {
        name_close(sim_coid);
        sim_coid = -1;
        return -1;
    }
    return 0;
}

static void *sampler(void *arg) {
    (void)arg;
    if (set_fifo(30) != 0) log_line("press_rm", "warning: SCHED_FIFO 30 refused");
    struct timespec next;
    clock_gettime(CLOCK_MONOTONIC, &next);
    for (;;) {
        next.tv_nsec += 1000000000 / SAMPLE_HZ;
        if (next.tv_nsec >= 1000000000) { next.tv_nsec -= 1000000000; next.tv_sec++; }
        clock_nanosleep(CLOCK_MONOTONIC, TIMER_ABSTIME, &next, NULL);
        for (int ch = 0; ch < 2; ch++) {
            press_sample_t s = {0, 0.0f, 0};
            if (use_sim) {
                if (read_sim(ch, &s) != 0) s.valid = 0;
            } else if (ch == 1 && dummy_b) {
                s.valid = 1;
                s.mmhg = dummy_mmhg();
            } else {
                float p;
                s.valid = read_hw(ch, &p) == 0;
                s.mmhg = s.valid ? p : 0.0f;
            }
            s.t_ms = now_ms();
            pthread_mutex_lock(&lk);
            if (s.valid) latest[ch] = s; /* an invalid frame keeps the old sample: it ages out */
            pthread_mutex_unlock(&lk);
        }
    }
    return NULL;
}

static int io_read(resmgr_context_t *ctp, io_read_t *msg, RESMGR_OCB_T *ocb) {
    int status = iofunc_read_verify(ctp, msg, ocb, NULL);
    if (status != EOK) return status;
    if ((msg->i.xtype & _IO_XTYPE_MASK) != _IO_XTYPE_NONE) return ENOSYS;
    int ch = (((iofunc_ocb_t *)ocb)->attr == &attr[1]) ? 1 : 0;
    static press_sample_t out; /* one dispatch thread: a static reply buffer is safe */
    pthread_mutex_lock(&lk);
    out = latest[ch];
    pthread_mutex_unlock(&lk);
    size_t n = msg->i.nbytes < sizeof out ? msg->i.nbytes : sizeof out;
    _IO_SET_READ_NBYTES(ctp, n);
    SETIOV(ctp->iov, &out, n);
    return _RESMGR_NPARTS(1);
}

static void zero_hw(void) {
    for (int ch = 0; ch < 2; ch++) {
        if (ch == 1 && dummy_b) {
            log_line("press_rm", "channel B: STAND-IN signal (-dummyb), sensor B not read, line B not monitored");
            continue;
        }
        int clk = ch ? PIN_HX_B_CLK : PIN_HX_A_CLK, data = ch ? PIN_HX_B_DATA : PIN_HX_A_DATA;
        gpio_mode(clk, 1);
        gpio_clr(clk);
        gpio_mode(data, 0);
        gpio_pull(data, GPIO_PULL_UP); /* no sensor: DATA stays high, the read times out */
        int64_t sum = 0;
        int n = 0;
        for (int i = 0; i < 10; i++) {
            uint32_t raw, high;
            if (hx_read_frame(clk, data, 25, 200, &raw, &high) == 0 && hx710b_frame_ok(high) && hx710b_raw_ok(raw)) {
                sum += hx710b_decode(raw);
                n++;
            }
        }
        cal[ch].zero_counts = n ? (int32_t)(sum / n) : 0;
        log_line("press_rm", "channel %c zero %d counts from %d frames", 'A' + ch, cal[ch].zero_counts, n);
    }
}

int main(int argc, char **argv) {
    double k = 1.0, kch[2] = {0, 0};
    for (int i = 1; i < argc; i++) {
        if (!strcmp(argv[i], "-sim")) use_sim = 1;
        else if (!strcmp(argv[i], "-k") && i + 1 < argc) k = atof(argv[++i]);
        else if (!strcmp(argv[i], "-ka") && i + 1 < argc) kch[0] = atof(argv[++i]);
        else if (!strcmp(argv[i], "-kb") && i + 1 < argc) kch[1] = atof(argv[++i]);
        else if (!strcmp(argv[i], "-dummyb")) dummy_b = 1;
    }
    for (int c = 0; c < 2; c++) cal[c].counts_per_mmhg = kch[c] != 0 ? kch[c] : k;
    if (!use_sim) {
        if (ThreadCtl(_NTO_TCTL_IO, 0) == -1 || gpio_open() != 0) {
            log_line("press_rm", "GPIO access refused (needs I/O privity and MEM_PHYS ability)");
            return 1;
        }
        zero_hw();
    }

    dispatch_t *dpp = dispatch_create();
    if (!dpp) { log_line("press_rm", "dispatch_create failed"); return 1; }
    static resmgr_connect_funcs_t cf;
    static resmgr_io_funcs_t iof;
    iofunc_func_init(_RESMGR_CONNECT_NFUNCS, &cf, _RESMGR_IO_NFUNCS, &iof);
    iof.read = io_read;
    resmgr_attr_t ra;
    memset(&ra, 0, sizeof ra);
    ra.nparts_max = 1;
    ra.msg_max_size = 2048;
    for (int ch = 0; ch < 2; ch++) {
        char path[32];
        snprintf(path, sizeof path, "%s%d", EDDY_PRESS_PATH, ch);
        iofunc_attr_init(&attr[ch], S_IFCHR | 0444, NULL, NULL);
        if (resmgr_attach(dpp, &ra, path, _FTYPE_ANY, 0, &cf, &iof, &attr[ch]) == -1) {
            log_line("press_rm", "resmgr_attach %s failed: %s", path, strerror(errno));
            return 1;
        }
    }
    pthread_t th;
    pthread_create(&th, NULL, sampler, NULL);
    log_line("press_rm", "serving %s0 and %s1 (%s)", EDDY_PRESS_PATH, EDDY_PRESS_PATH, use_sim ? "simulated rig" : "HX710B");

    dispatch_context_t *ctp = dispatch_context_alloc(dpp);
    for (;;) {
        if ((ctp = dispatch_block(ctp)) == NULL) continue;
        dispatch_handler(ctp);
    }
}
