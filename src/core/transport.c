#include "transport.h"

#include <math.h>

#define IG_N 14402 /* IG_MAX_HORIZON_S / IG_DT_S + 2 */

/* History of the shared-line inlet: cumulative volume (mL) and cumulative
 * target-drug volume (mL), one entry per IG_DT_S. Static: single caller. */
static double hist_v[IG_N];
static double hist_m[IG_N];

/* Cumulative target drug that entered by cumulative volume v. Before t = 0 the
 * line carried the steady "before" mix (fraction f0). */
static double inlet_mass(int n, double v, double f0) {
    if (v <= 0) return v * f0;
    int lo = 0, hi = n - 1;
    if (v >= hist_v[hi]) return hist_m[hi];
    while (hi - lo > 1) {
        int mid = (lo + hi) / 2;
        if (hist_v[mid] <= v) lo = mid; else hi = mid;
    }
    double span = hist_v[hi] - hist_v[lo];
    double f = span > 0 ? (v - hist_v[lo]) / span : 0;
    return hist_m[lo] + f * (hist_m[hi] - hist_m[lo]);
}

/* Simulate an n-step schedule from `before` to `after`, one step every interval_s. */
static void simulate(const line_geom_t *g, const double before[2], const double after[2],
                     int target, int n_steps, double interval_s, double horizon_s,
                     ig_effect_t *out) {
    if (horizon_s > IG_MAX_HORIZON_S) horizon_s = IG_MAX_HORIZON_S;
    int steps = (int)(horizon_s / IG_DT_S);
    double q_out[2] = {before[0], before[1]};
    double tot0 = before[0] + before[1];
    double f0 = tot0 > 0 ? before[target] / tot0 : 0;
    double ref = after[target];
    double prev_out_mass = inlet_mass(0, -g->shared_line_ml, f0);
    double v = 0, m = 0;
    int n = 0;
    out->peak_dev_pct = 0;
    out->t_peak_s = 0;
    out->extra_ml = 0;
    hist_v[n] = 0;
    hist_m[n] = 0;
    n++;
    for (int k = 1; k <= steps; k++) {
        double t = k * IG_DT_S;
        int done = interval_s > 0 ? (int)floor((t - IG_DT_S) / interval_s) + 1 : n_steps;
        if (done > n_steps) done = n_steps;
        double frac = n_steps > 0 ? (double)done / n_steps : 1.0;
        for (int c = 0; c < 2; c++) {
            double cmd = before[c] + (after[c] - before[c]) * frac;
            double a = g->tau_s[c] > 0 ? exp(-IG_DT_S / g->tau_s[c]) : 0.0;
            q_out[c] = cmd + (q_out[c] - cmd) * a;
        }
        double dv = (q_out[0] + q_out[1]) * IG_DT_S / 3600.0;
        double dm = q_out[target] * IG_DT_S / 3600.0;
        v += dv;
        m += dm;
        hist_v[n] = v;
        hist_m[n] = m;
        n++;
        double out_mass = inlet_mass(n, v - g->shared_line_ml, f0);
        double rate = (out_mass - prev_out_mass) / (IG_DT_S / 3600.0);
        prev_out_mass = out_mass;
        if (ref > 0) {
            double dev = (rate - ref) / ref * 100.0;
            if (fabs(dev) > fabs(out->peak_dev_pct)) {
                out->peak_dev_pct = dev;
                out->t_peak_s = t;
            }
        }
        out->extra_ml += (rate - ref) * IG_DT_S / 3600.0;
    }
}

void ig_predict(const line_geom_t *g, const double rate_before[2], const double rate_after[2],
                int target_ch, double horizon_s, ig_effect_t *out) {
    simulate(g, rate_before, rate_after, target_ch, 1, 0.0, horizon_s, out);
}

int ig_stage(const line_geom_t *g, const double rate_before[2], const double rate_after[2],
             int target_ch, double max_dev_pct, int max_steps, double *interval_s_out,
             ig_effect_t *out) {
    double tb = rate_before[0] + rate_before[1], ta = rate_after[0] + rate_after[1];
    double lower = tb < ta ? tb : ta;
    double transit_s = lower > 0 ? g->shared_line_ml / lower * 3600.0 : 0;
    *interval_s_out = transit_s;
    for (int n = 1; n <= max_steps; n++) {
        double horizon = transit_s * (n + 2);
        simulate(g, rate_before, rate_after, target_ch, n, transit_s, horizon, out);
        if (fabs(out->peak_dev_pct) <= max_dev_pct) return n;
    }
    return max_steps;
}
