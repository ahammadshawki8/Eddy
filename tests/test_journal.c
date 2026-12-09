#include <string.h>

#include "unit.h"
#include "../src/core/journal.h"

static eddy_state_t sample_state(void) {
    eddy_state_t s;
    memset(&s, 0, sizeof s);
    s.state[0] = CH_RUNNING;
    s.state[1] = CH_PAUSED;
    s.rate[0] = 1.0;
    s.rate[1] = 2.5;
    s.delivered_ml[0] = 0.75;
    s.delivered_ml[1] = 1.25;
    s.remaining_ml[0] = 19.25;
    s.remaining_ml[1] = 8.75;
    s.alarms[1] = AL_THRESHOLD;
    s.syringe_ml[0] = 20;
    s.syringe_ml[1] = 10;
    return s;
}

TEST(test_record_is_64_bytes) { ASSERT(sizeof(jrec_t) == 64); }

TEST(test_round_trip) {
    jrec_t recs[4];
    eddy_state_t in = sample_state(), out;
    size_t n = j_encode_state(&in, 10, 5000, recs, 4);
    ASSERT(n == 2);
    ASSERT(j_recover(recs, n, &out) == 1);
    ASSERT(out.state[0] == CH_PAUSED); /* running restores as paused */
    ASSERT(out.state[1] == CH_PAUSED);
    ASSERT_NEAR(out.rate[1], 2.5, 1e-12);
    ASSERT_NEAR(out.delivered_ml[0], 0.75, 1e-12);
    ASSERT_NEAR(out.remaining_ml[1], 8.75, 1e-12);
    ASSERT(out.alarms[1] == AL_THRESHOLD);
    ASSERT(out.syringe_ml[1] == 10);
}

TEST(test_corrupt_last_falls_back) {
    jrec_t recs[4];
    eddy_state_t a = sample_state(), b = sample_state(), out;
    b.delivered_ml[0] = 0.9;
    j_encode_state(&a, 1, 1000, recs, 2);
    j_encode_state(&b, 3, 2000, recs + 2, 2);
    recs[3].payload[5] ^= 0xFF; /* CRC no longer matches */
    ASSERT(j_recover(recs, 4, &out) == 1);
    ASSERT_NEAR(out.delivered_ml[0], 0.75, 1e-12);
}

TEST(test_torn_write_ignored) {
    jrec_t recs[3];
    eddy_state_t a = sample_state(), out;
    j_encode_state(&a, 1, 1000, recs, 2);
    memset(&recs[2], 0, sizeof recs[2]);
    memset(&recs[2], 0xAB, 20); /* half-written record */
    ASSERT(j_recover(recs, 3, &out) == 1);
    ASSERT_NEAR(out.delivered_ml[1], 1.25, 1e-12);
}

TEST(test_recover_keeps_alarm_paused) {
    jrec_t recs[2];
    eddy_state_t a = sample_state(), out;
    a.state[0] = CH_ALARM;
    a.alarms[0] = AL_RESIDUAL;
    j_encode_state(&a, 1, 1000, recs, 2);
    ASSERT(j_recover(recs, 2, &out) == 1);
    ASSERT(out.alarms[0] & AL_RESIDUAL);
    ASSERT(out.state[0] == CH_ALARM || out.state[0] == CH_PAUSED);
    ASSERT(out.state[0] != CH_RUNNING);
}

TEST(test_empty_journal) {
    eddy_state_t out;
    ASSERT(j_recover(NULL, 0, &out) == 0);
}

TEST(test_crc32_known_value) {
    ASSERT(crc32("123456789", 9) == 0xCBF43926u);
}

int main(void) {
    RUN(test_record_is_64_bytes);
    RUN(test_round_trip);
    RUN(test_corrupt_last_falls_back);
    RUN(test_torn_write_ignored);
    RUN(test_recover_keeps_alarm_paused);
    RUN(test_empty_journal);
    RUN(test_crc32_known_value);
    UNIT_END();
}
