#include <errno.h>
#include <math.h>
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


TEST(test_resume_after_restore_never_primes) {
    static rig_t r, r2;
    rig_init(&r);
    g_cmd_set_rate(&r.g, 0, 0.5, G_RATE_APPLY);
    g_cmd_start(&r.g, 0);
    rig_run(&r, G_PRIME_S + 300);
    eddy_state_t s;
    g_state(&r.g, &s);
    s.state[0] = CH_PAUSED;
    rig_init(&r2);
    g_restore(&r2.g, &s);
    double before = g_delivered_ml(&r2.g, 0);
    ASSERT(g_cmd_resume(&r2.g, 0) == 0);
    ASSERT(r2.g.ch[0].state == CH_RUNNING);
    rig_run(&r2, 180);
    ASSERT_NEAR(g_delivered_ml(&r2.g, 0) - before, 0.5 * 180 / 3600.0, 0.003);
}

TEST(test_staged_target_survives_other_preview) {
    static rig_t r;
    rig_init(&r);
    g_cmd_set_rate(&r.g, 0, 1.0, G_RATE_APPLY);
    g_cmd_set_rate(&r.g, 1, 1.0, G_RATE_APPLY);
    g_cmd_start(&r.g, 0);
    g_cmd_start(&r.g, 1);
    rig_run(&r, G_PRIME_S + 60);
    ASSERT(g_cmd_set_rate(&r.g, 0, 3.0, G_RATE_STAGED) == 0);
    int steps = r.g.ig.staged_steps;
    double interval = r.g.ig.staged_interval_s;
    ASSERT(g_cmd_set_rate(&r.g, 1, 0.2, G_RATE_PREVIEW) == 0);
    rig_run(&r, steps * interval + 10);
    ASSERT_NEAR(r.g.ch[0].rate, 3.0, 1e-9);
}

TEST(test_alarm_marks_state_changed) {
    static rig_t r;
    rig_init(&r);
    g_cmd_set_rate(&r.g, 0, 1.0, G_RATE_APPLY);
    g_cmd_start(&r.g, 0);
    rig_run(&r, G_PRIME_S + 60);
    r.sensor_dead[0] = 1;
    int seen = 0;
    for (int k = 0; k < 100 && !seen; k++) {
        rig_run(&r, 0.01);
        if (r.out.state_changed) seen = 1;
    }
    ASSERT(seen);
}

TEST(test_trial_mode_off_stops_latched_channels) {
    static rig_t r;
    rig_init(&r);
    g_set_trial_mode(&r.g, 1);
    g_cmd_set_rate(&r.g, 0, 5.0, G_RATE_APPLY);
    g_cmd_start(&r.g, 0);
    rig_run(&r, G_PRIME_S + 300);
    sim_set_occlusion(&r.sim, 0, 1);
    rig_run(&r, 120);
    ASSERT(r.g.ch[0].state == CH_RUNNING);
    g_set_trial_mode(&r.g, 0);
    ASSERT(r.g.ch[0].state == CH_ALARM);
}

TEST(test_resume_from_paused_clears_latched_bits) {
    static rig_t r;
    rig_init(&r);
    g_set_trial_mode(&r.g, 1);
    g_cmd_set_rate(&r.g, 0, 5.0, G_RATE_APPLY);
    g_cmd_start(&r.g, 0);
    rig_run(&r, G_PRIME_S + 300);
    sim_set_occlusion(&r.sim, 0, 1);
    rig_run(&r, 120);
    g_cmd_pause(&r.g, 0);
    g_set_trial_mode(&r.g, 0);
    sim_set_occlusion(&r.sim, 0, 0);
    ASSERT(g_cmd_resume(&r.g, 0) == 0);
    ASSERT(r.g.ch[0].alarms == 0);
}

TEST(test_rate_bounds) {
    static rig_t r;
    rig_init(&r);
    ASSERT(g_cmd_set_rate(&r.g, 0, 1e6, G_RATE_APPLY) == -EINVAL);
    ASSERT(g_cmd_set_rate(&r.g, 0, NAN, G_RATE_APPLY) == -EINVAL);
    ASSERT(g_cmd_set_rate(&r.g, 0, INFINITY, G_RATE_APPLY) == -EINVAL);
    ASSERT(g_cmd_set_rate(&r.g, 0, G_MAX_RATE_MLH, G_RATE_APPLY) == 0);
}

TEST(test_new_syringe_leaves_empty) {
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
    ASSERT(g_cmd_new_syringe(&r.g, 0, 20) == 0);
    ASSERT(r.g.ch[0].state == CH_IDLE);
    ASSERT(r.g.ch[0].alarms == 0);
    ASSERT_NEAR(g_remaining_ml(&r.g, 0), 20.0, 0.001);
}

