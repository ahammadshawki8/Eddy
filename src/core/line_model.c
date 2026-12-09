#include "line_model.h"

#include <math.h>
#include <string.h>

void lm_init(line_model_t *m, double forgetting) {
    memset(m, 0, sizeof *m);
    m->forgetting = forgetting;
    m->theta[0] = 0.9;
    m->theta[1] = 0.0;
    m->P[0][0] = m->P[1][1] = 1e4;
}

int lm_ready(const line_model_t *m) {
    return m->updates >= LM_READY_UPDATES && m->theta[0] > 0.0 && m->theta[0] < 1.0 &&
           m->theta[1] > 0.0;
}

double lm_predict(const line_model_t *m, double p_mmhg, double q_mlh) {
    return m->theta[0] * p_mmhg + m->theta[1] * q_mlh;
}

double lm_resistance(const line_model_t *m) { return m->theta[1] / (1.0 - m->theta[0]); }

double lm_tau_s(const line_model_t *m) { return -LM_FIT_S / log(m->theta[0]); }

double lm_compliance_ul_per_mmhg(const line_model_t *m) {
    /* tau [h] = R [mmHg per mL/h] * C [mL/mmHg] */
    double tau_h = lm_tau_s(m) / 3600.0;
    return tau_h / lm_resistance(m) * 1000.0;
}

double lm_residual(const line_model_t *m) { return m->last_p - m->p_model; }

static void rls_step(line_model_t *m, double x0, double x1, double y, double lambda) {
    double Px0 = m->P[0][0] * x0 + m->P[0][1] * x1;
    double Px1 = m->P[1][0] * x0 + m->P[1][1] * x1;
    double denom = lambda + x0 * Px0 + x1 * Px1;
    double k0 = Px0 / denom, k1 = Px1 / denom;
    double err = y - (m->theta[0] * x0 + m->theta[1] * x1);
    m->theta[0] += k0 * err;
    m->theta[1] += k1 * err;
    double P00 = (m->P[0][0] - k0 * Px0) / lambda;
    double P01 = (m->P[0][1] - k0 * Px1) / lambda;
    double P10 = (m->P[1][0] - k1 * Px0) / lambda;
    double P11 = (m->P[1][1] - k1 * Px1) / lambda;
    m->P[0][0] = P00;
    m->P[0][1] = P01;
    m->P[1][0] = P10;
    m->P[1][1] = P11;
}

void lm_update(line_model_t *m, double p_mmhg, double q_mlh, double dt_s) {
    m->last_p = p_mmhg;

    /* open-loop model at the sample rate, once the fit is usable */
    if (lm_ready(m)) {
        double a_dt = pow(m->theta[0], dt_s / LM_FIT_S);
        double r = lm_resistance(m);
        if (!m->model_started) {
            m->p_model = p_mmhg;
            m->model_started = 1;
        }
        m->p_model = a_dt * m->p_model + (1.0 - a_dt) * r * q_mlh;
    } else {
        m->p_model = p_mmhg;
    }

    m->win_t += dt_s;
    m->win_p += p_mmhg;
    m->win_q += q_mlh;
    m->win_n++;
    if (m->win_t + 1e-9 < LM_FIT_S) return;

    double pbar = m->win_p / m->win_n, qbar = m->win_q / m->win_n;
    m->win_t = m->win_p = m->win_q = 0;
    m->win_n = 0;

    if (m->have_prev) {
        /* A rate change (or the very first fit) opens a learning window; outside
         * it the fit is frozen, so sensor noise cannot make it drift. A rising,
         * occlusion-like residual also freezes it, so an occlusion is never learned. */
        if (fabs(qbar - m->prev_q) > 1e-6 || m->updates < LM_READY_UPDATES)
            m->learn_left_s = LM_LEARN_WINDOW_S;
        int anomalous = lm_ready(m) && lm_residual(m) > LM_FREEZE_RESIDUAL_MMHG;
        if (m->learn_left_s > 0 && !anomalous) {
            rls_step(m, m->prev_p, m->prev_q, pbar, m->forgetting);
            m->updates++;
        }
        if (m->learn_left_s > 0) m->learn_left_s -= LM_FIT_S;
    }
    m->prev_p = pbar;
    m->prev_q = qbar;
    m->have_prev = 1;
}
