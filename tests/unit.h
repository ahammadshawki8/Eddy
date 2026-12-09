/* Minimal unit-test harness: no dependencies. */
#ifndef EDDY_UNIT_H
#define EDDY_UNIT_H

#include <math.h>
#include <stdio.h>

static int unit_failures = 0;
static int unit_checks = 0;

#define TEST(name) static void name(void)

#define ASSERT(cond)                                                          \
    do {                                                                      \
        unit_checks++;                                                        \
        if (!(cond)) {                                                        \
            unit_failures++;                                                  \
            printf("  FAIL %s:%d: %s\n", __FILE__, __LINE__, #cond);          \
        }                                                                     \
    } while (0)

#define ASSERT_NEAR(a, b, tol)                                                \
    do {                                                                      \
        double unit_a_ = (double)(a), unit_b_ = (double)(b);                  \
        unit_checks++;                                                        \
        if (!(fabs(unit_a_ - unit_b_) <= (double)(tol))) {                    \
            unit_failures++;                                                  \
            printf("  FAIL %s:%d: %s = %.6g, expected %.6g +- %.3g\n",        \
                   __FILE__, __LINE__, #a, unit_a_, unit_b_, (double)(tol));  \
        }                                                                     \
    } while (0)

#define RUN(name)                                                             \
    do {                                                                      \
        int before_ = unit_failures;                                          \
        name();                                                               \
        printf("%s %s\n", unit_failures == before_ ? "ok  " : "FAIL", #name); \
    } while (0)

#define UNIT_END()                                                            \
    do {                                                                      \
        printf("%d checks, %d failures\n", unit_checks, unit_failures);       \
        return unit_failures ? 1 : 0;                                         \
    } while (0)

#endif
