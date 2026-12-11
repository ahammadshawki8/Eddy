#include "hx710b.h"

#include <math.h>

int32_t hx710b_decode(uint32_t raw24) {
    raw24 &= 0xFFFFFFu;
    if (raw24 & 0x800000u) return (int32_t)(raw24 | 0xFF000000u);
    return (int32_t)raw24;
}

int hx710b_frame_ok(uint32_t max_high_ns) { return max_high_ns <= HX710B_MAX_HIGH_NS; }

int hx710b_raw_ok(uint32_t raw24) {
    raw24 &= 0xFFFFFFu;
    return raw24 != 0u && raw24 != 0xFFFFFFu;
}

void hx_cal_two_point(hx_cal_t *c, int32_t c0, int32_t c1, double mmhg1) {
    c->zero_counts = c0;
    c->counts_per_mmhg = (double)(c1 - c0) / mmhg1;
}

float hx_to_mmhg(const hx_cal_t *c, int32_t counts) {
    return (float)((counts - c->zero_counts) / c->counts_per_mmhg);
}

uint32_t hx710b_sim_encode(float mmhg, const hx_cal_t *c) {
    double counts = c->zero_counts + mmhg * c->counts_per_mmhg;
    long v = lround(counts);
    if (v > 8388607L) v = 8388607L;
    if (v < -8388608L) v = -8388608L;
    return (uint32_t)v & 0xFFFFFFu;
}
