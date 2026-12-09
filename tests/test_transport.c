#include "unit.h"
#include "../src/core/config.h"
#include "../src/core/rig_sim.h"
#include "../src/core/transport.h"

static line_geom_t geom(void) {
    line_geom_t g;
    g.own_line_ml[0] = g.own_line_ml[1] = 0.5;
    g.shared_line_ml = 1.0;
    g.tau_s[0] = g.tau_s[1] = 37.8; /* R 3 mmHg/(mL/h) x C 3.5 uL/mmHg */
    return g;
}

/* Ground truth from the physics simulator: peak deviation (%) of drug A's
 * delivery at the patient after B changes from b0 to b1, using 60 s averages. */
static double sim_truth_peak(double a, double b0, double b1) {
    static rig_sim_t s;
    sim_params_t p = {0};
    p.shared_line_ml = 1.0;
    p.seed = 3;
    for (int i = 0; i < 2; i++) {
        p.ch[i].compliance_ul_per_mmhg = 3.5;
        p.ch[i].resistance_mmhg_per_mlh = 3.0;
        p.ch[i].own_line_ml = 0.5;
    }
    sim_init(&s, &p);
    double spm = steps_per_ml(syringe_by_ml(20)), acc[2] = {0, 0};
    double peak = 0, win = 0;
    int wn = 0;
    for (int k = 0; k < 5 * 3600 * 10; k++) {
        double q[2] = {a, k < 2 * 3600 * 10 ? b0 : b1};
        for (int c = 0; c < 2; c++) {
            acc[c] += q[c] / 3600.0 * 0.1 * spm;
            int n = (int)acc[c];
            acc[c] -= n;
            if (n) sim_step_motor(&s, c, n, spm);
        }
        sim_advance(&s, 100);
        if (k >= 2 * 3600 * 10) {
            win += sim_outlet_drug_ml_per_h(&s, 0);
            if (++wn == 600) {
                double dev = (win / wn - a) / a * 100.0;
                if (fabs(dev) > fabs(peak)) peak = dev;
                win = 0;
                wn = 0;
            }
        }
    }
    return peak;
}

TEST(test_predict_matches_sim) {
    line_geom_t g = geom();
    double before[2] = {1.0, 1.0}, after[2] = {1.0, 3.0};
    ig_effect_t e;
    ig_predict(&g, before, after, 0, 3 * 3600.0, &e);
    double truth = sim_truth_peak(1.0, 1.0, 3.0);
    ASSERT(e.peak_dev_pct > 0);
    ASSERT_NEAR(e.peak_dev_pct, truth, 5.0);
    ASSERT(e.extra_ml > 0);
}

TEST(test_decrease_negative) {
    line_geom_t g = geom();
    double before[2] = {1.0, 3.0}, after[2] = {1.0, 1.0};
    ig_effect_t e;
    ig_predict(&g, before, after, 0, 3 * 3600.0, &e);
    ASSERT(e.peak_dev_pct < 0);
    ASSERT(e.extra_ml < 0);
}

TEST(test_stage_reduces_peak) {
    line_geom_t g = geom();
    double before[2] = {1.0, 1.0}, after[2] = {1.0, 3.0};
    ig_effect_t single, staged;
    ig_predict(&g, before, after, 0, 3 * 3600.0, &single);
    double interval = 0;
    int n = ig_stage(&g, before, after, 0, 10.0, 16, &interval, &staged);
    ASSERT(fabs(single.peak_dev_pct) > 30.0);
    ASSERT(n > 1);
    ASSERT(fabs(staged.peak_dev_pct) <= 10.0);
    ASSERT(interval > 0);
}

TEST(test_no_change_zero) {
    line_geom_t g = geom();
    double r[2] = {1.0, 2.0};
    ig_effect_t e;
    ig_predict(&g, r, r, 0, 3600.0, &e);
    ASSERT_NEAR(e.peak_dev_pct, 0.0, 0.01);
    ASSERT_NEAR(e.extra_ml, 0.0, 1e-6);
}

int main(void) {
    RUN(test_predict_matches_sim);
    RUN(test_decrease_negative);
    RUN(test_stage_reduces_peak);
    RUN(test_no_change_zero);
    UNIT_END();
}
