#include <errno.h>
#include <string.h>

#include "unit.h"
#include "../src/core/config.h"
#include "../src/core/guardian.h"
#include "../src/core/rig_sim.h"

typedef struct {
    guardian_t g;
    rig_sim_t sim;
    uint64_t t;
    press_sample_t in[2];
    int sensor_dead[2];
    g_out_t out;
} rig_t;

static void rig_init(rig_t *r) {
    memset(r, 0, sizeof *r);
    sim_params_t p = {0};
    p.shared_line_ml = 1.0;
    p.seed = 5;
    for (int i = 0; i < 2; i++) {
        p.ch[i].compliance_ul_per_mmhg = 3.5;
        p.ch[i].resistance_mmhg_per_mlh = 3.0;
        p.ch[i].noise_mmhg = 0.3;
        p.ch[i].own_line_ml = 0.5;
    }
    sim_init(&r->sim, &p);
    const syringe_t *s[2] = {syringe_by_ml(20), syringe_by_ml(20)};
    double fill[2] = {20.0, 20.0};
    line_geom_t geom = {{0.5, 0.5}, 1.0, {37.8, 37.8}};
    g_init(&r->g, s, fill, &geom);
}

/* Advance seconds at 100 Hz guardian ticks, 10 Hz sensor samples. */
static void rig_run(rig_t *r, double seconds) {
    double spm = steps_per_ml(syringe_by_ml(20));
    int ticks = (int)(seconds * 100);
    for (int k = 0; k < ticks; k++) {
        r->t += 10;
        sim_advance(&r->sim, 10);
        if (r->t % 100 == 0) {
            for (int c = 0; c < 2; c++) {
                if (!r->sensor_dead[c]) {
                    r->in[c].t_ms = r->t;
                    r->in[c].mmhg = sim_pressure(&r->sim, c);
                    r->in[c].valid = 1;
                } else {
                    r->in[c].valid = 0;
                }
            }
        }
        g_tick(&r->g, r->t, r->in, &r->out);
        for (int c = 0; c < 2; c++) {
            if (r->out.steps[c]) sim_step_motor(&r->sim, c, r->out.steps[c], spm);
        }
    }
}

static int count_steps(rig_t *r, double seconds, int ch) {
    double spm = steps_per_ml(syringe_by_ml(20));
    int total = 0;
    for (int k = 0; k < (int)(seconds * 100); k++) {
        r->t += 10;
        sim_advance(&r->sim, 10);
        if (r->t % 100 == 0) {
            for (int c = 0; c < 2; c++) {
                r->in[c].t_ms = r->t;
                r->in[c].mmhg = sim_pressure(&r->sim, c);
                r->in[c].valid = 1;
            }
        }
        g_tick(&r->g, r->t, r->in, &r->out);
        for (int c = 0; c < 2; c++)
            if (r->out.steps[c]) sim_step_motor(&r->sim, c, r->out.steps[c], spm);
        if (r->out.steps[ch] > 0) total += r->out.steps[ch];
    }
    return total;
}

TEST(test_start_primes_then_runs) {
    static rig_t r;
    rig_init(&r);
    ASSERT(g_cmd_set_rate(&r.g, 0, 1.0, G_RATE_APPLY) == 0);
    ASSERT(g_cmd_start(&r.g, 0) == 0);
    ASSERT(r.g.ch[0].state == CH_PRIMING);
    rig_run(&r, G_PRIME_S + 5);
    ASSERT(r.g.ch[0].state == CH_RUNNING);
    ASSERT(r.out.motor_enable == 1);
}

TEST(test_alarm_stops_channel) {
    static rig_t r;
    rig_init(&r);
    g_cmd_set_rate(&r.g, 0, 1.0, G_RATE_APPLY);
    g_cmd_start(&r.g, 0);
    rig_run(&r, G_PRIME_S + 600);
    sim_set_occlusion(&r.sim, 0, 1);
    rig_run(&r, 15 * 60);
    ASSERT(r.g.ch[0].state == CH_ALARM);
    ASSERT(r.g.ch[0].alarms & (AL_RESIDUAL | AL_SD2 | AL_THRESHOLD | AL_HARD_LIMIT));
    ASSERT(count_steps(&r, 60, 0) == 0);
}

