#include "unit.h"
#include "../firmware/supervisor/supervisor_logic.h"

TEST(test_enabled_with_fresh_heartbeat) {
    sup_out_t o = sup_decide(1000, 900, 1);
    ASSERT(o.motors_enabled == 1);
    ASSERT(o.alarm == 0);
}

TEST(test_disabled_when_heartbeat_stale) {
    sup_out_t o = sup_decide(1301, 1000, 1);
    ASSERT(o.motors_enabled == 0);
    ASSERT(o.alarm == 1);
}

TEST(test_exactly_300ms_still_ok) {
    sup_out_t o = sup_decide(1300, 1000, 1);
    ASSERT(o.motors_enabled == 1);
}

TEST(test_no_request_means_disabled_without_alarm) {
    sup_out_t o = sup_decide(5000, 4990, 0);
    ASSERT(o.motors_enabled == 0);
    ASSERT(o.alarm == 0);
}

TEST(test_stale_without_request_is_quiet) {
    sup_out_t o = sup_decide(5000, 0, 0);
    ASSERT(o.motors_enabled == 0);
    ASSERT(o.alarm == 0);
}

TEST(test_millis_wraparound) {
    /* last edge just before the 32-bit millis() counter wraps */
    sup_out_t o = sup_decide(50u, 0xFFFFFFF0u, 1);
    ASSERT(o.motors_enabled == 1);
}

int main(void) {
    RUN(test_enabled_with_fresh_heartbeat);
    RUN(test_disabled_when_heartbeat_stale);
    RUN(test_exactly_300ms_still_ok);
    RUN(test_no_request_means_disabled_without_alarm);
    RUN(test_stale_without_request_is_quiet);
    RUN(test_millis_wraparound);
    UNIT_END();
}
