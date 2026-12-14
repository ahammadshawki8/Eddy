#include "guardian.h"

#include <errno.h>
#include <math.h>
#include <stdio.h>
#include <string.h>

const char *g_state_name(ch_state_t s) {
    switch (s) {
    case CH_IDLE: return "IDLE";
    case CH_PRIMING: return "PRIMING";
    case CH_RUNNING: return "RUNNING";
    case CH_PAUSED: return "PAUSED";
    case CH_ALARM: return "ALARM";
    case CH_EMPTY: return "EMPTY";
    }
    return "UNKNOWN";
}

static void push_event(guardian_t *g, g_event_kind_t kind, int ch, uint32_t bits,
                       const char *detail) {
    int idx = (g->ev_head + g->ev_count) % G_EVENTS;
    if (g->ev_count == G_EVENTS) g->ev_head = (g->ev_head + 1) % G_EVENTS;
    else g->ev_count++;
    g_event_t *e = &g->events[idx];
    e->t_ms = g->t_ms;
    e->kind = kind;
    e->ch = ch;
    e->bits = bits;
    snprintf(e->detail, sizeof e->detail, "%s", detail ? detail : "");
}

int g_pop_event(guardian_t *g, g_event_t *e) {
    if (!g->ev_count) return 0;
    *e = g->events[g->ev_head];
    g->ev_head = (g->ev_head + 1) % G_EVENTS;
    g->ev_count--;
    return 1;
}

static void channel_reset_detection(g_channel_t *c, uint64_t t_ms) {
    detect_params_t dp = detect_defaults();
    det_init(&c->det, &dp);
    /* the 2xSD baseline starts once pressure has settled after a start or rate change */
    det_rebaseline(&c->det, t_ms + G_SETTLE_MS);
    c->resid_quiet_until = t_ms + G_RESID_QUIET_MS;
    c->hist_n = c->hist_head = 0;
}

void g_init(guardian_t *g, const syringe_t *s[2], const double fill_ml[2], const line_geom_t *geom) {
    memset(g, 0, sizeof *g);
    g->geom = *geom;
    g->mains_ok = 1;
    for (int i = 0; i < EDDY_CHANNELS; i++) {
        g_channel_t *c = &g->ch[i];
        c->syringe = s[i];
        doser_init(&c->doser, s[i], fill_ml[i]);
        lm_init(&c->lm, 0.995);
        ml_init(&c->ml);
        channel_reset_detection(c, 0);
        c->state = CH_IDLE;
    }
}

static int busy(const g_channel_t *c) { return c->state == CH_ALARM || c->state == CH_EMPTY; }

static void enter_running(guardian_t *g, int i) {
    g_channel_t *c = &g->ch[i];
    c->has_run = 1;
    c->state = CH_RUNNING;
    /* A model still learning when the channel starts running (prime interrupted,
     * resume after restore) fits the settling transient and over-predicts; its
     * residual is trusted only once the pressure has settled. */
    c->lm_trusted = lm_ready(&c->lm);
    doser_set_rate(&c->doser, c->rate);
    doser_start(&c->doser);
    channel_reset_detection(c, g->t_ms);
}

int g_cmd_start(guardian_t *g, int i) {
    g_channel_t *c = &g->ch[i];
    if (busy(c) || (c->alarms & ~AL_POWER)) return -EBUSY;
    if (c->state == CH_RUNNING || c->state == CH_PRIMING) return 0;
    c->started_ms = g->t_ms;
    g->dirty = 1;
    /* Priming happens only before the line is connected: a fresh channel that has
     * delivered nothing yet. Never after a pause, an alarm or a power restore. */
    if (!lm_ready(&c->lm) && c->state == CH_IDLE && !c->has_run) {
        c->state = CH_PRIMING;
        c->has_run = 1;
        c->prime_left_s = G_PRIME_S;
        doser_set_rate(&c->doser, G_PRIME_RATE_MLH);
        doser_start(&c->doser);
    } else {
        enter_running(g, i);
    }
    push_event(g, EV_CMD, i, 0, "start");
    return 0;
}

int g_cmd_pause(guardian_t *g, int i) {
    g_channel_t *c = &g->ch[i];
    if (c->state == CH_RUNNING || c->state == CH_PRIMING) {
        doser_pause(&c->doser);
        c->state = CH_PAUSED;
        c->stage_left = 0;
        g->dirty = 1;
        push_event(g, EV_CMD, i, 0, "pause");
    }
    return 0;
}

