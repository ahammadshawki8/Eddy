#include "rig_sim.h"

#include <math.h>
#include <string.h>

/* ---- deterministic PRNG (xorshift32) and Gaussian noise ---- */
static uint32_t rng_next(rig_sim_t *s) {
    uint32_t x = s->rng;
    x ^= x << 13;
    x ^= x >> 17;
    x ^= x << 5;
    s->rng = x;
    return x;
}

static double rng_uniform(rig_sim_t *s) {
    return (rng_next(s) + 1.0) / 4294967297.0; /* (0,1) */
}

static double rng_gauss(rig_sim_t *s) {
    double u1 = rng_uniform(s), u2 = rng_uniform(s);
    return sqrt(-2.0 * log(u1)) * cos(2.0 * M_PI * u2);
}

/* ---- cumulative mass history ---- */
static void cum_init(sim_cum_t *c, double c0a, double c0b) {
    c->n = 0;
    c->c0[0] = c0a;
    c->c0[1] = c0b;
}

/* Breakpoints closer than this (mL) are merged into a moving head, so the history
 * spans several mL of line volume regardless of the tick rate. */
#define CUM_RESOLUTION_ML 0.0005

static void cum_push(sim_cum_t *c, double v, double ma, double mb) {
    if (c->n >= 2 && v - c->v[c->n - 2] < CUM_RESOLUTION_ML) {
        c->v[c->n - 1] = v;
        c->m[c->n - 1][0] = ma;
        c->m[c->n - 1][1] = mb;
        return;
    }
    if (c->n == SIM_HIST) { /* drop the oldest half; plug-flow look-back is short */
        memmove(c->v, c->v + SIM_HIST / 2, sizeof(double) * (SIM_HIST / 2));
        memmove(c->m, c->m + SIM_HIST / 2, sizeof(c->m[0]) * (SIM_HIST / 2));
        c->n = SIM_HIST / 2;
    }
    c->v[c->n] = v;
    c->m[c->n][0] = ma;
    c->m[c->n][1] = mb;
    c->n++;
}

/* Cumulative mass of drug k that entered by cumulative volume v. */
static double cum_eval(const sim_cum_t *c, double v, int k) {
    if (c->n == 0 || v <= c->v[0]) {
        double v0 = c->n ? c->v[0] : 0.0, m0 = c->n ? c->m[0][k] : 0.0;
        return m0 + (v - v0) * c->c0[k];
    }
    if (v >= c->v[c->n - 1]) return c->m[c->n - 1][k];
    int lo = 0, hi = c->n - 1;
    while (hi - lo > 1) {
        int mid = (lo + hi) / 2;
        if (c->v[mid] <= v) lo = mid; else hi = mid;
    }
    double f = (v - c->v[lo]) / (c->v[hi] - c->v[lo]);
    return c->m[lo][k] + f * (c->m[hi][k] - c->m[lo][k]);
}

void sim_init(rig_sim_t *s, const sim_params_t *p) {
    memset(s, 0, sizeof *s);
    s->p = *p;
    s->rng = p->seed ? p->seed : 1u;
    for (int i = 0; i < 2; i++) {
        s->conc[i] = 1.0;
        /* lines start primed with each channel's own drug */
        cum_init(&s->own[i], i == 0 ? 1.0 : 0.0, i == 1 ? 1.0 : 0.0);
        cum_push(&s->own[i], 0.0, 0.0, 0.0);
    }
    cum_init(&s->shared, 0.5, 0.5);
    cum_push(&s->shared, 0.0, 0.0, 0.0);
}

void sim_step_motor(rig_sim_t *s, int ch, int steps, double steps_per_ml) {
    double dv_ml = steps / steps_per_ml;
    s->pressure[ch] += dv_ml * 1000.0 / s->p.ch[ch].compliance_ul_per_mmhg;
    if (s->pressure[ch] < 0) s->pressure[ch] = 0;
}

void sim_set_occlusion(rig_sim_t *s, int ch, int on) { s->occluded[ch] = on; }

void sim_set_concentration(rig_sim_t *s, int ch, double c) { s->conc[ch] = c; }

void sim_advance(rig_sim_t *s, uint64_t dt_ms) {
    double dt_h = dt_ms / 3600000.0;
    double vout[2] = {0, 0};
    for (int i = 0; i < 2; i++) {
        const sim_channel_params_t *cp = &s->p.ch[i];
        if (!s->occluded[i]) {
            double c_ml = cp->compliance_ul_per_mmhg / 1000.0;
            double tau_h = cp->resistance_mmhg_per_mlh * c_ml;
            double p1 = s->pressure[i] * exp(-dt_h / tau_h);
            vout[i] = (s->pressure[i] - p1) * c_ml;
            s->pressure[i] = p1;
        }
        /* syringe contents entering this channel's own line */
        double v_in = s->out_ml[i] + vout[i];
        sim_cum_t *own = &s->own[i];
        double m_prev = own->m[own->n - 1][i];
        cum_push(own, v_in, i == 0 ? m_prev + vout[i] * s->conc[i] : 0.0,
                 i == 1 ? m_prev + vout[i] * s->conc[i] : 0.0);
        s->out_ml[i] = v_in;
    }
    /* own-line outlets feed the shared line (plug flow delay = own volume) */
    double ma = 0, mb = 0;
    for (int i = 0; i < 2; i++) {
        double m = cum_eval(&s->own[i], s->out_ml[i] - s->p.ch[i].own_line_ml, i);
        if (i == 0) ma = m; else mb = m;
    }
    s->shared_ml = s->out_ml[0] + s->out_ml[1];
    cum_push(&s->shared, s->shared_ml, ma, mb);
    /* patient end: what entered the shared line one shared volume earlier */
    for (int k = 0; k < 2; k++) {
        double m = cum_eval(&s->shared, s->shared_ml - s->p.shared_line_ml, k);
        s->outlet_rate[k] = dt_h > 0 ? (m - s->outlet_mass[k]) / dt_h : 0.0;
        s->outlet_mass[k] = m;
    }
    for (int i = 0; i < 2; i++) {
        const sim_channel_params_t *cp = &s->p.ch[i];
        double noise = cp->noise_mmhg > 0 ? cp->noise_mmhg * rng_gauss(s) : 0.0;
        double stick = cp->stiction_mmhg > 0 ? cp->stiction_mmhg * (rng_uniform(s) - 0.5) : 0.0;
        s->measured[i] = (float)(s->pressure[i] + noise + stick);
    }
    s->t_ms += dt_ms;
}

float sim_pressure(const rig_sim_t *s, int ch) {
    return s->t_ms == 0 ? (float)s->pressure[ch] : s->measured[ch];
}

double sim_outlet_drug_ml_per_h(const rig_sim_t *s, int ch) { return s->outlet_rate[ch]; }