TEST(test_restore_drops_power_bit) {
    static rig_t r;
    rig_init(&r);
    eddy_state_t s;
    g_state(&r.g, &s);
    s.alarms[1] = AL_POWER;
    g_restore(&r.g, &s);
    ASSERT((r.g.ch[1].alarms & AL_POWER) == 0);
    ASSERT(g_cmd_start(&r.g, 1) == 0);
}


TEST(test_no_false_alarm_after_long_idle) {
    static rig_t r;
    rig_init(&r);
    rig_run(&r, 8 * 60); /* pumps idle, sensors reporting noise */
    g_cmd_set_rate(&r.g, 0, 1.0, G_RATE_APPLY);
    g_cmd_set_rate(&r.g, 1, 2.0, G_RATE_APPLY);
    g_cmd_start(&r.g, 0);
    g_cmd_start(&r.g, 1);
    rig_run(&r, G_PRIME_S + 20 * 60);
    ASSERT(r.g.ch[0].alarms == 0);
    ASSERT(r.g.ch[1].alarms == 0);
}


TEST(test_no_co_occlusion_from_resume_transient) {
    static rig_t r;
    rig_init(&r);
    g_cmd_set_rate(&r.g, 0, 1.0, G_RATE_APPLY);
    g_cmd_set_rate(&r.g, 1, 2.0, G_RATE_APPLY);
    g_cmd_start(&r.g, 0);
    g_cmd_start(&r.g, 1);
    rig_run(&r, G_PRIME_S + 600);
    g_cmd_pause(&r.g, 0);
    g_cmd_pause(&r.g, 1);
    rig_run(&r, 300); /* pressures decay while paused */
    g_cmd_resume(&r.g, 0);
    g_cmd_resume(&r.g, 1);
    sim_set_occlusion(&r.sim, 0, 1); /* only line A is blocked */
    rig_run(&r, 120);
    ASSERT((r.g.ch[1].alarms & AL_CO_OCCLUSION) == 0);
    ASSERT(r.g.ch[1].state == CH_RUNNING);
}

TEST(test_no_false_alarm_after_interrupted_prime) {
    /* Seen on the QNX VM: doser died mid-prime (paused), resumed, then the
     * pressure manager died (SENSOR_FAULT), resumed. The line was never blocked,
     * so no occlusion alarm may follow. */
    static rig_t r;
    rig_init(&r);
    g_cmd_set_rate(&r.g, 0, 1.0, G_RATE_APPLY);
    g_cmd_start(&r.g, 0);
    rig_run(&r, 20);
    g_cmd_pause(&r.g, 0);
    rig_run(&r, 2);
    ASSERT(g_cmd_resume(&r.g, 0) == 0);
    rig_run(&r, 3);
    r.sensor_dead[0] = 1;
    rig_run(&r, 3);
    ASSERT(r.g.ch[0].alarms & AL_SENSOR_FAULT);
    r.sensor_dead[0] = 0;
    rig_run(&r, 2);
    ASSERT(g_cmd_resume(&r.g, 0) == 0);
    rig_run(&r, G_PRIME_S + 120);
    ASSERT((r.g.ch[0].alarms & ~AL_SENSOR_FAULT) == 0);
    ASSERT(r.g.ch[0].state == CH_RUNNING);
    /* a real blockage is still caught */
    sim_set_occlusion(&r.sim, 0, 1);
    rig_run(&r, 600);
    ASSERT(r.g.ch[0].state == CH_ALARM);
}

TEST(test_alarm_sound_and_silence) {
    static rig_t r;
    rig_init(&r);
    g_cmd_set_rate(&r.g, 0, 5.0, G_RATE_APPLY);
    g_cmd_set_rate(&r.g, 1, 5.0, G_RATE_APPLY);
    g_cmd_start(&r.g, 0);
    g_cmd_start(&r.g, 1);
    rig_run(&r, 2);
    ASSERT(!r.out.alarm_sound);
    r.sensor_dead[0] = 1; /* SENSOR_FAULT on A */
    rig_run(&r, 1);
    ASSERT(r.out.alarm_sound && g_alarm_sounding(&r.g));
    g_silence(&r.g, 120000);
    rig_run(&r, 1);
    ASSERT(!r.out.alarm_sound && g_silence_left_ms(&r.g) > 100000);
    r.sensor_dead[1] = 1; /* a new alarm on B breaks the silence */
    rig_run(&r, 1);
    ASSERT(r.out.alarm_sound && g_silence_left_ms(&r.g) == 0);
    g_silence(&r.g, 2000);
    rig_run(&r, 1);
    ASSERT(!r.out.alarm_sound);
    rig_run(&r, 2); /* time up */
    ASSERT(r.out.alarm_sound);
    g_silence(&r.g, 60000);
    rig_run(&r, 0.1);
    ASSERT(!r.out.alarm_sound);
    g_silence(&r.g, 0); /* sound again */
    rig_run(&r, 0.1);
    ASSERT(r.out.alarm_sound);
}

