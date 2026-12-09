/* Converts a flow rate into stepper microsteps, with prime (zero-slack start),
 * back-off after an occlusion, and a hard stop at the end of syringe travel. */
#ifndef EDDY_DOSER_H
#define EDDY_DOSER_H

#include <stdint.h>

#include "config.h"

typedef enum { DOSER_IDLE = 0, DOSER_RUN, DOSER_PAUSE, DOSER_PRIME } doser_mode_t;

#define DOSER_BACKOFF_ML_PER_H 30.0

typedef struct {
    double spm;              /* microsteps per mL */
    int64_t capacity_steps;  /* steps available from the initial fill */
    int64_t position_steps;  /* net plunger travel so far */
    double rate_mlh;
    double prime_rate_mlh;
    double acc;              /* fractional step accumulator */
    double backoff_acc;
    int64_t backoff_pending; /* steps still to retract */
    doser_mode_t mode;
    doser_mode_t after_backoff;
} doser_t;

void doser_init(doser_t *d, const syringe_t *s, double fill_ml);
void doser_set_rate(doser_t *d, double ml_per_h);
int doser_tick(doser_t *d, uint32_t dt_ms);
void doser_start(doser_t *d);
void doser_pause(doser_t *d);
void doser_backoff(doser_t *d, double ml);
int doser_backoff_pending(const doser_t *d);
void doser_prime(doser_t *d, double ml_per_h);
void doser_contact(doser_t *d);
double doser_delivered_ml(const doser_t *d);
double doser_remaining_ml(const doser_t *d);
int doser_empty(const doser_t *d);

#endif
