#include "unit.h"
#include "../src/core/config.h"
#include "../src/core/detect.h"
#include "../src/core/line_model.h"
#include "../src/core/rig_sim.h"

/* Scenario: 3 min learning pulse at 10 mL/h, then `rate`; occlusion at 20 min.
 * Returns minutes from occlusion to the first alarm of `bit` (-1 if none by end). */
static double scenario(double rate, double noise, int occlude, double end_min, uint32_t bit,
                       uint32_t *all_bits) {
    static rig_sim_t sim;
    static line_model_t lm;
    static detector_t det;
    sim_params_t p = {0};
    p.shared_line_ml = 1.0;
    p.seed = 11;
    for (int i = 0; i < 2; i++) {
        p.ch[i].compliance_ul_per_mmhg = 3.5;
        p.ch[i].resistance_mmhg_per_mlh = 3.0;
        p.ch[i].noise_mmhg = noise;
        p.ch[i].own_line_ml = 0.5;
    }
    sim_init(&sim, &p);
    lm_init(&lm, 0.995);
    detect_params_t dp = detect_defaults();
    det_init(&det, &dp);
    double spm = steps_per_ml(syringe_by_ml(20)), acc = 0;
    uint64_t occl_ms = 20ull * 60000ull, end_ms = (uint64_t)(end_min * 60000.0);
    int rebased = 0;
    for (uint64_t t = 100; t <= end_ms; t += 100) {
        double q = t < 180000 ? 10.0 : rate;
        if (!rebased && t >= 180000) {
            det_rebaseline(&det, t);
            rebased = 1;
        }
        if (occlude && t == occl_ms) sim_set_occlusion(&sim, 0, 1);
        acc += q / 3600.0 * 0.1 * spm;
        int s = (int)acc;
        acc -= s;
        if (s) sim_step_motor(&sim, 0, s, spm);
        sim_advance(&sim, 100);
        float pm = sim_pressure(&sim, 0);
        lm_update(&lm, pm, q, 0.1);
        double r = lm_ready(&lm) ? lm_residual(&lm) : 0.0;
        det_update(&det, t, pm, r);
    }
    if (all_bits) *all_bits = det.latched;
    uint64_t f = det_first_ms(&det, bit);
    if (!f) return -1;
    return ((double)f - (double)occl_ms) / 60000.0;
}

TEST(test_residual_fast_at_1mlh) {
    double m = scenario(1.0, 0.5, 1, 140, AL_RESIDUAL, NULL);
    ASSERT(m >= 0);
    ASSERT(m < 10.0);
}

TEST(test_threshold_slow_at_1mlh) {
    double m = scenario(1.0, 0.5, 1, 140, AL_THRESHOLD, NULL);
    ASSERT(m < 0 || m > 60.0);
}

TEST(test_residual_at_half_mlh) {
    double m = scenario(0.5, 0.5, 1, 140, AL_RESIDUAL, NULL);
    ASSERT(m >= 0);
    ASSERT(m < 20.0);
}

TEST(test_no_false_alarm_2h) {
    uint32_t bits = 0;
    scenario(1.0, 0.5, 0, 140, AL_RESIDUAL, &bits);
    ASSERT(bits == 0);
}

TEST(test_hard_limit_always) {
    detector_t d;
    detect_params_t p = detect_defaults();
    p.enabled = 0; /* every optional detector off */
    det_init(&d, &p);
    uint32_t b = det_update(&d, 1000, 301.0f, 0.0);
    ASSERT(b & AL_HARD_LIMIT);
    ASSERT(det_first_ms(&d, AL_HARD_LIMIT) == 1000);
}

TEST(test_co_occlusion) {
    float a[100], b[100], flat[100];
    for (int i = 0; i < 100; i++) {
        a[i] = 5.0f + 0.1f * i;          /* 60 mmHg/min at 10 Hz */
        b[i] = 3.0f + 0.12f * i;
        flat[i] = 3.0f + ((i % 2) ? 0.2f : -0.2f);
    }
    ASSERT(co_occlusion(a, b, 100) == 1);
    ASSERT(co_occlusion(a, flat, 100) == 0);
}

int main(void) {
    RUN(test_residual_fast_at_1mlh);
    RUN(test_threshold_slow_at_1mlh);
    RUN(test_residual_at_half_mlh);
    RUN(test_no_false_alarm_2h);
    RUN(test_hard_limit_always);
    RUN(test_co_occlusion);
    UNIT_END();
}
