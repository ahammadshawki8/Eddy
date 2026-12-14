/* guardian: the single authority over both channels (SCHED_FIFO 35).
 * A QNX timer delivers a pulse every 10 ms; each tick reads /dev/eddy/press0|1
 * (press_rm), runs the tested control core (g_tick: line model, detectors,
 * Interaction Guard, alarms), sends the decided motor steps to doser A and B,
 * drives the heartbeat the Arduino supervisor watches, and journals state with
 * fsync so a power cut loses nothing. The bridge talks only to this process.
 *
 *   guardian [-sim] [-j journal] [-trials] [-thr mmHg] [-noml]   (-thr: fixed blockage limit, default 300;
 *   -noml: the ML detector scores but never alarms)
 *
 * On start it recovers the journal: every channel comes back PAUSED and needs
 * one RESUME. If a doser stops answering, that channel is paused at once. */
#include <errno.h>
#include <fcntl.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>
#include <unistd.h>
#include <sys/dispatch.h>
#include <sys/iomsg.h>
#include <sys/neutrino.h>
#include <sys/stat.h>

#include "../core/config.h"
#include "../core/guardian.h"
#include "../core/journal.h"
#include "../core/proto.h"
#include "gpio_bcm2711.h"
#include "ipc.h"

#define PULSE_TICK (_PULSE_CODE_MINAVAIL + 1)
#define RING 512
#define LINE 1024
#define JMAX 200000

static guardian_t g;
static int noml; /* -noml: ML detector scores but never alarms */
static int use_sim, allow_trials, hw;
static const char *jpath = EDDY_JOURNAL_PATH;
static int jfd = -1;
static uint32_t jseq;
static int press_fd[2] = {-1, -1};
static int doser_coid[2] = {-1, -1};
static int sim_coid = -1;
static int clamp_coid = -1;
static int doser_down[2];
static press_sample_t in[2];
static uint64_t t_now, next_tel, next_state;
static int last_mains = 1;

static struct { uint32_t seq; char line[LINE]; } ring[RING];
static uint32_t seq;

static void push_line(const char *s) {
    seq++;
    ring[seq % RING].seq = seq;
    snprintf(ring[seq % RING].line, LINE, "%s", s);
}

static void push_evt(const char *kind, int ch, const char *detail) {
    char out[256];
    snprintf(out, sizeof out, "{\"t\":\"evt\",\"ts\":%llu,\"kind\":\"%s\",\"ch\":\"%s\",\"alarms\":[],\"detail\":\"%s\"}",
             (unsigned long long)t_now, kind, ch < 0 ? "" : (ch ? "B" : "A"), detail);
    push_line(out);
}

static void journal_write(const jrec_t *r, size_t n, int sync) {
    if (jfd == -1) return;
    if (write(jfd, r, n * sizeof *r) != (ssize_t)(n * sizeof *r)) log_line("guardian", "journal write failed");
    if (sync) fsync(jfd);
}

static void fresh(void) {
    const syringe_t *s[2] = {syringe_by_ml(20), syringe_by_ml(20)};
    double fill[2] = {s[0]->nominal_ml, s[1]->nominal_ml};
    line_geom_t geom = {{0.5, 0.5}, 1.0, {37.8, 37.8}};
    g_init(&g, s, fill, &geom);
}

static void recover(void) {
    int fd = open(jpath, O_RDONLY);
    if (fd == -1) { push_evt("STATE", -1, "no journal: fresh start"); return; }
    jrec_t *recs = calloc(JMAX, sizeof *recs);
    size_t n = 0;
    ssize_t got;
    while (recs && n < JMAX && (got = read(fd, &recs[n], sizeof recs[n])) == (ssize_t)sizeof recs[n]) n++;
    close(fd);
    eddy_state_t st;
    if (recs && j_recover(recs, n, &st)) {
        g_restore(&g, &st);
        for (size_t i = 0; i < n; i++) if (recs[i].seq >= jseq) jseq = recs[i].seq + 1;
        char d[64];
        snprintf(d, sizeof d, "restored from journal (%u records): channels PAUSED", (unsigned)n);
        push_evt("RESTORE", -1, d);
        log_line("guardian", "%s", d);
    } else {
        push_evt("STATE", -1, "journal empty or unreadable: fresh start");
    }
    free(recs);
}

