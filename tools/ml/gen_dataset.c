/* Training data for the ML blockage detector.
 *
 * Runs the real guardian (trial mode: detectors log, dosing continues) against the
 * rig simulator with randomised line physics and the disturbances seen on the bench:
 *   - start-up jolt: after a start, resume or rate change the plunger sticks for a few
 *     seconds (steps taken up by backlash), then slips and dumps them at once
 *   - pause / resume, rate changes
 *   - syringe height moved (hydrostatic offset step), tube bumped (short spike),
 *     slow sensor drift
 * and, in about half the episodes, a full or partial blockage at a random moment
 * (sometimes right after a resume, the case that fooled the residual detector).
 *
 * One row per second of the test segment (plus 150 s of history before it):
 *   ep,t,p,rate,state,expect,lmready,since,occ,alarms
 * and one row per episode in <prefix>_episodes.csv.
 *
 * Build: gcc -std=c11 -O2 -D_USE_MATH_DEFINES -o build/gen_dataset tools/ml/gen_dataset.c src/core/(every .c) -lm
 * Run:   build/gen_dataset <first_ep> <count> <prefix>
 */
#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "../../src/core/config.h"
#include "../../src/core/guardian.h"
#include "../../src/core/rig_sim.h"

static uint32_t rs;
static double urand(void) {
    rs ^= rs << 13; rs ^= rs >> 17; rs ^= rs << 5;
    return (rs + 1.0) / 4294967297.0;
}
static double uni(double a, double b) { return a + (b - a) * urand(); }
static double logu(double a, double b) { return exp(uni(log(a), log(b))); }

typedef struct {
    guardian_t g;
    rig_sim_t sim;
    uint64_t t;
    press_sample_t in[2];
    g_out_t out;
    double spm;
    /* disturbances on channel A */
    double offset;          /* hydrostatic offset, mmHg */
    double drift_per_s;     /* sensor drift, mmHg/s */
    double bump, bump_tau;  /* decaying spike, mmHg, s */
    uint64_t stick_until;   /* plunger stuck: steps held back */
    int held_steps;
    double jolt_mmhg;       /* extra pressure released when the plunger slips */
    /* 1 s averaging for the log */
    double acc; int nacc;
} world_t;

static void start_jolt(world_t *w, double C_ul) {
    if (urand() < 0.8) {
        w->stick_until = w->t + (uint64_t)(uni(1.0, 20.0) * 1000);
        w->held_steps = 0;
        w->jolt_mmhg = uni(0.0, 25.0) * (urand() < 0.2 ? 2.0 : 1.0);
        (void)C_ul;
    }
}

static void step(world_t *w, double C_ul) {
    w->t += 10;
    sim_advance(&w->sim, 10);
    double dt = 0.01;
    w->offset += w->drift_per_s * dt;
    w->bump *= exp(-dt / (w->bump_tau > 0 ? w->bump_tau : 1));
    if (w->t % 100 == 0) {
        double m = sim_pressure(&w->sim, 0) + w->offset + w->bump;
        w->in[0].t_ms = w->t; w->in[0].mmhg = (float)m; w->in[0].valid = 1;
        w->in[1].t_ms = w->t; w->in[1].mmhg = sim_pressure(&w->sim, 1); w->in[1].valid = 1;
        w->acc += m; w->nacc++;
    }
    g_tick(&w->g, w->t, w->in, &w->out);
    int s0 = w->out.steps[0];
    if (w->stick_until) {
        if (w->t < w->stick_until) {
            w->held_steps += s0;
            s0 = 0;
        } else {
            s0 += w->held_steps + (int)(w->jolt_mmhg * C_ul / 1000.0 * w->spm);
            w->stick_until = 0; w->held_steps = 0;
        }
    }
    if (s0) sim_step_motor(&w->sim, 0, s0, w->spm);
    if (w->out.steps[1]) sim_step_motor(&w->sim, 1, w->out.steps[1], w->spm);
}

