#include "unit.h"
#include "../src/core/config.h"
#include "../src/core/rig_sim.h"

static sim_params_t base_params(void) {
    sim_params_t p = {0};
    p.shared_line_ml = 1.0;
    p.seed = 42;
    for (int i = 0; i < 2; i++) {
        p.ch[i].compliance_ul_per_mmhg = 3.5;
        p.ch[i].resistance_mmhg_per_mlh = 3.0;
        p.ch[i].noise_mmhg = 0.0;
        p.ch[i].stiction_mmhg = 0.0;
        p.ch[i].own_line_ml = 0.5;
    }
    return p;
}

/* Drive one channel at a constant rate for dur_ms in 100 ms ticks. */
static void run_rate(rig_sim_t *s, int ch, double rate_mlh, double spm, uint64_t dur_ms, double *acc) {
    for (uint64_t t = 0; t < dur_ms; t += 100) {
        *acc += rate_mlh / 3600.0 * 0.1 * spm;
        int n = (int)*acc;
        *acc -= n;
        if (n) sim_step_motor(s, ch, n, spm);
        sim_advance(s, 100);
    }
}

TEST(test_occluded_pressure_slope) {
    static rig_sim_t s;
    sim_params_t p = base_params();
    sim_init(&s, &p);
    double spm = steps_per_ml(syringe_by_ml(20)), acc = 0;
    sim_set_occlusion(&s, 0, 1);
    float p0 = sim_pressure(&s, 0);
    run_rate(&s, 0, 1.0, spm, 60000, &acc);
    double dp = sim_pressure(&s, 0) - p0;
    ASSERT_NEAR(dp, 1000.0 / 3600.0 * 60.0 / 3.5, 1.0);
}

TEST(test_open_steady_state) {
    static rig_sim_t s;
    sim_params_t p = base_params();
    sim_init(&s, &p);
    double spm = steps_per_ml(syringe_by_ml(20)), acc = 0;
    run_rate(&s, 0, 1.0, spm, 30 * 60000, &acc);
    ASSERT_NEAR(sim_pressure(&s, 0), 3.0, 0.3);
}

TEST(test_transport_delay) {
    static rig_sim_t s;
    sim_params_t p = base_params();
    p.ch[0].own_line_ml = 0.0;
    p.ch[1].own_line_ml = 0.0;
    sim_init(&s, &p);
    double spm = steps_per_ml(syringe_by_ml(20)), acc0 = 0, acc1 = 0;
    sim_set_concentration(&s, 1, 0.0);
    /* reach steady flow: 1 + 1 mL/h for 2 h with drug B at zero concentration */
    for (int k = 0; k < 2 * 3600 * 10; k++) {
        run_rate(&s, 0, 1.0, spm, 100, &acc0);
        run_rate(&s, 1, 1.0, spm, 0, &acc1);
        acc1 += 1.0 / 3600.0 * 0.1 * spm;
        int n = (int)acc1; acc1 -= n;
        if (n) sim_step_motor(&s, 1, n, spm);
    }
    sim_set_concentration(&s, 1, 1.0);
    double t_half = -1;
    for (int k = 0; k < 3 * 3600 * 10 && t_half < 0; k++) {
        run_rate(&s, 0, 1.0, spm, 100, &acc0);
        acc1 += 1.0 / 3600.0 * 0.1 * spm;
        int n = (int)acc1; acc1 -= n;
        if (n) sim_step_motor(&s, 1, n, spm);
        if (sim_outlet_drug_ml_per_h(&s, 1) >= 0.5) t_half = (k + 1) * 0.1 / 60.0;
    }
    ASSERT_NEAR(t_half, 30.0, 2.0);
}

TEST(test_seed_repeatable) {
    static rig_sim_t a, b;
    sim_params_t p = base_params();
    p.ch[0].noise_mmhg = 0.5;
    sim_init(&a, &p);
    sim_init(&b, &p);
    int same = 1;
    for (int k = 0; k < 100; k++) {
        sim_advance(&a, 100);
        sim_advance(&b, 100);
        if (sim_pressure(&a, 0) != sim_pressure(&b, 0)) same = 0;
    }
    ASSERT(same);
}

TEST(test_noise_present) {
    static rig_sim_t a;
    sim_params_t p = base_params();
    p.ch[0].noise_mmhg = 0.5;
    sim_init(&a, &p);
    float first = sim_pressure(&a, 0);
    int differs = 0;
    for (int k = 0; k < 20; k++) {
        sim_advance(&a, 100);
        if (sim_pressure(&a, 0) != first) differs = 1;
    }
    ASSERT(differs);
}

int main(void) {
    RUN(test_occluded_pressure_slope);
    RUN(test_open_steady_state);
    RUN(test_transport_delay);
    RUN(test_seed_repeatable);
    RUN(test_noise_present);
    UNIT_END();
}
