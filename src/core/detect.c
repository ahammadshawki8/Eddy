#include "detect.h"

#include <math.h>
#include <string.h>

#include "config.h"

/* Fixed blockage limit for this rig. 300 mmHg is the conventional-pump figure;
 * the bench rig runs near 0 to 5 mmHg, so it is calibrated lower (guardian -thr). */
static double threshold_mmhg = 300.0;
void detect_set_threshold(double mmhg) {
    if (mmhg >= 5.0 && mmhg <= HARD_LIMIT_MMHG) threshold_mmhg = mmhg;
}
double detect_threshold(void) { return threshold_mmhg; }

detect_params_t detect_defaults(void) {
    detect_params_t p;
    p.threshold_mmhg = threshold_mmhg;
    p.sd2_baseline_s = 120.0;
    p.sd2_window_s = 10.0;
    p.cusum_k = 0.5;
    p.cusum_h = 25.0;
    p.enabled = AL_THRESHOLD | AL_SD2 | AL_RESIDUAL;
    return p;
}

void det_init(detector_t *d, const detect_params_t *p) {
    memset(d, 0, sizeof *d);
    d->p = *p;
}

void det_rebaseline(detector_t *d, uint64_t t_ms) {
    d->base_start_ms = t_ms;
    d->base_sum = d->base_sumsq = 0;
    d->base_n = d->base_done = 0;
    d->win_start_ms = 0;
    d->win_sum = 0;
    d->win_n = d->win_hits = 0;
    d->cusum = 0;
}

static int bit_index(uint32_t bit) {
    switch (bit) {
    case AL_HARD_LIMIT: return 0;
    case AL_THRESHOLD: return 1;
    case AL_SD2: return 2;
    case AL_RESIDUAL: return 3;
    default: return -1;
    }
}

static void raise_bit(detector_t *d, uint32_t bit, uint64_t t_ms) {
    if (d->latched & bit) return;
    d->latched |= bit;
    d->first_ms[bit_index(bit)] = t_ms;
}

uint64_t det_first_ms(const detector_t *d, uint32_t bit) {
    int i = bit_index(bit);
    return i < 0 ? 0 : d->first_ms[i];
}

static void sd2_update(detector_t *d, uint64_t t_ms, double p) {
    if (!d->base_done) {
        if (t_ms < d->base_start_ms) return;
        d->base_sum += p;
        d->base_sumsq += p * p;
        d->base_n++;
        if ((t_ms - d->base_start_ms) / 1000.0 >= d->p.sd2_baseline_s && d->base_n > 1) {
            d->base_mean = d->base_sum / d->base_n;
            double var = d->base_sumsq / d->base_n - d->base_mean * d->base_mean;
            d->base_sd = var > 0 ? sqrt(var) : 0;
            d->base_done = 1;
            d->win_start_ms = t_ms;
        }
        return;
    }
    d->win_sum += p;
    d->win_n++;
    if ((t_ms - d->win_start_ms) / 1000.0 >= d->p.sd2_window_s) {
        double mean = d->win_sum / d->win_n;
        if (mean > d->base_mean + 2.0 * d->base_sd) d->win_hits++;
        else d->win_hits = 0;
        if (d->win_hits >= 3) raise_bit(d, AL_SD2, t_ms);
        d->win_sum = 0;
        d->win_n = 0;
        d->win_start_ms = t_ms;
    }
}

uint32_t det_update(detector_t *d, uint64_t t_ms, float p_mmhg, double residual_mmhg) {
    if (p_mmhg >= HARD_LIMIT_MMHG) raise_bit(d, AL_HARD_LIMIT, t_ms);
    if ((d->p.enabled & AL_THRESHOLD) && p_mmhg >= d->p.threshold_mmhg)
        raise_bit(d, AL_THRESHOLD, t_ms);
    if (d->p.enabled & AL_SD2) sd2_update(d, t_ms, p_mmhg);
    if (d->p.enabled & AL_RESIDUAL) {
        d->cusum += residual_mmhg - d->p.cusum_k;
        if (d->cusum < 0) d->cusum = 0;
        if (d->cusum >= d->p.cusum_h) raise_bit(d, AL_RESIDUAL, t_ms);
    }
    return d->latched;
}

/* slope in mmHg per minute from a least-squares fit over samples at SAMPLE_HZ */
static double slope_per_min(const float *x, int n) {
    double mt = (n - 1) / 2.0, mx = 0, num = 0, den = 0;
    for (int i = 0; i < n; i++) mx += x[i];
    mx /= n;
    for (int i = 0; i < n; i++) {
        num += (i - mt) * (x[i] - mx);
        den += (i - mt) * (i - mt);
    }
    return den > 0 ? num / den * SAMPLE_HZ * 60.0 : 0.0;
}

int co_occlusion(const float *pa, const float *pb, int n) {
    if (n < 3) return 0;
    double ma = 0, mb = 0;
    for (int i = 0; i < n; i++) {
        ma += pa[i];
        mb += pb[i];
    }
    ma /= n;
    mb /= n;
    double sab = 0, saa = 0, sbb = 0;
    for (int i = 0; i < n; i++) {
        sab += (pa[i] - ma) * (pb[i] - mb);
        saa += (pa[i] - ma) * (pa[i] - ma);
        sbb += (pb[i] - mb) * (pb[i] - mb);
    }
    if (saa <= 0 || sbb <= 0) return 0;
    double r = sab / sqrt(saa * sbb);
    return r > 0.8 && slope_per_min(pa, n) > 0.5 && slope_per_min(pb, n) > 0.5;
}
