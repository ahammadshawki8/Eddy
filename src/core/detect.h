/* Occlusion detectors (C3). All latch: once raised, a bit stays set until det_init.
 *  - hard limit: pressure >= HARD_LIMIT_MMHG (always on; cannot be disabled)
 *  - threshold: pressure >= threshold_mmhg (the conventional-pump baseline)
 *  - 2xSD (after Doesburg et al. 2021): mean of the last window exceeds the
 *    baseline mean + 2 SD for 3 consecutive windows
 *  - residual: one-sided CUSUM on (model residual - k), alarm at h */
#ifndef EDDY_DETECT_H
#define EDDY_DETECT_H

#include <stdint.h>

#include "eddy_types.h"

typedef struct {
    double threshold_mmhg;
    double sd2_baseline_s;
    double sd2_window_s;
    double cusum_k;
    double cusum_h;
    uint32_t enabled; /* mask of AL_THRESHOLD | AL_SD2 | AL_RESIDUAL */
} detect_params_t;

typedef struct {
    detect_params_t p;
    uint32_t latched;
    uint64_t first_ms[4]; /* hard, threshold, sd2, residual */
    /* 2xSD state */
    uint64_t base_start_ms;
    double base_sum, base_sumsq;
    int base_n, base_done;
    double base_mean, base_sd;
    uint64_t win_start_ms;
    double win_sum;
    int win_n, win_hits;
    /* residual CUSUM */
    double cusum;
} detector_t;

detect_params_t detect_defaults(void);
void detect_set_threshold(double mmhg); /* 5 to HARD_LIMIT_MMHG; others ignored */
double detect_threshold(void);
void det_init(detector_t *d, const detect_params_t *p);
void det_rebaseline(detector_t *d, uint64_t t_ms);
uint32_t det_update(detector_t *d, uint64_t t_ms, float p_mmhg, double residual_mmhg);
uint64_t det_first_ms(const detector_t *d, uint32_t bit);
int co_occlusion(const float *pa, const float *pb, int n);

#endif
