/* doser: one process per pump channel (SCHED_FIFO 40). Executes the motor steps
 * the guardian decides each 10 ms tick: STEP/DIR pulses to the A4988 on the Pi,
 * or step counts into simrig. It holds no dosing logic of its own, so a crash
 * here can only stop motion, never cause it: the guardian notices the missing
 * reply, stops the channel, and HAM restarts the doser.
 *
 *   doser -c A|B [-sim] */
#include <errno.h>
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

static int ch, use_sim, sim_coid = -1;
static int64_t total;

static int step_sim(int steps, double spm) {
    if (sim_coid == -1) sim_coid = name_open(EDDY_NAME_SIMRIG, 0);
    if (sim_coid == -1) return -1;
    msg_sim_step_t m = {MSG_SIM_STEP, (int16_t)ch, steps, spm};
    if (MsgSend(sim_coid, &m, sizeof m, NULL, 0) == -1) {
        name_close(sim_coid);
        sim_coid = -1;
        return -1;
    }
    return 0;
}

static void step_hw(int steps) {
    int pin_step = ch ? PIN_STEP_B : PIN_STEP_A, pin_dir = ch ? PIN_DIR_B : PIN_DIR_A;
    if (steps < 0) gpio_clr(pin_dir); else gpio_set(pin_dir); /* high = push the plunger */
    nanospin_ns(1000); /* A4988: DIR setup time before STEP */
    for (int i = 0; i < abs(steps); i++) {
        gpio_set(pin_step);
        nanospin_ns(2000); /* A4988 needs at least 1 us high and 1 us low */
        gpio_clr(pin_step);
        nanospin_ns(2000);
    }
}

typedef union {
    uint16_t type;
    struct _pulse pulse;
    msg_doser_steps_t steps;
} rx_t;

int main(int argc, char **argv) {
    ch = -1;
    for (int i = 1; i < argc; i++) {
        if (!strcmp(argv[i], "-c") && i + 1 < argc) ch = (argv[i + 1][0] == 'B') ? 1 : (argv[i + 1][0] == 'A') ? 0 : -1, i++;
        else if (!strcmp(argv[i], "-sim")) use_sim = 1;
    }
    if (ch < 0) { fprintf(stderr, "usage: doser -c A|B [-sim]\n"); return 2; }
    char who[8];
    snprintf(who, sizeof who, "doser%c", 'A' + ch);
    if (set_fifo(40) != 0) log_line(who, "warning: SCHED_FIFO 40 refused");
    if (!use_sim) {
        if (ThreadCtl(_NTO_TCTL_IO, 0) == -1 || gpio_open() != 0) {
            log_line(who, "GPIO access refused (needs I/O privity and MEM_PHYS ability)");
            return 1;
        }
        gpio_mode(ch ? PIN_STEP_B : PIN_STEP_A, 1);
        gpio_mode(ch ? PIN_DIR_B : PIN_DIR_A, 1);
    }
    name_attach_t *att = name_attach(NULL, ch ? EDDY_NAME_DOSER_B : EDDY_NAME_DOSER_A, 0);
    if (!att) { log_line(who, "name_attach failed: %s", strerror(errno)); return 1; }
    log_line(who, "ready (%s)", use_sim ? "simulated rig" : "A4988 STEP/DIR");

    rx_t m;
    for (;;) {
        int rcvid = MsgReceive(att->chid, &m, sizeof m, NULL);
        if (rcvid == -1) continue;
        if (rcvid == 0) {
            if (m.pulse.code == _PULSE_CODE_DISCONNECT) ConnectDetach(m.pulse.scoid);
            continue;
        }
        if (m.type == _IO_CONNECT) { MsgReply(rcvid, EOK, NULL, 0); continue; }
        if (m.type != MSG_DOSER_STEPS) { MsgError(rcvid, ENOSYS); continue; }
        rep_doser_t r = {0, 0};
        if (m.steps.steps) {
            if (use_sim) r.ok = step_sim(m.steps.steps, m.steps.spm) == 0 ? 0 : -1;
            else step_hw(m.steps.steps);
            if (r.ok == 0) total += m.steps.steps;
        }
        r.total_steps = total;
        MsgReply(rcvid, EOK, &r, sizeof r);
    }
}
