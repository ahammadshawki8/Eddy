/* HX710B 24-bit ADC: frame decode, timing validity and pressure calibration.
 * The chip powers down if its clock stays high for more than about 60 us,
 * so a frame is only trusted when every high phase was 40 us or shorter. */
#ifndef EDDY_HX710B_H
#define EDDY_HX710B_H

#include <stdint.h>

#define HX710B_MAX_HIGH_NS 40000u

typedef struct {
    int32_t zero_counts;
    double counts_per_mmhg;
} hx_cal_t;

int32_t hx710b_decode(uint32_t raw24);
int hx710b_frame_ok(uint32_t max_high_ns);
/* 0 for all-zero or all-one frames: what a floating or shorted DATA line clocks out */
int hx710b_raw_ok(uint32_t raw24);
void hx_cal_two_point(hx_cal_t *c, int32_t c0, int32_t c1, double mmhg1);
float hx_to_mmhg(const hx_cal_t *c, int32_t counts);
uint32_t hx710b_sim_encode(float mmhg, const hx_cal_t *c);

#endif