static int connect_name(int *coid, const char *name) {
    if (*coid == -1) *coid = name_open(name, 0);
    return *coid;
}

static void read_pressures(void) {
    for (int c = 0; c < 2; c++) {
        if (press_fd[c] == -1) {
            char p[32];
            snprintf(p, sizeof p, "%s%d", EDDY_PRESS_PATH, c);
            press_fd[c] = open(p, O_RDONLY);
            if (press_fd[c] == -1) continue; /* no fresh sample: ages into SENSOR_FAULT */
        }
        press_sample_t s;
        if (read(press_fd[c], &s, sizeof s) == (ssize_t)sizeof s) {
            if (s.valid && s.t_ms != in[c].t_ms) in[c] = s;
        } else {
            close(press_fd[c]);
            press_fd[c] = -1;
        }
    }
}

static void send_steps(int c, int steps) {
    if (connect_name(&doser_coid[c], c ? EDDY_NAME_DOSER_B : EDDY_NAME_DOSER_A) == -1) goto lost;
    msg_doser_steps_t m = {MSG_DOSER_STEPS, (int16_t)steps, g.ch[c].doser.spm};
    rep_doser_t r;
    if (MsgSend(doser_coid[c], &m, sizeof m, &r, sizeof r) == -1 || r.ok != 0) {
        name_close(doser_coid[c]);
        doser_coid[c] = -1;
        goto lost;
    }
    if (doser_down[c]) { doser_down[c] = 0; push_evt("STATE", c, "doser link restored: press Resume"); }
    return;
lost:
    if (!doser_down[c]) {
        doser_down[c] = 1;
        g_cmd_pause(&g, c); /* never let a missing actuator turn into a silent dose error */
        push_evt("ALARM", c, "doser not answering: channel paused");
        log_line("guardian", "doser %c not answering, channel paused", 'A' + c);
    }
}

static void tick(void) {
    char out[LINE];
    g_out_t go;
    read_pressures();
    if (hw) {
        int mains = gpio_get(PIN_POWER_FAIL); /* high = mains present */
        if (mains != last_mains) { last_mains = mains; g_power_event(&g, mains); }
    }
    g_tick(&g, t_now, in, &go);
    for (int c = 0; c < 2; c++) {
        if (go.steps[c]) send_steps(c, go.steps[c]);
        else if (doser_down[c]) send_steps(c, 0); /* probe so the link can come back */
    }
    if (hw) {
        if (go.heartbeat_level) gpio_set(PIN_HEARTBEAT); else gpio_clr(PIN_HEARTBEAT);
        if (go.motor_enable) gpio_set(PIN_MOTOR_ENABLE_REQ); else gpio_clr(PIN_MOTOR_ENABLE_REQ);
        if (go.alarm_sound) gpio_set(PIN_BUZZER); else gpio_clr(PIN_BUZZER); /* Arduino D4 sounds it */
    }
    g_event_t e;
    while (g_pop_event(&g, &e)) {
        proto_event(&e, out, sizeof out);
        push_line(out);
        jrec_t r;
        j_encode_event(jseq++, t_now, (uint32_t)e.kind, e.ch, e.detail, &r);
        journal_write(&r, 1, 0);
    }
    if (t_now >= next_state || go.state_changed) {
        eddy_state_t st;
        jrec_t r[2];
        g_state(&g, &st);
        size_t n = j_encode_state(&st, jseq, t_now, r, 2);
        jseq += (uint32_t)n;
        journal_write(r, n, 1);
        next_state = t_now + 1000;
    }
    if (t_now >= next_tel) {
        if (proto_tel(&g, use_sim, t_now, out, sizeof out) > 0) push_line(out);
        next_tel = t_now + 250;
    }
}

static void sim_ctrl(int what, int ch, int on) {
    msg_sim_ctrl_t m = {MSG_SIM_CTRL, (int16_t)what, (int16_t)ch, (int16_t)on};
    if (connect_name(&sim_coid, EDDY_NAME_SIMRIG) == -1 || MsgSend(sim_coid, &m, sizeof m, NULL, 0) == -1) {
        if (sim_coid != -1) { name_close(sim_coid); sim_coid = -1; }
    }
}

