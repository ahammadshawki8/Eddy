/* Deterministic physics simulator of two syringe channels feeding one shared line.
 * Each channel: plunger pushes volume into a compliant chamber (syringe + tubing);
 * outflow q = P / R when open, 0 when occluded; dP/dt = (q_in - q_out) / C.
 * Each channel's own line and the shared line are plug flow. */
#ifndef EDDY_RIG_SIM_H
#define EDDY_RIG_SIM_H

#include <stdint.h>

#define SIM_HIST 8192

typedef struct {
    double compliance_ul_per_mmhg;
    double resistance_mmhg_per_mlh;
    double noise_mmhg;
    double stiction_mmhg;
    double own_line_ml;
} sim_channel_params_t;

typedef struct {
    double shared_line_ml;
    uint32_t seed;
    sim_channel_params_t ch[2];
} sim_params_t;

/* Piecewise-linear cumulative mass of drug vs cumulative volume. */
typedef struct {
    double v[SIM_HIST];
    double m[SIM_HIST][2];
    int n;
    double c0[2]; /* concentration used before the first breakpoint */
} sim_cum_t;

typedef struct {
    sim_params_t p;
    uint64_t t_ms;
    uint32_t rng;
    double pressure[2];      /* true chamber pressure */
    float measured[2];       /* last noisy reading */
    int occluded[2];
    double conc[2];          /* concentration of each channel's syringe */
    double out_ml[2];        /* cumulative volume out of each chamber */
    double shared_ml;        /* cumulative volume into the shared line */
    sim_cum_t own[2];        /* drug entering each own line */
    sim_cum_t shared;        /* drug entering the shared line (both drugs) */
    double outlet_mass[2];   /* cumulative drug delivered at the patient end */
    double outlet_rate[2];   /* drug delivery rate at the patient end, mL/h */
} rig_sim_t;

void sim_init(rig_sim_t *s, const sim_params_t *p);
void sim_step_motor(rig_sim_t *s, int ch, int steps, double steps_per_ml);
void sim_set_occlusion(rig_sim_t *s, int ch, int on);
void sim_set_concentration(rig_sim_t *s, int ch, double c);
void sim_advance(rig_sim_t *s, uint64_t dt_ms);
float sim_pressure(const rig_sim_t *s, int ch);
double sim_outlet_drug_ml_per_h(const rig_sim_t *s, int ch);

#endif
