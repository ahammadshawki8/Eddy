#include "unit.h"
#include "../src/core/config.h"
#include "../src/core/line_model.h"
#include "../src/core/rig_sim.h"

typedef struct {
    rig_sim_t sim;
    line_model_t lm;
    double acc, spm;
} bench_t;

static void bench_init(bench_t *b, double noise) {
    sim_params_t p = {0};
    p.shared_line_ml = 1.0;
    p.seed = 7;
    for (int i = 0; i < 2; i++) {
        p.ch[i].compliance_ul_per_mmhg = 3.5;
        p.ch[i].resistance_mmhg_per_mlh = 3.0;
        p.ch[i].noise_mmhg = noise;
        p.ch[i].own_line_ml = 0.5;
    }
    sim_init(&b->sim, &p);
    lm_init(&b->lm, 0.995);
    b->acc = 0;
    b->spm = steps_per_ml(syringe_by_ml(20));
}

/* Run at rate for dur_s with 10 Hz samples; returns mean |residual| once ready. */
static double bench_run(bench_t *b, double rate, double dur_s) {
    double sum = 0;
    int n = 0;
    for (int k = 0; k < (int)(dur_s * 10); k++) {
        b->acc += rate / 3600.0 * 0.1 * b->spm;
        int s = (int)b->acc;
        b->acc -= s;
        if (s) sim_step_motor(&b->sim, 0, s, b->spm);
        sim_advance(&b->sim, 100);
        lm_update(&b->lm, sim_pressure(&b->sim, 0), rate, 0.1);
        if (lm_ready(&b->lm)) {
            sum += fabs(lm_residual(&b->lm));
            n++;
        }
    }
    return n ? sum / n : -1;
}

TEST(test_learns_compliance) {
    static bench_t b;
    bench_init(&b, 0.3);
    bench_run(&b, 0.0, 30);
    bench_run(&b, 5.0, 600);
    ASSERT(lm_ready(&b.lm));
    ASSERT_NEAR(lm_compliance_ul_per_mmhg(&b.lm), 3.5, 0.7);
    ASSERT_NEAR(lm_tau_s(&b.lm), 3.0 * 3.5e-3 * 3600.0, 0.2 * 37.8);
}

TEST(test_prediction_residual_small) {
    static bench_t b;
    bench_init(&b, 0.3);
    bench_run(&b, 0.0, 30);
    bench_run(&b, 5.0, 600);
    double mean_abs = bench_run(&b, 5.0, 600);
    ASSERT(mean_abs >= 0);
    ASSERT(mean_abs < 1.0);
}

TEST(test_residual_grows_when_occluded) {
    static bench_t b;
    bench_init(&b, 0.3);
    bench_run(&b, 0.0, 30);
    bench_run(&b, 5.0, 600);
    sim_set_occlusion(&b.sim, 0, 1);
    bench_run(&b, 5.0, 120);
    ASSERT(lm_residual(&b.lm) > 20.0);
}

TEST(test_no_drift_in_long_steady_flow) {
    static bench_t b;
    bench_init(&b, 0.3);
    b.sim.p.ch[0].stiction_mmhg = 0.2;
    bench_run(&b, 0.0, 30);
    bench_run(&b, 10.0, 180);  /* priming pulse */
    bench_run(&b, 1.0, 3 * 3600); /* three hours of steady flow */
    ASSERT(lm_ready(&b.lm));
    ASSERT_NEAR(lm_compliance_ul_per_mmhg(&b.lm), 3.5, 1.05);
}

int main(void) {
    RUN(test_no_drift_in_long_steady_flow);
    RUN(test_learns_compliance);
    RUN(test_prediction_residual_small);
    RUN(test_residual_grows_when_occluded);
    UNIT_END();
}