/* Real rig: ask the clamp process to pinch or release the tubing (trials). */
static int clamp_ctrl(int ch, int on) {
    msg_sim_ctrl_t m = {MSG_SIM_CTRL, SIM_OCCLUDE, (int16_t)ch, (int16_t)on};
    if (connect_name(&clamp_coid, EDDY_NAME_CLAMP) == -1) return -1;
    if (MsgSend(clamp_coid, &m, sizeof m, NULL, 0) == -1) { name_close(clamp_coid); clamp_coid = -1; return -1; }
    return 0;
}

static void handle_cmd(const char *line, rep_guard_cmd_t *rep) {
    cmd_t c;
    char *o = rep->reply;
    size_t cap = sizeof rep->reply;
    rep->rc = 0;
    o[0] = 0;
    if (proto_parse_cmd(line, &c)) {
        snprintf(o, cap, "{\"t\":\"err\",\"detail\":\"bad command\"}");
        rep->rc = -1;
        return;
    }
    int rc = 0;
    switch (c.type) {
    case CMD_START: rc = g_cmd_start(&g, c.ch); break;
    case CMD_PAUSE: rc = g_cmd_pause(&g, c.ch); break;
    case CMD_RESUME: rc = g_cmd_resume(&g, c.ch); break;
    case CMD_STOP_ALL: rc = g_cmd_stop_all(&g); break;
    case CMD_SET_RATE:
        rc = g_cmd_set_rate(&g, c.ch, c.value, c.mode);
        if (!rc) proto_ig(&g, t_now, o, cap);
        break;
    case CMD_SYRINGE: rc = g_cmd_new_syringe(&g, c.ch, (int)c.value); break;
    case CMD_OCCLUDE:
        if (use_sim) {
            sim_ctrl(SIM_OCCLUDE, c.ch, c.flag);
        } else if (clamp_ctrl(c.ch, c.flag) != 0) {
            snprintf(o, cap, "{\"t\":\"err\",\"detail\":\"clamp process not running\"}");
            rc = -2;
            break;
        }
        { char d[32]; snprintf(d, sizeof d, "occlude %s", c.flag ? "on" : "off"); push_evt(use_sim ? "SIM" : "CLAMP", c.ch, d); }
        break;
    case CMD_SENSOR:
        if (!use_sim) { rc = -2; break; }
        sim_ctrl(SIM_SENSOR, c.ch, c.flag);
        break;
    case CMD_POWER:
        if (!use_sim) { rc = -2; break; } /* on the Pi the power-fail pin is the only source */
        g_power_event(&g, c.flag);
        break;
    case CMD_TRIAL:
        if (!allow_trials) { snprintf(o, cap, "{\"t\":\"err\",\"detail\":\"trial mode needs guardian -trials\"}"); rc = -2; break; }
        g_set_trial_mode(&g, c.flag);
        break;
    case CMD_SPEED:
        snprintf(o, cap, "{\"t\":\"err\",\"detail\":\"speed: the QNX build runs in real time\"}");
        rc = -2;
        break;
    case CMD_SILENCE: g_silence(&g, (uint32_t)c.value); break;
    case CMD_REBOOT:
        snprintf(o, cap, "{\"t\":\"err\",\"detail\":\"reboot: cut the real power instead\"}");
        rc = -2;
        break;
    }
    if (rc && !o[0]) snprintf(o, cap, "{\"t\":\"err\",\"detail\":\"command rejected (%d)\"}", rc);
    rep->rc = rc;
}

static void handle_poll(uint32_t since, rep_guard_poll_t *rep) {
    rep->nbytes = 0;
    /* A client still holding a sequence from before this guardian restarted is
     * ahead of us: start it from the beginning, or seq - since wraps (unsigned)
     * and it gets nothing until we catch up (found on the Pi: 2 min frozen). */
    if (since > seq) since = 0;
    rep->last = since;
    if (seq - since > RING - 1) since = seq - (RING - 1); /* a slow client misses the oldest lines */
    for (uint32_t s = since + 1; s <= seq; s++) {
        size_t len = strlen(ring[s % RING].line);
        if (rep->nbytes + len + 1 >= sizeof rep->text) break;
        memcpy(rep->text + rep->nbytes, ring[s % RING].line, len);
        rep->nbytes += (uint32_t)len;
        rep->text[rep->nbytes++] = '\n';
        rep->last = s;
    }
}

