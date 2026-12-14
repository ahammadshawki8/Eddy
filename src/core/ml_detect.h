/* ML blockage detector (C3, fourth detector).
 *
 * A gradient-boosted tree model, trained offline on randomised simulator runs that
 * include the disturbances seen on the rig (start-up jolts, pause / resume, rate
 * changes, syringe height steps, tube bumps, sensor drift), scores each second of
 * pressure history. An alarm needs the probability to stay >= ML_TAU for ML_K
 * seconds. It only adds alarms: the hard limit, the calibrated threshold, 2xSD and
 * the residual detector all keep running underneath.
 *
 * Features (1 s means, causal, mirrored from tools/ml/train.py):
 *   s10 s30 s60 s120  least-squares pressure slope over the last N s, mmHg/min
 *   rate              set rate while flowing, else 0 (mL/h)
 *   rise120           pressure above its minimum over the last 120 s
 *   resid             pressure minus the line model's expectation (0 until learned)
 *   since             seconds since the last start, resume or rate change (cap 600)
 *   sd10              noise: SD of 1 s differences over 10 s / sqrt(2)
 *   s30n s60n         slopes divided by the rate (blockage: rise ~ rate / compliance)
 *   curv              s10 - s60 (a jolt decays, a blockage keeps rising)
 *   p                 pressure */
#ifndef EDDY_ML_DETECT_H
#define EDDY_ML_DETECT_H

#include <stdint.h>

#define ML_HIST 120
#define ML_NF 13
#define ML_SINCE_CAP_S 600.0

typedef struct {
    int16_t feat; /* -1 = leaf */
    int32_t left, right;
    double v;     /* threshold (go left if x <= v) or leaf value */
} ml_node_t;

typedef struct {
    double h[ML_HIST]; /* ring of 1 s mean pressures */
    int n, head;
    double acc;        /* current second's sum */
    int nacc;
    uint64_t sec;
    int above;         /* consecutive seconds with prob >= ML_TAU */
    double prob;       /* last probability */
} ml_t;

extern const double ML_TAU;
extern const int ML_K;
extern const double ML_BASELINE;
extern const int ML_NTREES;
extern const ml_node_t ML_NODES[];
extern const int ML_ROOTS[];

void ml_init(ml_t *m);
void ml_push_second(ml_t *m, double p_mean);
void ml_features(const ml_t *m, double rate, double resid, double since_s, double f[ML_NF]);
double ml_prob(const double f[ML_NF]);

#endif
