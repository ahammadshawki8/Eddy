#include "ml_detect.h"

#include <math.h>
#include <string.h>

void ml_init(ml_t *m) { memset(m, 0, sizeof *m); }

void ml_push_second(ml_t *m, double p) {
    m->h[m->head] = p;
    m->head = (m->head + 1) % ML_HIST;
    if (m->n < ML_HIST) m->n++;
}

/* Value k seconds ago (k = 0 newest). Before the first sample the oldest value is
 * repeated, matching the edge padding used in training. */
static double ago(const ml_t *m, int k) {
    if (k >= m->n) k = m->n - 1;
    int i = (m->head - 1 - k) % ML_HIST;
    if (i < 0) i += ML_HIST;
    return m->h[i];
}

/* Least-squares slope over the last w seconds, per second. */
static double slope(const ml_t *m, int w) {
    double c = (w - 1) / 2.0, sjj = 0, s = 0;
    for (int j = 0; j < w; j++) {
        double d = j - c;
        sjj += d * d;
        s += d * ago(m, w - 1 - j);
    }
    return s / sjj;
}

void ml_features(const ml_t *m, double rate, double resid, double since_s, double f[ML_NF]) {
    double p = ago(m, 0);
    double s10 = slope(m, 10) * 60, s30 = slope(m, 30) * 60, s60 = slope(m, 60) * 60, s120 = slope(m, 120) * 60;
    double lo = p;
    for (int k = 0; k < ML_HIST; k++) {
        double v = ago(m, k);
        if (v < lo) lo = v;
    }
    /* SD of the last 10 one-second differences (population SD) / sqrt(2) */
    double d[10], mean = 0;
    for (int k = 0; k < 10; k++) {
        d[k] = (k + 1 < m->n) ? ago(m, k) - ago(m, k + 1) : 0.0;
        mean += d[k];
    }
    mean /= 10;
    double var = 0;
    for (int k = 0; k < 10; k++) var += (d[k] - mean) * (d[k] - mean);
    double r = rate > 0.25 ? rate : 0.25;
    f[0] = s10; f[1] = s30; f[2] = s60; f[3] = s120;
    f[4] = rate;
    f[5] = p - lo;
    f[6] = resid;
    f[7] = since_s < ML_SINCE_CAP_S ? since_s : ML_SINCE_CAP_S;
    f[8] = sqrt(var / 10) / sqrt(2.0);
    f[9] = s30 / r;
    f[10] = s60 / r;
    f[11] = s10 - s60;
    f[12] = p;
}

double ml_prob(const double f[ML_NF]) {
    double z = ML_BASELINE;
    for (int t = 0; t < ML_NTREES; t++) {
        int i = ML_ROOTS[t];
        while (ML_NODES[i].feat >= 0) i = f[ML_NODES[i].feat] <= ML_NODES[i].v ? ML_NODES[i].left : ML_NODES[i].right;
        z += ML_NODES[i].v;
    }
    return 1.0 / (1.0 + exp(-z));
}
