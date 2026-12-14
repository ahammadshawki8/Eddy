/* clamp: drives the two gear-motor cams that pinch the IV tubing, so occlusion
 * trials on the real rig can be started and released by command (the hardware
 * counterpart of simrig's occlusion). Each cam motor sits on an H-bridge:
 * IN1 high = turn toward closed, IN2 high = turn toward open, both low = stop.
 * A move runs for -t milliseconds (time to turn the cam from open to closed;
 * measure it once on the rig, test T6). Moves run in a worker thread, so the
 * guardian's request returns at once and its control loop never waits.
 *
 *   clamp [-t ms] [-ta ms] [-tb ms] [-tca ms] [-toa ms] [-tcb ms] [-tob ms]
 *     -t all moves; -ta/-tb one clamp; -tca/-toa clamp A close/open; -tcb/-tob clamp B close/open */
#include <errno.h>
#include <pthread.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>
#include <unistd.h>
#include <sys/dispatch.h>
#include <sys/iomsg.h>
#include <sys/neutrino.h>

#include "../core/config.h"
#include "gpio_bcm2711.h"
#include "ipc.h"

static int move_ms = 700, move_ch_ms[2] = {0, 0}, move_dir_ms[2][2]; /* [ch][close] */
static pthread_mutex_t lk = PTHREAD_MUTEX_INITIALIZER;
static pthread_cond_t cv = PTHREAD_COND_INITIALIZER;
static int want[2] = {-1, -1}; /* -1 none, 0 open, 1 close */

static void pins(int ch, int *in1, int *in2) {
    *in1 = ch ? PIN_CLAMP_B_IN1 : PIN_CLAMP_A_IN1;
    *in2 = ch ? PIN_CLAMP_B_IN2 : PIN_CLAMP_A_IN2;
}

static void *worker(void *arg) {
    (void)arg;
    for (;;) {
        pthread_mutex_lock(&lk);
        while (want[0] < 0 && want[1] < 0) pthread_cond_wait(&cv, &lk);
        int ch = want[0] >= 0 ? 0 : 1, close = want[ch];
        want[ch] = -1;
        pthread_mutex_unlock(&lk);
        int in1, in2;
        pins(ch, &in1, &in2);
        if (close) { gpio_clr(in2); gpio_set(in1); } else { gpio_clr(in1); gpio_set(in2); }
        int ms = move_dir_ms[ch][close];
        struct timespec ts = {ms / 1000, (ms % 1000) * 1000000L};
        nanosleep(&ts, NULL);
        gpio_clr(in1);
        gpio_clr(in2);
        log_line("clamp", "line %c %s", 'A' + ch, close ? "pinched" : "released");
    }
    return NULL;
}

typedef union {
    uint16_t type;
    struct _pulse pulse;
    msg_sim_ctrl_t ctrl;
} rx_t;

int main(int argc, char **argv) {
    for (int i = 1; i < argc; i++)
        if (!strcmp(argv[i], "-t") && i + 1 < argc) move_ms = atoi(argv[++i]);
        else if (!strcmp(argv[i], "-ta") && i + 1 < argc) move_ch_ms[0] = atoi(argv[++i]);
        else if (!strcmp(argv[i], "-tb") && i + 1 < argc) move_ch_ms[1] = atoi(argv[++i]);
        else if (!strcmp(argv[i], "-tca") && i + 1 < argc) move_dir_ms[0][1] = atoi(argv[++i]);
        else if (!strcmp(argv[i], "-toa") && i + 1 < argc) move_dir_ms[0][0] = atoi(argv[++i]);
        else if (!strcmp(argv[i], "-tcb") && i + 1 < argc) move_dir_ms[1][1] = atoi(argv[++i]);
        else if (!strcmp(argv[i], "-tob") && i + 1 < argc) move_dir_ms[1][0] = atoi(argv[++i]);
    for (int c = 0; c < 2; c++)
        for (int d = 0; d < 2; d++) {
            if (!move_dir_ms[c][d]) move_dir_ms[c][d] = move_ch_ms[c] ? move_ch_ms[c] : move_ms;
            if (move_dir_ms[c][d] < 50 || move_dir_ms[c][d] > 5000) { fprintf(stderr, "clamp: move times must be 50 to 5000 ms\n"); return 2; }
        }
    if (ThreadCtl(_NTO_TCTL_IO, 0) == -1 || gpio_open() != 0) {
        log_line("clamp", "GPIO access refused (needs I/O privity and MEM_PHYS ability)");
        return 1;
    }
    for (int ch = 0; ch < 2; ch++) {
        int in1, in2;
        pins(ch, &in1, &in2);
        gpio_mode(in1, 1);
        gpio_mode(in2, 1);
        gpio_clr(in1);
        gpio_clr(in2);
    }
    name_attach_t *att = name_attach(NULL, EDDY_NAME_CLAMP, 0);
    if (!att) { log_line("clamp", "name_attach failed: %s", strerror(errno)); return 1; }
    pthread_t th;
    pthread_create(&th, NULL, worker, NULL);
    log_line("clamp", "ready (A close %d / open %d ms, B close %d / open %d ms)", move_dir_ms[0][1], move_dir_ms[0][0],
             move_dir_ms[1][1], move_dir_ms[1][0]);

    rx_t m;
    for (;;) {
        int rcvid = MsgReceive(att->chid, &m, sizeof m, NULL);
        if (rcvid == -1) continue;
        if (rcvid == 0) {
            if (m.pulse.code == _PULSE_CODE_DISCONNECT) ConnectDetach(m.pulse.scoid);
            continue;
        }
        if (m.type == _IO_CONNECT) { MsgReply(rcvid, EOK, NULL, 0); continue; }
        if (m.type != MSG_SIM_CTRL || m.ctrl.what != SIM_OCCLUDE || m.ctrl.ch < 0 || m.ctrl.ch > 1) {
            MsgError(rcvid, EINVAL);
            continue;
        }
        pthread_mutex_lock(&lk);
        want[m.ctrl.ch] = m.ctrl.on ? 1 : 0;
        pthread_cond_signal(&cv);
        pthread_mutex_unlock(&lk);
        MsgReply(rcvid, EOK, NULL, 0);
    }
}