int g_cmd_resume(guardian_t *g, int i) {
    g_channel_t *c = &g->ch[i];
    if (c->state == CH_EMPTY) return -EBUSY;
    if (c->state != CH_ALARM && c->state != CH_PAUSED) return 0;
    uint32_t latched = c->alarms & ~AL_POWER;
    if (latched) {
        push_event(g, EV_CLEAR, i, latched, "alarm acknowledged");
        c->alarms &= AL_POWER;
    }
    c->started_ms = g->t_ms;
    g->dirty = 1;
    enter_running(g, i); /* never primes: the line may already be connected */
    push_event(g, EV_CMD, i, 0, "resume");
    return 0;
}

int g_cmd_stop_all(guardian_t *g) {
    for (int i = 0; i < EDDY_CHANNELS; i++) g_cmd_pause(g, i);
    return 0;
}

static void ig_compute(guardian_t *g, int i, double rate) {
    int other = 1 - i;
    double before[2], after[2];
    for (int k = 0; k < EDDY_CHANNELS; k++) {
        int flowing = g->ch[k].state == CH_RUNNING || g->ch[k].state == CH_PRIMING;
        before[k] = flowing ? g->ch[k].rate : 0.0;
        after[k] = before[k];
    }
    after[i] = rate;
    g->ig.valid = 1;
    g->ig.ch = i;
    g->ig.target = other;
    g->ig.from = before[i];
    g->ig.to = rate;
    ig_predict(&g->geom, before, after, other, G_IG_HORIZON_S, &g->ig.single);
    g->ig.staged_steps = ig_stage(&g->geom, before, after, other, G_IG_MAX_DEV_PCT, G_IG_MAX_STEPS,
                                  &g->ig.staged_interval_s, &g->ig.staged);
}

int g_cmd_set_rate(guardian_t *g, int i, double rate, int mode) {
    g_channel_t *c = &g->ch[i];
    if (!isfinite(rate) || rate < 0 || rate > G_MAX_RATE_MLH) return -EINVAL;
    if (busy(c) || c->state == CH_PAUSED) return -EBUSY;
    int other_flowing = g->ch[1 - i].state == CH_RUNNING || g->ch[1 - i].state == CH_PRIMING;
    int flowing = c->state == CH_RUNNING || c->state == CH_PRIMING;
    if (flowing && other_flowing) {
        ig_compute(g, i, rate);
        push_event(g, EV_IG, i, 0, mode == G_RATE_PREVIEW ? "preview" : "change");
    }
    if (mode == G_RATE_PREVIEW) return 0;
    if (mode == G_RATE_STAGED && flowing && other_flowing && g->ig.staged_steps > 1) {
        c->stage_left = g->ig.staged_steps;
        c->stage_delta = (rate - c->rate) / g->ig.staged_steps;
        c->stage_interval_s = g->ig.staged_interval_s;
        c->stage_target = rate;
        c->stage_next_ms = g->t_ms; /* first step now */
        return 0;
    }
    c->stage_left = 0;
    c->rate = rate;
    g->dirty = 1;
    if (c->state == CH_RUNNING) {
        doser_set_rate(&c->doser, rate);
        channel_reset_detection(c, g->t_ms);
    }
    return 0;
}

static void raise_alarm(guardian_t *g, int i, uint32_t bits, const char *why) {
    g_channel_t *c = &g->ch[i];
    uint32_t fresh = bits & ~c->alarms;
    if (!fresh) return;
    c->alarms |= fresh;
    if (g->trial_mode && !(fresh & (AL_HARD_LIMIT | AL_SENSOR_FAULT | AL_EMPTY))) {
        push_event(g, EV_ALARM, i, fresh, why); /* logged, dosing continues */
        return;
    }
    if (c->state == CH_RUNNING || c->state == CH_PRIMING) {
        doser_pause(&c->doser);
        if (fresh & (AL_HARD_LIMIT | G_DETECTOR_BITS))
            doser_backoff(&c->doser, BACKOFF_ML);
    }
    c->state = CH_ALARM;
    c->stage_left = 0;
    push_event(g, EV_ALARM, i, fresh, why);
}

