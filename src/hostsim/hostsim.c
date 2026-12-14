/* Host simulator: runs the Eddy guardian against the rig simulator on a laptop.
 * Commands arrive as JSON lines on stdin; telemetry, events and Interaction
 * Guard results leave as JSON lines on stdout (see src/core/proto.h).
 *
 *   hostsim [--speed X] [--journal path] [--seed N]
 *
 * Closing stdin does not change dosing: the simulator keeps running until killed. */
#define _POSIX_C_SOURCE 200809L

#include <pthread.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>

#include "../core/config.h"
#include "../core/guardian.h"
#include "../core/journal.h"
#include "../core/proto.h"
#include "../core/rig_sim.h"

#define QUEUE_LEN 64
#define LINE_MAX_LEN 512
#define JOURNAL_MAX 200000

static pthread_mutex_t q_lock = PTHREAD_MUTEX_INITIALIZER;
static char queue[QUEUE_LEN][LINE_MAX_LEN];
static int q_head, q_count;

static void *reader(void *arg) {
    (void)arg;
    char line[LINE_MAX_LEN];
    while (fgets(line, sizeof line, stdin)) {
        pthread_mutex_lock(&q_lock);
        if (q_count < QUEUE_LEN) {
            snprintf(queue[(q_head + q_count) % QUEUE_LEN], LINE_MAX_LEN, "%s", line);
            q_count++;
        }
        pthread_mutex_unlock(&q_lock);
    }
    return NULL; /* EOF: no command is synthesised */
}

static int pop_line(char *out) {
    int got = 0;
    pthread_mutex_lock(&q_lock);
    if (q_count) {
        memcpy(out, queue[q_head], LINE_MAX_LEN);
        q_head = (q_head + 1) % QUEUE_LEN;
        q_count--;
        got = 1;
    }
    pthread_mutex_unlock(&q_lock);
    return got;
}

typedef struct {
    guardian_t g;
    rig_sim_t sim;
    sim_params_t sp;
    press_sample_t in[2];
    uint64_t t;
    double speed;
    int syringe_ml[2];
    int sensor_dead[2];
    jrec_t *journal;
    size_t jn;
    uint32_t jseq;
    FILE *jfile;
} world_t;

static void emit(const char *line) {
    fputs(line, stdout);
    fputc('\n', stdout);
    fflush(stdout); /* line buffering is not honoured on Windows */
}

static void journal_append(world_t *w, const jrec_t *r, size_t n) {
    for (size_t i = 0; i < n; i++) {
        if (w->jn < JOURNAL_MAX) w->journal[w->jn++] = r[i];
        if (w->jfile) fwrite(&r[i], sizeof r[i], 1, w->jfile);
    }
    if (w->jfile) fflush(w->jfile);
}

static void guardian_fresh(world_t *w) {
    const syringe_t *s[2] = {syringe_by_ml(w->syringe_ml[0]), syringe_by_ml(w->syringe_ml[1])};
    double fill[2] = {s[0]->nominal_ml, s[1]->nominal_ml};
    line_geom_t geom = {{0.5, 0.5}, 1.0, {37.8, 37.8}};
    g_init(&w->g, s, fill, &geom);
}

static void handle(world_t *w, const char *line) {
    cmd_t c;
    char out[256];
    if (proto_parse_cmd(line, &c)) {
        snprintf(out, sizeof out, "{\"t\":\"err\",\"detail\":\"bad command\"}");
        emit(out);
        return;
    }
    int rc = 0;
    switch (c.type) {
    case CMD_START: rc = g_cmd_start(&w->g, c.ch); break;
    case CMD_PAUSE: rc = g_cmd_pause(&w->g, c.ch); break;
    case CMD_RESUME: rc = g_cmd_resume(&w->g, c.ch); break;
    case CMD_STOP_ALL: rc = g_cmd_stop_all(&w->g); break;
    case CMD_SET_RATE:
        rc = g_cmd_set_rate(&w->g, c.ch, c.value, c.mode);
        if (!rc && proto_ig(&w->g, w->t, out, sizeof out) > 0) emit(out);
        break;
    case CMD_SYRINGE:
        rc = g_cmd_new_syringe(&w->g, c.ch, (int)c.value);
        if (!rc) w->syringe_ml[c.ch] = (int)c.value;
        break;
    case CMD_OCCLUDE:
        sim_set_occlusion(&w->sim, c.ch, c.flag);
        snprintf(out, sizeof out, "{\"t\":\"evt\",\"ts\":%llu,\"kind\":\"SIM\",\"ch\":\"%c\",\"alarms\":[],\"detail\":\"occlude %s\"}",
                 (unsigned long long)w->t, 'A' + c.ch, c.flag ? "on" : "off");
        emit(out);
        break;
    case CMD_SPEED: w->speed = c.value; break;
    case CMD_POWER: g_power_event(&w->g, c.flag); break;
    case CMD_TRIAL: g_set_trial_mode(&w->g, c.flag); break; /* simulator only: the Pi bridge must not accept it */
    case CMD_SENSOR: w->sensor_dead[c.ch] = !c.flag; break;
    case CMD_SILENCE: g_silence(&w->g, (uint32_t)c.value); break;
    case CMD_REBOOT: {
        /* simulate a full power loss: lose all memory, recover from the journal */
        eddy_state_t st;
        guardian_fresh(w);
        if (j_recover(w->journal, w->jn, &st)) g_restore(&w->g, &st);
        break;
    }
    }
    if (rc) {
        snprintf(out, sizeof out, "{\"t\":\"err\",\"detail\":\"command rejected (%d)\"}", rc);
        emit(out);
    }
}