TEST(test_rate_change_rejected_in_alarm) {
    static rig_t r;
    rig_init(&r);
    g_cmd_set_rate(&r.g, 0, 1.0, G_RATE_APPLY);
    g_cmd_start(&r.g, 0);
    rig_run(&r, G_PRIME_S + 600);
    sim_set_occlusion(&r.sim, 0, 1);
    rig_run(&r, 15 * 60);
    ASSERT(g_cmd_set_rate(&r.g, 0, 2.0, G_RATE_APPLY) == -EBUSY);
    g_cmd_pause(&r.g, 1);
    ASSERT(g_cmd_set_rate(&r.g, 1, 2.0, G_RATE_APPLY) == 0 || r.g.ch[1].state != CH_PAUSED);
}

TEST(test_rate_change_rejected_when_paused) {
    static rig_t r;
    rig_init(&r);
    g_cmd_set_rate(&r.g, 0, 1.0, G_RATE_APPLY);
    g_cmd_start(&r.g, 0);
    rig_run(&r, G_PRIME_S + 10);
    g_cmd_pause(&r.g, 0);
    ASSERT(g_cmd_set_rate(&r.g, 0, 2.0, G_RATE_APPLY) == -EBUSY);
}

TEST(test_sensor_fault_500ms) {
    static rig_t r;
    rig_init(&r);
    g_cmd_set_rate(&r.g, 0, 1.0, G_RATE_APPLY);
    g_cmd_start(&r.g, 0);
    rig_run(&r, G_PRIME_S + 60);
    r.sensor_dead[0] = 1;
    rig_run(&r, 0.7);
    ASSERT(r.g.ch[0].alarms & AL_SENSOR_FAULT);
    ASSERT(r.g.ch[0].state == CH_ALARM);
}

TEST(test_staged_change_applies_over_time) {
    static rig_t r;
    rig_init(&r);
    g_cmd_set_rate(&r.g, 0, 1.0, G_RATE_APPLY);
    g_cmd_set_rate(&r.g, 1, 1.0, G_RATE_APPLY);
    g_cmd_start(&r.g, 0);
    g_cmd_start(&r.g, 1);
    rig_run(&r, G_PRIME_S + 60);
    ASSERT(g_cmd_set_rate(&r.g, 1, 3.0, G_RATE_STAGED) == 0);
    ASSERT(r.g.ig.staged_steps > 1);
    ASSERT(r.g.ch[1].rate < 3.0);
    rig_run(&r, r.g.ig.staged_steps * r.g.ig.staged_interval_s + 10);
    ASSERT_NEAR(r.g.ch[1].rate, 3.0, 1e-9);
}

TEST(test_preview_does_not_change_rate) {
    static rig_t r;
    rig_init(&r);
    g_cmd_set_rate(&r.g, 0, 1.0, G_RATE_APPLY);
    g_cmd_set_rate(&r.g, 1, 1.0, G_RATE_APPLY);
    g_cmd_start(&r.g, 0);
    g_cmd_start(&r.g, 1);
    rig_run(&r, G_PRIME_S + 10);
    ASSERT(g_cmd_set_rate(&r.g, 1, 3.0, G_RATE_PREVIEW) == 0);
    ASSERT_NEAR(r.g.ch[1].rate, 1.0, 1e-9);
    ASSERT(r.g.ig.valid);
    ASSERT(r.g.ig.target == 0);
    ASSERT(r.g.ig.single.peak_dev_pct > 30.0);
}

