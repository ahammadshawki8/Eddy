#include "doser.h"

#include <math.h>
#include <string.h>

void doser_init(doser_t *d, const syringe_t *s, double fill_ml) {
    memset(d, 0, sizeof *d);
    d->spm = steps_per_ml(s);
    d->capacity_steps = (int64_t)floor(fill_ml * d->spm);
    d->mode = DOSER_IDLE;
}

void doser_set_rate(doser_t *d, double ml_per_h) { d->rate_mlh = ml_per_h > 0 ? ml_per_h : 0; }

void doser_start(doser_t *d) {
    if (d->backoff_pending) d->after_backoff = DOSER_RUN;
    else d->mode = DOSER_RUN;
}

void doser_pause(doser_t *d) {
    d->mode = DOSER_PAUSE;
    d->after_backoff = DOSER_PAUSE;
}

void doser_backoff(doser_t *d, double ml) {
    int64_t steps = (int64_t)llround(ml * d->spm);
    if (steps > d->position_steps) steps = d->position_steps;
    d->backoff_pending += steps;
    d->after_backoff = d->mode;
    d->backoff_acc = 0;
}

int doser_backoff_pending(const doser_t *d) { return d->backoff_pending > 0; }

void doser_prime(doser_t *d, double ml_per_h) {
    d->prime_rate_mlh = ml_per_h;
    d->mode = DOSER_PRIME;
}

void doser_contact(doser_t *d) {
    if (d->mode == DOSER_PRIME) {
        d->mode = DOSER_RUN;
        d->acc = 0;
    }
}

int doser_tick(doser_t *d, uint32_t dt_ms) {
    if (d->backoff_pending > 0) {
        d->backoff_acc += DOSER_BACKOFF_ML_PER_H / 3600000.0 * dt_ms * d->spm;
        int64_t n = (int64_t)d->backoff_acc;
        if (n > d->backoff_pending) n = d->backoff_pending;
        d->backoff_acc -= (double)n;
        d->backoff_pending -= n;
        d->position_steps -= n;
        if (d->backoff_pending == 0) d->mode = d->after_backoff;
        return (int)-n;
    }
    double rate;
    if (d->mode == DOSER_RUN) rate = d->rate_mlh;
    else if (d->mode == DOSER_PRIME) rate = d->prime_rate_mlh;
    else return 0;
    d->acc += rate / 3600000.0 * dt_ms * d->spm;
    int64_t n = (int64_t)d->acc;
    int64_t left = d->capacity_steps - d->position_steps;
    if (n > left) n = left;
    d->acc -= (double)n;
    d->position_steps += n;
    if (d->position_steps >= d->capacity_steps) {
        d->mode = DOSER_IDLE;
        d->acc = 0;
    }
    return (int)n;
}

double doser_delivered_ml(const doser_t *d) { return d->position_steps / d->spm; }

double doser_remaining_ml(const doser_t *d) {
    return (d->capacity_steps - d->position_steps) / d->spm;
}

int doser_empty(const doser_t *d) { return d->position_steps >= d->capacity_steps; }
