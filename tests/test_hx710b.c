#include "unit.h"
#include "../src/core/hx710b.h"

TEST(test_decode_sign_extension) {
    ASSERT(hx710b_decode(0x800000u) == -8388608);
    ASSERT(hx710b_decode(0x7FFFFFu) == 8388607);
    ASSERT(hx710b_decode(0x000001u) == 1);
    ASSERT(hx710b_decode(0xFFFFFFu) == -1);
}

TEST(test_frame_timing_limit) {
    ASSERT(hx710b_frame_ok(40000u) == 1);
    ASSERT(hx710b_frame_ok(40001u) == 0);
}

TEST(test_stuck_data_line_rejected) {
    /* A floating or shorted DATA line clocks out all zeros or all ones */
    ASSERT(hx710b_raw_ok(0x000000u) == 0);
    ASSERT(hx710b_raw_ok(0xFFFFFFu) == 0);
    ASSERT(hx710b_raw_ok(0x000001u) == 1);
    ASSERT(hx710b_raw_ok(0x7FFFFFu) == 1);
    ASSERT(hx710b_raw_ok(0x80F00Du) == 1);
}

TEST(test_two_point_calibration) {
    hx_cal_t c;
    hx_cal_two_point(&c, 1000, 74600, 73.6);
    ASSERT_NEAR(hx_to_mmhg(&c, 37800), 36.8, 0.01);
    ASSERT_NEAR(hx_to_mmhg(&c, 1000), 0.0, 0.01);
}

TEST(test_encode_round_trip) {
    hx_cal_t c;
    hx_cal_two_point(&c, 1000, 74600, 73.6);
    float values[] = {0.0f, 12.5f, 73.6f, 250.0f, -5.0f};
    for (int i = 0; i < 5; i++) {
        uint32_t raw = hx710b_sim_encode(values[i], &c);
        ASSERT_NEAR(hx_to_mmhg(&c, hx710b_decode(raw)), values[i], 0.01);
    }
}

int main(void) {
    RUN(test_decode_sign_extension);
    RUN(test_frame_timing_limit);
    RUN(test_stuck_data_line_rejected);
    RUN(test_two_point_calibration);
    RUN(test_encode_round_trip);
    UNIT_END();
}