static const char *alarm_name(uint32_t bits) {
    if (bits & AL_HARD_LIMIT) return "HARD_LIMIT";
    if (bits & AL_RESIDUAL) return "RESIDUAL";
    if (bits & AL_ML) return "ML";
    if (bits & AL_SD2) return "SD2";
    if (bits & AL_THRESHOLD) return "THRESHOLD";
    return "OCCLUSION";
}

/* Once a second: score the last 120 s with the trained model (features as in
 * tools/ml/train.py). Runs always, so the history spans pauses; alarms only while
 * running, after ML_K seconds in a row at or above ML_TAU. */
static void ml_tick(guardian_t *g, int i, double q) {
    g_channel_t *c = &g->ch[i];
    uint64_t sec = g->t_ms / 1000;
    if (sec == c->ml.sec) return;
    c->ml.sec = sec;
    if (!c->ml.nacc) return;
    double p = c->ml.acc / c->ml.nacc;
    c->ml.acc = 0;
    c->ml.nacc = 0;
    ml_push_second(&c->ml, p);
    double resid = lm_ready(&c->lm) ? p - c->lm.p_model : 0.0;
    uint64_t changed = c->resid_quiet_until > G_RESID_QUIET_MS ? c->resid_quiet_until - G_RESID_QUIET_MS : 0;
    double since = g->t_ms > changed ? (g->t_ms - changed) / 1000.0 : 0.0;
    double f[ML_NF];
    ml_features(&c->ml, q, resid, since, f);
    c->ml.prob = ml_prob(f);
    if (c->state != CH_RUNNING) { c->ml.above = 0; return; }
    c->ml.above = c->ml.prob >= ML_TAU ? c->ml.above + 1 : 0;
    if (c->ml.above >= ML_K && !g->ml_off) raise_alarm(g, i, AL_ML, "ML");
}

static void channel_tick(guardian_t *g, int i, const press_sample_t *in, g_out_t *out) {
    g_channel_t *c = &g->ch[i];
    int flowing = c->state == CH_RUNNING || c->state == CH_PRIMING;
    double q = flowing ? (c->state == CH_PRIMING ? G_PRIME_RATE_MLH : c->rate) : 0.0;

    if (in->valid && in->t_ms > c->last_sample_ms) {
        double dt_s = c->last_sample_ms ? (in->t_ms - c->last_sample_ms) / 1000.0 : 0.1;
        c->last_sample_ms = in->t_ms;
        c->last_p = in->mmhg;
        c->ml.acc += in->mmhg;
        c->ml.nacc++;
        /* learn only while flowing: an idle line carries no information, and fitting
         * pure sensor noise corrupts the model (false alarms after a long idle) */
        if (flowing) lm_update(&c->lm, in->mmhg, q, dt_s);
        c->hist[c->hist_head] = in->mmhg;
        c->hist_head = (c->hist_head + 1) % G_HIST;
        if (c->hist_n < G_HIST) c->hist_n++;
        if (flowing) {
            int use_r = c->state == CH_RUNNING && lm_ready(&c->lm) && (c->lm_trusted || c->det.base_done) &&
                        g->t_ms >= c->resid_quiet_until;
            double r = use_r ? lm_residual(&c->lm) : 0.0;
            uint32_t bits = det_update(&c->det, in->t_ms, in->mmhg, r);
            if (c->state == CH_PRIMING) bits &= AL_HARD_LIMIT;
            if (bits) raise_alarm(g, i, bits, alarm_name(bits));
        } else if (in->mmhg >= HARD_LIMIT_MMHG) {
            raise_alarm(g, i, AL_HARD_LIMIT, "HARD_LIMIT");
        }
    }

    ml_tick(g, i, q);

    flowing = c->state == CH_RUNNING || c->state == CH_PRIMING;
    if (flowing && c->last_sample_ms && g->t_ms > c->last_sample_ms + SENSOR_FAULT_MS)
        raise_alarm(g, i, AL_SENSOR_FAULT, "SENSOR_FAULT");
    if (flowing && !c->last_sample_ms && g->t_ms > c->started_ms + SENSOR_FAULT_MS)
        raise_alarm(g, i, AL_SENSOR_FAULT, "SENSOR_FAULT");

    if (c->state == CH_PRIMING) {
        c->prime_left_s -= G_TICK_MS / 1000.0;
        if (c->prime_left_s <= 0) {
            enter_running(g, i);
            push_event(g, EV_STATE, i, 0, "primed");
        }
    }

    if (c->state == CH_RUNNING && c->stage_left > 0 && g->t_ms >= c->stage_next_ms) {
        c->rate += c->stage_delta;
        c->stage_left--;
        if (c->stage_left == 0) c->rate = c->stage_target;
        doser_set_rate(&c->doser, c->rate);
        channel_reset_detection(c, g->t_ms);
        c->stage_next_ms = g->t_ms + (uint64_t)(c->stage_interval_s * 1000.0);
    }

    out->steps[i] = doser_tick(&c->doser, G_TICK_MS);

    if (doser_empty(&c->doser) && c->state != CH_EMPTY && c->state != CH_IDLE) {
        c->alarms |= AL_EMPTY;
        c->state = CH_EMPTY;
        push_event(g, EV_ALARM, i, AL_EMPTY, "EMPTY");
    }
    if (lm_ready(&c->lm)) g->geom.tau_s[i] = lm_tau_s(&c->lm);
}

