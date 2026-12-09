/* Shared-line transport model and Interaction Guard (C1).
 * Two channels feed one shared line (plug flow, volume shared_line_ml) to the
 * patient. Each channel's outflow follows its commanded rate with a first-order
 * lag tau_s (from the learned line model). Every parcel in the shared line keeps
 * the drug mix it had when it entered, so changing one pump's rate changes how
 * fast the *other* drug already in the line reaches the patient. */
#ifndef EDDY_TRANSPORT_H
#define EDDY_TRANSPORT_H

typedef struct {
    double own_line_ml[2];
    double shared_line_ml;
    double tau_s[2];
} line_geom_t;

typedef struct {
    double peak_dev_pct; /* signed deviation of the target drug's delivery rate */
    double t_peak_s;
    double extra_ml;     /* signed extra drug volume delivered vs intended */
} ig_effect_t;

#define IG_DT_S 2.0
#define IG_MAX_HORIZON_S (8.0 * 3600.0)

void ig_predict(const line_geom_t *g, const double rate_before[2], const double rate_after[2],
                int target_ch, double horizon_s, ig_effect_t *out);

/* Smallest number of equal rate steps (1..max_steps) whose predicted peak
 * deviation is at most max_dev_pct; interval is one shared-line transit time
 * at the lower of the two totals. Returns max_steps if none meets the limit. */
int ig_stage(const line_geom_t *g, const double rate_before[2], const double rate_after[2],
             int target_ch, double max_dev_pct, int max_steps, double *interval_s_out,
             ig_effect_t *out);

#endif
