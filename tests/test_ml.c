#include <math.h>
#include <stdio.h>

#include "unit.h"
#include "../src/core/ml_detect.h"
#include "ml_golden.h"

/* The C port computes the same features and probability as the Python model,
 * row by row, over two simulated episodes (one blocked, one normal with a pause). */
TEST(test_ml_matches_python_model) {
    static ml_t m;
    double ep = -1;
    int bad_f = 0, bad_p = 0;
    for (int i = 0; i < ML_GOLDEN_N; i++) {
        const double *g = ML_GOLDEN[i];
        if (g[0] != ep) { ml_init(&m); ep = g[0]; }
        ml_push_second(&m, g[1]);
        double f[ML_NF];
        ml_features(&m, g[2], g[3], g[4], f);
        for (int k = 0; k < ML_NF; k++) {
            if (fabs(f[k] - g[6 + k]) > 1e-6 * (1 + fabs(g[6 + k]))) {
                if (bad_f < 5) printf("row %d feature %d: c %.9g py %.9g\n", i, k, f[k], g[6 + k]);
                bad_f++;
            }
        }
        double p = ml_prob(f);
        if (fabs(p - g[5]) > 0.05) bad_p += 1000; /* a real mismatch, not a tie */
        if (fabs(p - g[5]) > 1e-6) {
            if (bad_p < 5) printf("row %d prob: c %.9g py %.9g\n", i, p, g[5]);
            bad_p++;
        }
    }
    ASSERT(bad_f == 0);
    ASSERT(bad_p <= 3); /* a feature exactly on a split may round the other way */
}

int main(void) {
    RUN(test_ml_matches_python_model);
    UNIT_END();
}