int main(int argc, char **argv) {
    if (argc < 4) { fprintf(stderr, "usage: gen_dataset first count prefix\n"); return 2; }
    int first = atoi(argv[1]), count = atoi(argv[2]);
    char path[512];
    snprintf(path, sizeof path, "%s_rows.csv", argv[3]);
    FILE *fr = fopen(path, "w");
    snprintf(path, sizeof path, "%s_episodes.csv", argv[3]);
    FILE *fe = fopen(path, "w");
    if (!fr || !fe) { perror("open"); return 1; }
    fprintf(fr, "ep,t,p,rate,state,expect,lmready,since,occ,alarms\n");
    fprintf(fe, "ep,compliance,resistance,noise,stiction,rate,syringe,occ_kind,occ_factor,occ_onset_s,n_pause,n_rate,n_height,n_bump,drift\n");
    static world_t w;
    for (int ep = first; ep < first + count; ep++) {
        rs = 0x9E3779B9u ^ (uint32_t)(ep * 2654435761u);
        for (int k = 0; k < 5; k++) urand();
        memset(&w, 0, sizeof w);
        double C = logu(2.0, 20.0), R = logu(1.0, 15.0), noise = logu(0.15, 2.0), stic = uni(0.0, 1.0);
        double rate = logu(0.25, 30.0);
        int syr = urand() < 0.5 ? 10 : 20;
        /* keep the open-line pressure (R x rate) realistic: at most 80 mmHg */
        if (R * rate > 80.0) R = 80.0 / rate * uni(0.3, 1.0);
        sim_params_t p; memset(&p, 0, sizeof p);
        p.shared_line_ml = 1.0; p.seed = (uint32_t)ep * 7u + 3u;
        for (int i = 0; i < 2; i++) {
            p.ch[i].compliance_ul_per_mmhg = C; p.ch[i].resistance_mmhg_per_mlh = R;
            p.ch[i].noise_mmhg = noise; p.ch[i].stiction_mmhg = stic; p.ch[i].own_line_ml = 0.5;
        }
        sim_init(&w.sim, &p);
        const syringe_t *s[2] = {syringe_by_ml(syr), syringe_by_ml(syr)};
        double fill[2] = {syr, syr};
        line_geom_t geom = {{0.5, 0.5}, 1.0, {37.8, 37.8}};
        g_init(&w.g, s, fill, &geom);
        g_set_trial_mode(&w.g, 1);
        w.spm = steps_per_ml(s[0]);
        g_cmd_set_rate(&w.g, 0, rate, G_RATE_APPLY);
        g_cmd_start(&w.g, 0);
        /* prime + settle, not logged except the last 150 s */
        double settle = uni(60.0, 900.0);
        double pre = G_PRIME_S + settle;
        int seg = 1200; /* test segment, s */
        /* plan events in the segment */
        int occ = urand() < 0.55;
        int occ_kind = 0; double occ_factor = 0, onset = -1;
        if (occ) {
            occ_kind = urand() < 0.7 ? 1 : 2; /* 1 full, 2 partial */
            occ_factor = occ_kind == 2 ? logu(4.0, 30.0) : 0;
        }
        int n_pause = urand() < 0.5 ? 1 + (urand() < 0.3) : 0;
        int n_rate = urand() < 0.35 ? 1 : 0;
        int n_height = urand() < 0.3 ? 1 : 0;
        int n_bump = urand() < 0.3 ? 1 + (urand() < 0.3) : 0;
        double drift = urand() < 0.2 ? uni(-3.0, 3.0) / 600.0 : 0.0;
        double t_pause[2] = {-1, -1}, d_pause[2] = {0, 0}, t_rate = -1, new_rate = rate;
        double t_height = -1, h_off = 0, t_bump[2] = {-1, -1}, bump_amp[2] = {0, 0};
        for (int i = 0; i < n_pause; i++) { t_pause[i] = uni(20, seg - 300); d_pause[i] = uni(5, 60); }
        if (n_rate) { t_rate = uni(20, seg - 300); new_rate = rate * logu(0.4, 2.5); if (new_rate > 30) new_rate = 30; if (new_rate < 0.25) new_rate = 0.25; }
        if (n_height) { t_height = uni(20, seg - 200); h_off = (urand() < 0.5 ? -1 : 1) * uni(3, 15); }
        for (int i = 0; i < n_bump; i++) { t_bump[i] = uni(20, seg - 60); bump_amp[i] = uni(5, 40); }
        if (occ) {
            double r = urand();
            if (n_pause && r < 0.3) onset = t_pause[0] + d_pause[0] + uni(0, 20);    /* right after a resume */
            else if (n_rate && r < 0.45) onset = t_rate + uni(0, 30);                /* right after a rate change */
            else onset = uni(30, seg - 300);
        }
        start_jolt(&w, C);
        uint64_t since_ms = 0;
        int ticks_pre = (int)(pre * 100);
        int log_from = ticks_pre - 150 * 100;
        int occ_on = 0;
        int paused[2] = {0, 0};
        for (int k = 0; k < ticks_pre + seg * 100; k++) {
            double ts = (k - ticks_pre) / 100.0; /* seconds into the segment */
            int at = (k - ticks_pre); /* tick index into segment */
            if (at >= 0) {
                for (int i = 0; i < n_pause; i++) {
                    if (at == (int)(t_pause[i] * 100) && w.g.ch[0].state == CH_RUNNING) { g_cmd_pause(&w.g, 0); paused[i] = 1; }
                    if (paused[i] && at == (int)((t_pause[i] + d_pause[i]) * 100)) {
                        g_cmd_resume(&w.g, 0); paused[i] = 0; since_ms = w.t; start_jolt(&w, C);
                    }
                }
                if (n_rate && at == (int)(t_rate * 100) && w.g.ch[0].state == CH_RUNNING) {
                    if (g_cmd_set_rate(&w.g, 0, new_rate, G_RATE_APPLY) == 0) { since_ms = w.t; if (new_rate > rate) start_jolt(&w, C); }
                }
                if (n_height && at == (int)(t_height * 100)) w.offset += h_off;
                for (int i = 0; i < n_bump; i++)
                    if (at == (int)(t_bump[i] * 100)) { w.bump += bump_amp[i]; w.bump_tau = uni(0.5, 6.0); }
                if (at == 0) w.drift_per_s = drift;
                if (occ && !occ_on && ts >= onset) {
                    occ_on = 1;
                    if (occ_kind == 1) sim_set_occlusion(&w.sim, 0, 1);
                    else { w.sim.p.ch[0].resistance_mmhg_per_mlh = R * occ_factor; }
                }
            }
            if (k == 100) since_ms = w.t; /* start */
            step(&w, C);
            if (k >= log_from && w.t % 1000 == 0) {
                const g_channel_t *c = &w.g.ch[0];
                double pm = w.nacc ? w.acc / w.nacc : 0;
                int rd = lm_ready(&c->lm);
                double expect = rd ? c->lm.p_model : pm;
                double run_rate = (c->state == CH_RUNNING || c->state == CH_PRIMING) ? (c->state == CH_PRIMING ? G_PRIME_RATE_MLH : c->rate) : 0.0;
                fprintf(fr, "%d,%.0f,%.3f,%.4f,%d,%.3f,%d,%.0f,%d,%u\n", ep, ts, pm, run_rate, (int)c->state, expect, rd,
                        (w.t - (c->resid_quiet_until - G_RESID_QUIET_MS)) / 1000.0, occ_on, c->alarms);
            }
            if (w.t % 1000 == 0) { w.acc = 0; w.nacc = 0; }
            if (at > 0 && w.g.ch[0].state == CH_ALARM && (w.g.ch[0].alarms & AL_HARD_LIMIT)) break;
        }
        fprintf(fe, "%d,%.3f,%.3f,%.3f,%.3f,%.4f,%d,%d,%.2f,%.1f,%d,%d,%d,%d,%.5f\n", ep, C, R, noise, stic, rate, syr,
                occ_kind, occ_factor, onset, n_pause, n_rate, n_height, n_bump, drift);
        if ((ep - first) % 50 == 0) { fprintf(stderr, "ep %d\n", ep); fflush(fr); }
    }
    fclose(fr); fclose(fe);
    return 0;
}