static void co_occlusion_check(guardian_t *g) {
    g_channel_t *a = &g->ch[0], *b = &g->ch[1];
    if (a->state != CH_RUNNING || b->state != CH_RUNNING) return;
    if (a->hist_n < G_HIST || b->hist_n < G_HIST) return;
    /* only once both lines have settled after a start, resume or rate change: two ordinary
     * start-up rises must not look like one shared blockage */
    if (!a->det.base_done || !b->det.base_done) return;
    float pa[G_HIST], pb[G_HIST];
    for (int k = 0; k < G_HIST; k++) {
        pa[k] = a->hist[(a->hist_head + k) % G_HIST];
        pb[k] = b->hist[(b->hist_head + k) % G_HIST];
    }
    if (co_occlusion(pa, pb, G_HIST)) {
        raise_alarm(g, 0, AL_CO_OCCLUSION, "CO_OCCLUSION");
        raise_alarm(g, 1, AL_CO_OCCLUSION, "CO_OCCLUSION");
    }
}

void g_tick(guardian_t *g, uint64_t t_ms, const press_sample_t in[2], g_out_t *out) {
    uint32_t before[EDDY_CHANNELS];
    ch_state_t st_before[EDDY_CHANNELS];
    double rate_before[EDDY_CHANNELS];
    memset(out, 0, sizeof *out);
    for (int i = 0; i < EDDY_CHANNELS; i++) {
        st_before[i] = g->ch[i].state;
        rate_before[i] = g->ch[i].rate;
    }
    g->t_ms = t_ms;
    for (int i = 0; i < EDDY_CHANNELS; i++) before[i] = g->ch[i].alarms;
    for (int i = 0; i < EDDY_CHANNELS; i++) channel_tick(g, i, &in[i], out);
    co_occlusion_check(g);
    for (int i = 0; i < EDDY_CHANNELS; i++) {
        out->new_alarms[i] = g->ch[i].alarms & ~before[i];
        g_channel_t *c = &g->ch[i];
        if (c->state == CH_RUNNING || c->state == CH_PRIMING || doser_backoff_pending(&c->doser))
            out->motor_enable = 1;
    }
    out->state_changed = g->dirty;
    g->dirty = 0;
    for (int i = 0; i < EDDY_CHANNELS; i++) {
        if (g->ch[i].alarms != before[i] || g->ch[i].state != st_before[i] || g->ch[i].rate != rate_before[i])
            out->state_changed = 1;
    }
    g->heartbeat ^= 1;
    out->heartbeat_level = g->heartbeat;
    if (g->silence_until) {
        int any = 0, fresh = 0;
        for (int i = 0; i < EDDY_CHANNELS; i++) {
            uint32_t b = g->ch[i].alarms & ~(uint32_t)AL_POWER;
            any |= b != 0;
            fresh |= (b & ~g->silenced_bits[i]) != 0;
        }
        if (fresh || !any || t_ms >= g->silence_until) g->silence_until = 0; /* new alarm, all clear, or time up */
    }
    out->alarm_sound = g_alarm_sounding(g);
}

void g_silence(guardian_t *g, uint32_t ms) {
    g->silence_until = ms ? g->t_ms + ms : 0;
    for (int i = 0; i < EDDY_CHANNELS; i++) g->silenced_bits[i] = g->ch[i].alarms & ~(uint32_t)AL_POWER;
}

