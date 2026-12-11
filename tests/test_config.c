#include "unit.h"
#include "../src/core/config.h"

TEST(test_steps_per_ml_20ml) {
    const syringe_t *s = syringe_by_ml(20);
    ASSERT(s != NULL);
    /* 2560 microsteps per mm, 20.27 mm bore: 2560 * 1000 / (pi * 10.135^2) = 7933 */
    if (s) ASSERT_NEAR(steps_per_ml(s), 7933.0, 5.0);
}

TEST(test_unknown_syringe) {
    ASSERT(syringe_by_ml(30) == NULL);
}

TEST(test_known_sizes) {
    ASSERT(syringe_by_ml(10) != NULL);
    ASSERT(syringe_by_ml(50) != NULL);
}

int main(void) {
    RUN(test_steps_per_ml_20ml);
    RUN(test_unknown_syringe);
    RUN(test_known_sizes);
    UNIT_END();
}
