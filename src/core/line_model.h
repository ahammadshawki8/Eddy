/* Learned line model (C2): recursive least squares fit of a first-order model
 *   Pbar[n+1] = a * Pbar[n] + b * qbar[n]
 * on 1 s averages of pressure (mmHg) and commanded flow (mL/h).
 * From (a, b): R = b / (1 - a), tau = -T / ln(a), C = tau / R.
 * Once ready, an open-loop copy of the model predicts the open-line pressure;
 * the residual (measured - predicted) feeds the occlusion detector. Learning
 * happens only in a window after a rate change, and pauses on a rising
 * (occlusion-like) residual, so noise cannot make it drift and an occlusion is
 * never learned as normal behaviour. */
#ifndef EDDY_LINE_MODEL_H
#define EDDY_LINE_MODEL_H

#define LM_FIT_S 1.0
#define LM_READY_UPDATES 60
#define LM_FREEZE_RESIDUAL_MMHG 2.0
#define LM_LEARN_WINDOW_S 240.0

typedef struct {
    double forgetting;
    double theta[2];   /* a, b */
    double P[2][2];    /* RLS covariance */
    int updates;
    double learn_left_s;
    /* 1 s averaging window */
    double win_t, win_p, win_q;
    int win_n;
    double prev_p, prev_q;
    int have_prev;
    /* open-loop prediction at the sample rate */
    double p_model;
    double last_p;
    int model_started;
} line_model_t;

void lm_init(line_model_t *m, double forgetting);
void lm_update(line_model_t *m, double p_mmhg, double q_mlh, double dt_s);
int lm_ready(const line_model_t *m);
double lm_predict(const line_model_t *m, double p_mmhg, double q_mlh);
double lm_residual(const line_model_t *m);
double lm_resistance(const line_model_t *m);
double lm_tau_s(const line_model_t *m);
double lm_compliance_ul_per_mmhg(const line_model_t *m);

#endif