TEST(test_calibrated_threshold_catches_block_right_after_resume) {
    static rig_t r;
    rig_init(&r);
    detect_set_threshold(50.0);
    g_cmd_set_rate(&r.g, 0, 20.0, G_RATE_APPLY);
    g_cmd_start(&r.g, 0);
    rig_run(&r, G_PRIME_S + 30);
    g_cmd_pause(&r.g, 0);
    g_cmd_resume(&r.g, 0);
    sim_set_occlusion(&r.sim, 0, 1); /* blocked straight after a resume: 2xSD has no baseline yet */
    rig_run(&r, 60);
    detect_set_threshold(300.0);
    ASSERT(r.g.ch[0].state == CH_ALARM);
    ASSERT(r.g.ch[0].alarms & (AL_THRESHOLD | AL_RESIDUAL | AL_SD2));
}

TEST(test_residual_quiet_after_resume_then_catches_block) {
    static rig_t r;
    rig_init(&r);
    g_cmd_set_rate(&r.g, 0, 5.0, G_RATE_APPLY);
    g_cmd_start(&r.g, 0);
    rig_run(&r, G_PRIME_S + 300);
    g_cmd_pause(&r.g, 0);
    g_cmd_resume(&r.g, 0);
    sim_set_occlusion(&r.sim, 0, 1); /* blocked at once: residual must wait out the start-up window */
    rig_run(&r, G_RESID_QUIET_MS / 1000.0 - 1.0);
    ASSERT(!(r.g.ch[0].alarms & AL_RESIDUAL));
    rig_run(&r, 120);
    ASSERT(r.g.ch[0].state == CH_ALARM); /* and once the window ends, the block is caught */
}

TEST(test_ml_detector_catches_low_flow_block) {
    static rig_t r;
    rig_init(&r);
    g_set_trial_mode(&r.g, 1); /* other detectors log only, so the ML bit is seen on its own */
    g_cmd_set_rate(&r.g, 0, 1.0, G_RATE_APPLY);
    g_cmd_start(&r.g, 0);
    rig_run(&r, G_PRIME_S + 400);
    g_cmd_pause(&r.g, 0);
    rig_run(&r, 20);
    g_cmd_resume(&r.g, 0); /* resume jolt and transient: no ML alarm */
    rig_run(&r, 300);
    ASSERT(!(r.g.ch[0].alarms & AL_ML));
    sim_set_occlusion(&r.sim, 0, 1);
    rig_run(&r, 300);
    ASSERT(r.g.ch[0].alarms & AL_ML);
}

TEST(test_ml_off_scores_without_alarm) {
    static rig_t r;
    rig_init(&r);
    r.g.ml_off = 1;
    g_set_trial_mode(&r.g, 1);
    g_cmd_set_rate(&r.g, 0, 1.0, G_RATE_APPLY);
    g_cmd_start(&r.g, 0);
    rig_run(&r, G_PRIME_S + 400);
    sim_set_occlusion(&r.sim, 0, 1);
    rig_run(&r, 300);
    ASSERT(!(r.g.ch[0].alarms & AL_ML));
    ASSERT(r.g.ch[0].ml.prob > 0.5); /* still scored, for telemetry */
}

int main(void) {
    RUN(test_ml_detector_catches_low_flow_block);
    RUN(test_ml_off_scores_without_alarm);
    RUN(test_residual_quiet_after_resume_then_catches_block);
    RUN(test_calibrated_threshold_catches_block_right_after_resume);
    RUN(test_alarm_sound_and_silence);
    RUN(test_no_false_alarm_after_interrupted_prime);
    RUN(test_no_co_occlusion_from_resume_transient);
    RUN(test_no_false_alarm_after_long_idle);
    RUN(test_resume_after_restore_never_primes);
    RUN(test_staged_target_survives_other_preview);
    RUN(test_alarm_marks_state_changed);
    RUN(test_trial_mode_off_stops_latched_channels);
    RUN(test_resume_from_paused_clears_latched_bits);
    RUN(test_rate_bounds);
    RUN(test_new_syringe_leaves_empty);
    RUN(test_restore_drops_power_bit);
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