static void sleep_ms(long ms) {
    struct timespec ts = {ms / 1000, (ms % 1000) * 1000000L};
    nanosleep(&ts, NULL);
}

int main(int argc, char **argv) {
    static world_t w;
    memset(&w, 0, sizeof w);
    w.speed = 1.0;
    w.syringe_ml[0] = w.syringe_ml[1] = 20;
    uint32_t seed = 1;
    const char *jpath = NULL;
    for (int i = 1; i < argc; i++) {
        if (!strcmp(argv[i], "--speed") && i + 1 < argc) w.speed = atof(argv[++i]);
        else if (!strcmp(argv[i], "--journal") && i + 1 < argc) jpath = argv[++i];
        else if (!strcmp(argv[i], "--seed") && i + 1 < argc) seed = (uint32_t)atoi(argv[++i]);
    }
    w.journal = calloc(JOURNAL_MAX, sizeof(jrec_t));
    if (!w.journal) return 1;
    if (jpath) w.jfile = fopen(jpath, "wb");

    w.sp.shared_line_ml = 1.0;
    w.sp.seed = seed;
    for (int i = 0; i < 2; i++) {
        w.sp.ch[i].compliance_ul_per_mmhg = 3.5;
        w.sp.ch[i].resistance_mmhg_per_mlh = 3.0;
        w.sp.ch[i].noise_mmhg = 0.3;
        w.sp.ch[i].stiction_mmhg = 0.2;
        w.sp.ch[i].own_line_ml = 0.5;
    }
    sim_init(&w.sim, &w.sp);
    guardian_fresh(&w);

    setvbuf(stdout, NULL, _IOLBF, 0);
    pthread_t th;
    pthread_create(&th, NULL, reader, NULL);

    char line[LINE_MAX_LEN], out[1024];
    uint64_t next_tel = 0, next_state = 0;
    g_out_t go;
    double backlog = 0;
    struct timespec last;
    clock_gettime(CLOCK_MONOTONIC, &last);
    for (;;) {
        while (pop_line(line)) handle(&w, line);
        struct timespec now;
        clock_gettime(CLOCK_MONOTONIC, &now);
        double wall_ms = (now.tv_sec - last.tv_sec) * 1000.0 + (now.tv_nsec - last.tv_nsec) / 1e6;
        last = now;
        backlog += wall_ms * w.speed; /* simulated ms owed for the wall time just passed */
        while (backlog >= G_TICK_MS) {
            backlog -= G_TICK_MS;
            w.t += G_TICK_MS;
            sim_advance(&w.sim, G_TICK_MS);
            if (w.t % (1000 / SAMPLE_HZ) == 0) {
                for (int c = 0; c < 2; c++) {
                    w.in[c].t_ms = w.t;
                    w.in[c].mmhg = sim_pressure(&w.sim, c);
                    w.in[c].valid = !w.sensor_dead[c];
                }
            }
            g_tick(&w.g, w.t, w.in, &go);
            for (int c = 0; c < 2; c++) {
                if (go.steps[c])
                    sim_step_motor(&w.sim, c, go.steps[c], w.g.ch[c].doser.spm);
            }
            g_event_t e;
            while (g_pop_event(&w.g, &e)) {
                proto_event(&e, out, sizeof out);
                emit(out);
                jrec_t r;
                j_encode_event(w.jseq++, w.t, (uint32_t)e.kind, e.ch, e.detail, &r);
                journal_append(&w, &r, 1);
            }
            if (w.t >= next_state || go.state_changed) { /* snapshot at 1 Hz and on every change */
                eddy_state_t st;
                jrec_t r[2];
                g_state(&w.g, &st);
                size_t n = j_encode_state(&st, w.jseq, w.t, r, 2);
                w.jseq += (uint32_t)n;
                journal_append(&w, r, n);
                next_state = w.t + 1000;
            }
        }
        /* telemetry is paced in wall time: after a speed drop, never wait on the old schedule */
        if (next_tel > w.t + (uint64_t)(250.0 * w.speed)) next_tel = w.t + (uint64_t)(250.0 * w.speed);
        if (w.t >= next_tel) {
            if (proto_tel(&w.g, 1, w.t, out, sizeof out) > 0) emit(out);
            next_tel = w.t + (uint64_t)(250.0 * w.speed);
        }
        sleep_ms(10);
    }
}