TEST(test_restore_paused) {
    static rig_t r;
    rig_init(&r);
    g_cmd_set_rate(&r.g, 0, 1.0, G_RATE_APPLY);
    g_cmd_start(&r.g, 0);
    rig_run(&r, G_PRIME_S + 120);
    eddy_state_t s;
    g_state(&r.g, &s);
    s.state[0] = CH_PAUSED; /* what journal recovery hands back */
    static rig_t r2;
    rig_init(&r2);
    g_restore(&r2.g, &s);
    ASSERT(r2.g.ch[0].state == CH_PAUSED);
    ASSERT_NEAR(g_delivered_ml(&r2.g, 0), s.delivered_ml[0], 1e-3);
    rig_run(&r2, 10);
    ASSERT(count_steps(&r2, 60, 0) == 0);
    ASSERT(g_cmd_resume(&r2.g, 0) == 0);
    ASSERT(count_steps(&r2, 600, 0) > 0);
}

TEST(test_heartbeat_toggles) {
    static rig_t r;
    rig_init(&r);
    rig_run(&r, 0.01);
    int a = r.out.heartbeat_level;
    rig_run(&r, 0.01);
    ASSERT(r.out.heartbeat_level != a);
}

TEST(test_empty_raises_alarm) {
    static rig_t r;
    rig_init(&r);
    const syringe_t *s[2] = {syringe_by_ml(20), syringe_by_ml(20)};
    double fill[2] = {0.6, 20.0};
    line_geom_t geom = {{0.5, 0.5}, 1.0, {37.8, 37.8}};
    g_init(&r.g, s, fill, &geom);
    g_cmd_set_rate(&r.g, 0, 1.0, G_RATE_APPLY);
    g_cmd_start(&r.g, 0);
    rig_run(&r, G_PRIME_S + 600);
    ASSERT(r.g.ch[0].state == CH_EMPTY);
    ASSERT(r.g.ch[0].alarms & AL_EMPTY);
}

TEST(test_trial_mode_logs_without_stopping) {
    static rig_t r;
    rig_init(&r);
    r.g.trial_mode = 1;
    g_cmd_set_rate(&r.g, 0, 5.0, G_RATE_APPLY);
    g_cmd_start(&r.g, 0);
    rig_run(&r, G_PRIME_S + 300);
    sim_set_occlusion(&r.sim, 0, 1);
    rig_run(&r, 120);
    ASSERT(r.g.ch[0].alarms & AL_RESIDUAL);
    ASSERT(r.g.ch[0].state == CH_RUNNING);
    rig_run(&r, 40 * 60);
    ASSERT(r.g.ch[0].alarms & AL_HARD_LIMIT);
    ASSERT(r.g.ch[0].state == CH_ALARM);
}

TEST(test_sd2_baseline_waits_for_settled_pressure) {
    static rig_t r;
    rig_init(&r);
    r.g.trial_mode = 1;
    g_cmd_set_rate(&r.g, 0, 1.0, G_RATE_APPLY);
    g_cmd_start(&r.g, 0);
    rig_run(&r, G_PRIME_S + 15 * 60);
    uint64_t occl = r.t;
    sim_set_occlusion(&r.sim, 0, 1);
    rig_run(&r, 10 * 60);
    uint64_t f = det_first_ms(&r.g.ch[0].det, AL_SD2);
    ASSERT(f > 0);
    ASSERT(f > 0 && (f - occl) < 2 * 60000);
}

int main(void) {
    RUN(test_sd2_baseline_waits_for_settled_pressure);
    RUN(test_trial_mode_logs_without_stopping);
    RUN(test_start_primes_then_runs);
    RUN(test_alarm_stops_channel);
    RUN(test_rate_change_rejected_in_alarm);
    RUN(test_rate_change_rejected_when_paused);
    RUN(test_sensor_fault_500ms);
    RUN(test_staged_change_applies_over_time);
    RUN(test_preview_does_not_change_rate);
    RUN(test_restore_paused);
    RUN(test_heartbeat_toggles);
    RUN(test_empty_raises_alarm);
    UNIT_END();
}
