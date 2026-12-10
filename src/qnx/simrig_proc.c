/* simrig: the simulated rig as a QNX process. Stands in for the syringes,
 * tubing, shared line and pressure sensors when there is no hardware (virtual
 * target, or -sim on the Pi). Advances the physics in real time (10 ms steps);
 * dosers push motor steps into it, press_rm reads pressures from it, and the
 * guardian can block a line or kill a sensor for fault-injection demos.
 *
 *   simrig [-s seed] */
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

#include "../core/rig_sim.h"
#include "ipc.h"

static rig_sim_t sim;
static int sensor_dead[2];
static uint64_t sim_t0;
static pthread_mutex_t lk = PTHREAD_MUTEX_INITIALIZER;

static void *physics(void *arg) {
    (void)arg;
    set_fifo(25);
    struct timespec next;
    clock_gettime(CLOCK_MONOTONIC, &next);
    for (;;) {
        next.tv_nsec += 10000000;
        if (next.tv_nsec >= 1000000000) { next.tv_nsec -= 1000000000; next.tv_sec++; }
        clock_nanosleep(CLOCK_MONOTONIC, TIMER_ABSTIME, &next, NULL);
        pthread_mutex_lock(&lk);
        sim_advance(&sim, 10);
        pthread_mutex_unlock(&lk);
    }
    return NULL;
}

typedef union {
    uint16_t type;
    struct _pulse pulse;
    msg_sim_step_t step;
    msg_sim_read_t read;
    msg_sim_ctrl_t ctrl;
} rx_t;

int main(int argc, char **argv) {
    sim_params_t p;
    memset(&p, 0, sizeof p);
    p.shared_line_ml = 1.0;
    p.seed = 1;
    for (int i = 1; i < argc; i++)
        if (!strcmp(argv[i], "-s") && i + 1 < argc) p.seed = (uint32_t)atoi(argv[++i]);
    for (int i = 0; i < 2; i++) { /* same rig as the host simulator (src/hostsim/hostsim.c) */
        p.ch[i].compliance_ul_per_mmhg = 3.5;
        p.ch[i].resistance_mmhg_per_mlh = 3.0;
        p.ch[i].noise_mmhg = 0.3;
        p.ch[i].stiction_mmhg = 0.2;
        p.ch[i].own_line_ml = 0.5;
    }
    sim_init(&sim, &p);
    sim_t0 = now_ms();

    name_attach_t *att = name_attach(NULL, EDDY_NAME_SIMRIG, 0);
    if (!att) { log_line("simrig", "name_attach failed: %s", strerror(errno)); return 1; }
    pthread_t th;
    pthread_create(&th, NULL, physics, NULL);
    log_line("simrig", "ready (seed %u)", p.seed);

    rx_t m;
    for (;;) {
        int rcvid = MsgReceive(att->chid, &m, sizeof m, NULL);
        if (rcvid == -1) continue;
        if (rcvid == 0) {
            if (m.pulse.code == _PULSE_CODE_DISCONNECT) ConnectDetach(m.pulse.scoid);
            continue;
        }
        if (m.type == _IO_CONNECT) { MsgReply(rcvid, EOK, NULL, 0); continue; }
        switch (m.type) {
        case MSG_SIM_STEP:
            if (m.step.ch < 0 || m.step.ch > 1) { MsgError(rcvid, EINVAL); break; }
            pthread_mutex_lock(&lk);
            sim_step_motor(&sim, m.step.ch, m.step.steps, m.step.spm);
            pthread_mutex_unlock(&lk);
            MsgReply(rcvid, EOK, NULL, 0);
            break;
        case MSG_SIM_READ: {
            if (m.read.ch < 0 || m.read.ch > 1) { MsgError(rcvid, EINVAL); break; }
            press_sample_t s;
            pthread_mutex_lock(&lk);
            s.mmhg = sim_pressure(&sim, m.read.ch);
            pthread_mutex_unlock(&lk);
            s.t_ms = now_ms();
            s.valid = !sensor_dead[m.read.ch];
            MsgReply(rcvid, EOK, &s, sizeof s);
            break;
        }
        case MSG_SIM_CTRL:
            if (m.ctrl.ch < 0 || m.ctrl.ch > 1) { MsgError(rcvid, EINVAL); break; }
            pthread_mutex_lock(&lk);
            if (m.ctrl.what == SIM_OCCLUDE) sim_set_occlusion(&sim, m.ctrl.ch, m.ctrl.on);
            else if (m.ctrl.what == SIM_SENSOR) sensor_dead[m.ctrl.ch] = !m.ctrl.on;
            pthread_mutex_unlock(&lk);
            log_line("simrig", "%s %c %s", m.ctrl.what == SIM_OCCLUDE ? "occlude" : "sensor",
                     'A' + m.ctrl.ch, m.ctrl.on ? "on" : "off");
            MsgReply(rcvid, EOK, NULL, 0);
            break;
        default:
            MsgError(rcvid, ENOSYS);
        }
    }
}