typedef union {
    uint16_t type;
    struct _pulse pulse;
    msg_guard_cmd_t cmd;
    msg_guard_poll_t poll;
} rx_t;

int main(int argc, char **argv) {
    for (int i = 1; i < argc; i++) {
        if (!strcmp(argv[i], "-sim")) use_sim = 1;
        else if (!strcmp(argv[i], "-trials")) allow_trials = 1;
        else if (!strcmp(argv[i], "-j") && i + 1 < argc) jpath = argv[++i];
        else if (!strcmp(argv[i], "-thr") && i + 1 < argc) detect_set_threshold(atof(argv[++i]));
        else if (!strcmp(argv[i], "-noml")) noml = 1;
    }
    hw = !use_sim;
    if (hw) {
        if (ThreadCtl(_NTO_TCTL_IO, 0) == -1 || gpio_open() != 0) {
            log_line("guardian", "GPIO access refused (needs I/O privity and MEM_PHYS ability)");
            return 1;
        }
        gpio_mode(PIN_HEARTBEAT, 1);
        gpio_mode(PIN_MOTOR_ENABLE_REQ, 1);
        gpio_mode(PIN_BUZZER, 1);
        gpio_clr(PIN_BUZZER);
        gpio_mode(PIN_POWER_FAIL, 0);
        gpio_pull(PIN_POWER_FAIL, GPIO_PULL_DOWN);
    }
    if (set_fifo(35) != 0) log_line("guardian", "warning: SCHED_FIFO 35 refused");
    t_now = now_ms() / 10 * 10;
    fresh();
    recover();
    g.ml_off = noml;
    jfd = open(jpath, O_WRONLY | O_CREAT | O_APPEND, 0640);
    if (jfd == -1) log_line("guardian", "cannot open journal %s: %s", jpath, strerror(errno));

    name_attach_t *att = name_attach(NULL, EDDY_NAME_GUARDIAN, 0);
    if (!att) { log_line("guardian", "name_attach failed: %s", strerror(errno)); return 1; }
    int self = ConnectAttach(0, 0, att->chid, _NTO_SIDE_CHANNEL, 0);
    struct sigevent ev;
    /* the tick pulse carries priority 35: a low-priority bridge request handled just
     * before must not leave the control loop running at the client's priority */
    SIGEV_PULSE_INIT(&ev, self, 35, PULSE_TICK, 0);
    timer_t tid;
    timer_create(CLOCK_MONOTONIC, &ev, &tid);
    struct itimerspec its = {{0, 10000000}, {0, 10000000}};
    timer_settime(tid, 0, &its, NULL);
    /* CLOCK_MONOTONIC starts at boot on QNX: this is the boot-to-ready time (C5) */
    log_line("guardian", "running (%s), journal %s, ready %llu ms after boot", use_sim ? "simulated rig" : "hardware", jpath,
             (unsigned long long)now_ms());
    { char d[64]; snprintf(d, sizeof d, "ready %llu ms after boot", (unsigned long long)now_ms()); push_evt("STATE", -1, d); }

    static rx_t m;
    static rep_guard_poll_t prep;
    for (;;) {
        int rcvid = MsgReceive(att->chid, &m, sizeof m, NULL);
        if (rcvid == -1) continue;
        if (rcvid == 0) {
            if (m.pulse.code == PULSE_TICK) {
                uint64_t now = now_ms() / 10 * 10;
                int n = 0;
                while (t_now + 10 <= now && n < 50) { t_now += 10; tick(); n++; } /* catch up after a late pulse */
            } else if (m.pulse.code == _PULSE_CODE_DISCONNECT) {
                ConnectDetach(m.pulse.scoid);
            }
            continue;
        }
        if (m.type == _IO_CONNECT) { MsgReply(rcvid, EOK, NULL, 0); continue; }
        if (m.type == MSG_GUARD_CMD) {
            rep_guard_cmd_t rep;
            m.cmd.line[sizeof m.cmd.line - 1] = 0;
            handle_cmd(m.cmd.line, &rep);
            MsgReply(rcvid, EOK, &rep, sizeof rep);
        } else if (m.type == MSG_GUARD_POLL) {
            handle_poll(m.poll.since, &prep);
            MsgReply(rcvid, EOK, &prep, sizeof prep - sizeof prep.text + prep.nbytes);
        } else {
            MsgError(rcvid, ENOSYS);
        }
    }
}
