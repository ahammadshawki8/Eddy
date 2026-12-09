#include "unit.h"
#include "../src/core/config.h"
#include "../src/core/doser.h"

static double spm20(void) { return steps_per_ml(syringe_by_ml(20)); }

TEST(test_rate_accuracy) {
    doser_t d;
    doser_init(&d, syringe_by_ml(20), 20.0);
    doser_set_rate(&d, 1.0);
    doser_start(&d);
    long total = 0;
    for (int i = 0; i < 3600; i++) total += doser_tick(&d, 1000);
    ASSERT_NEAR(total, spm20(), 1.0);
    ASSERT_NEAR(doser_delivered_ml(&d), 1.0, 0.001);
}

TEST(test_fractional_accumulation) {
    doser_t d;
    doser_init(&d, syringe_by_ml(20), 20.0);
    doser_set_rate(&d, 7.3);
    doser_start(&d);
    long total = 0;
    for (int i = 0; i < 10000; i++) total += doser_tick(&d, 1);
    ASSERT_NEAR(total, 7.3 / 3600000.0 * 10000.0 * spm20(), 1.0);
}

TEST(test_backoff_negative_steps) {
    doser_t d;
    doser_init(&d, syringe_by_ml(20), 20.0);
    doser_set_rate(&d, 1.0);
    doser_start(&d);
    for (int i = 0; i < 1000; i++) doser_tick(&d, 1000); /* 0.28 mL delivered */
    doser_backoff(&d, 0.05);
    long neg = 0, pos_during = 0;
    int ticks = 0;
    while (doser_backoff_pending(&d) && ticks < 100000) {
        int s = doser_tick(&d, 10);
        if (s < 0) neg += s; else pos_during += s;
        ticks++;
    }
    ASSERT_NEAR(neg, -0.05 * spm20(), 1.0);
    ASSERT(pos_during == 0);
    long after = 0;
    for (int i = 0; i < 100; i++) after += doser_tick(&d, 1000);
    ASSERT(after > 0);
}

TEST(test_empty_stops) {
    doser_t d;
    doser_init(&d, syringe_by_ml(20), 0.01);
    doser_set_rate(&d, 60.0);
    doser_start(&d);
    long total = 0;
    for (int i = 0; i < 1000; i++) total += doser_tick(&d, 100);
    ASSERT(total <= (long)(0.01 * spm20()));
    ASSERT(doser_empty(&d) == 1);
    ASSERT_NEAR(doser_remaining_ml(&d), 0.0, 0.0002);
}

TEST(test_paused_emits_nothing) {
    doser_t d;
    doser_init(&d, syringe_by_ml(20), 20.0);
    doser_set_rate(&d, 5.0);
    doser_start(&d);
    doser_tick(&d, 1000);
    doser_pause(&d);
    long total = 0;
    for (int i = 0; i < 100; i++) total += doser_tick(&d, 1000);
    ASSERT(total == 0);
}

TEST(test_prime_until_contact) {
    doser_t d;
    doser_init(&d, syringe_by_ml(20), 20.0);
    doser_set_rate(&d, 1.0);
    doser_prime(&d, 60.0);
    long fast = 0;
    for (int i = 0; i < 10; i++) fast += doser_tick(&d, 1000);
    ASSERT_NEAR(fast, 60.0 / 3600.0 * 10.0 * spm20(), 2.0);
    doser_contact(&d);
    long slow = 0;
    for (int i = 0; i < 10; i++) slow += doser_tick(&d, 1000);
    ASSERT_NEAR(slow, 1.0 / 3600.0 * 10.0 * spm20(), 2.0);
}

int main(void) {
    RUN(test_rate_accuracy);
    RUN(test_fractional_accumulation);
    RUN(test_backoff_negative_steps);
    RUN(test_empty_stops);
    RUN(test_paused_emits_nothing);
    RUN(test_prime_until_contact);
    UNIT_END();
}