int g_alarm_sounding(const guardian_t *g) {
    for (int i = 0; i < EDDY_CHANNELS; i++) {
        uint32_t b = g->ch[i].alarms & ~(uint32_t)AL_POWER;
        if (b && !(g->silence_until && g->t_ms < g->silence_until && !(b & ~g->silenced_bits[i]))) return 1;
    }
    return 0;
}

uint32_t g_silence_left_ms(const guardian_t *g) {
    return g->silence_until > g->t_ms ? (uint32_t)(g->silence_until - g->t_ms) : 0;
}

double g_delivered_ml(const guardian_t *g, int ch) { return doser_delivered_ml(&g->ch[ch].doser); }

double g_remaining_ml(const guardian_t *g, int ch) { return doser_remaining_ml(&g->ch[ch].doser); }

void g_state(const guardian_t *g, eddy_state_t *out) {
    memset(out, 0, sizeof *out);
    for (int i = 0; i < EDDY_CHANNELS; i++) {
        const g_channel_t *c = &g->ch[i];
        out->state[i] = (uint8_t)c->state;
        out->rate[i] = c->rate;
        out->delivered_ml[i] = g_delivered_ml(g, i);
        out->remaining_ml[i] = g_remaining_ml(g, i);
        out->alarms[i] = c->alarms;
        out->syringe_ml[i] = (int)c->syringe->nominal_ml;
    }
}

void g_restore(guardian_t *g, const eddy_state_t *s) {
    for (int i = 0; i < EDDY_CHANNELS; i++) {
        g_channel_t *c = &g->ch[i];
        const syringe_t *syr = syringe_by_ml(s->syringe_ml[i]);
        if (syr) c->syringe = syr;
        double fill = s->delivered_ml[i] + s->remaining_ml[i];
        doser_init(&c->doser, c->syringe, fill);
        c->doser.position_steps = (int64_t)(s->delivered_ml[i] * c->doser.spm + 0.5);
        c->rate = s->rate[i];
        c->alarms = s->alarms[i] & ~AL_POWER; /* power state is re-read, not restored */
        ch_state_t st = (ch_state_t)s->state[i];
        c->has_run = s->delivered_ml[i] > 0 || st != CH_IDLE; /* restored lines are connected */
        if (st == CH_RUNNING || st == CH_PRIMING) st = CH_PAUSED;
        c->state = st;
        doser_pause(&c->doser);
        if (st == CH_IDLE) c->doser.mode = DOSER_IDLE;
    }
    push_event(g, EV_RESTORE, -1, 0, "state restored, channels paused");
    g->dirty = 1;
}

void g_power_event(guardian_t *g, int mains_ok) {
    if (mains_ok == g->mains_ok) return;
    g->mains_ok = mains_ok;
    for (int i = 0; i < EDDY_CHANNELS; i++) {
        if (mains_ok) g->ch[i].alarms &= ~AL_POWER;
        else g->ch[i].alarms |= AL_POWER;
    }
    push_event(g, EV_POWER, -1, AL_POWER, mains_ok ? "mains restored" : "on battery");
}

void g_set_trial_mode(guardian_t *g, int on) {
    g->trial_mode = on;
    if (on) return;
    /* leaving trial mode: any channel still running with latched detector alarms stops now */
    for (int i = 0; i < EDDY_CHANNELS; i++) {
        g_channel_t *c = &g->ch[i];
        uint32_t det = c->alarms & G_DETECTOR_BITS;
        if (det && (c->state == CH_RUNNING || c->state == CH_PRIMING)) {
            doser_pause(&c->doser);
            doser_backoff(&c->doser, BACKOFF_ML);
            c->state = CH_ALARM;
            c->stage_left = 0;
            push_event(g, EV_ALARM, i, det, "trial mode ended with alarms latched");
        }
    }
    g->dirty = 1;
}

/* Fit a new, full syringe: allowed when the channel is idle or empty. Keeps the learned
 * line model, so the next start runs at the set rate without priming. */
int g_cmd_new_syringe(guardian_t *g, int ch, int ml) {
    g_channel_t *c = &g->ch[ch];
    const syringe_t *s = syringe_by_ml(ml);
    if (!s) return -EINVAL;
    if (c->state != CH_IDLE && c->state != CH_EMPTY) return -EBUSY;
    c->syringe = s;
    doser_init(&c->doser, s, s->nominal_ml);
    c->alarms &= AL_POWER;
    c->state = CH_IDLE;
    push_event(g, EV_STATE, ch, 0, "new syringe fitted");
    g->dirty = 1;
    return 0;
}
