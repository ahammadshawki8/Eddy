/* Guardian: the single authority over both channels. Called at 100 Hz with the
 * newest pressure sample per channel; decides steps for each doser, raises and
 * latches alarms, runs the Interaction Guard, and toggles the heartbeat that the
 * independent Arduino supervisor watches.
 *
 * Start sequence: a channel whose line model is not yet learned first PRIMES
 * (G_PRIME_RATE_MLH for G_PRIME_S, done before the line is connected to the
 * patient), which takes up mechanical slack and gives the line model the
 * pressure transient it learns from. It then RUNS at its set rate. */
#ifndef EDDY_GUARDIAN_H
#define EDDY_GUARDIAN_H

#include <stdint.h>

#include "config.h"
#include "detect.h"
#include "doser.h"
#include "eddy_types.h"
#include "journal.h"
#include "line_model.h"
#include "ml_detect.h"
#include "transport.h"

#define G_TICK_MS 10
#define G_PRIME_S 180.0
#define G_PRIME_RATE_MLH 10.0
#define G_MAX_RATE_MLH 60.0
#define G_SETTLE_MS 300000ull /* about 8 line time constants */
/* After a start, resume or rate change the stepper's start-up jolt (syringe stiction,
 * lead-screw backlash) gives a pressure bump the line model does not predict: found on
 * the rig, RESIDUAL false alarms 5 to 35 s after each resume. The residual detector
 * ignores this window; the fixed and hard limits stay active throughout. */
#define G_RESID_QUIET_MS 40000ull
#define G_HIST 300 /* 30 s of samples for co-occlusion */
#define G_EVENTS 64
#define G_IG_MAX_DEV_PCT 10.0
#define G_IG_MAX_STEPS 16
#define G_IG_HORIZON_S (3.0 * 3600.0)

enum { G_RATE_APPLY = 0, G_RATE_PREVIEW = 1, G_RATE_STAGED = 2 };

typedef enum {
    EV_ALARM = 1,
    EV_CLEAR,
    EV_CMD,
    EV_RESTORE,
    EV_POWER,
    EV_IG,
    EV_STATE
} g_event_kind_t;

typedef struct {
    uint64_t t_ms;
    g_event_kind_t kind;
    int ch;
    uint32_t bits;
    char detail[48];
} g_event_t;

typedef struct {
    const syringe_t *syringe;
    doser_t doser;
    line_model_t lm;
    detector_t det;
    ch_state_t state;
    uint32_t alarms;
    double rate;           /* current set rate, mL/h */
    double prime_left_s;
    uint64_t last_sample_ms;
    uint64_t started_ms;
    float last_p;
    float hist[G_HIST];
    int hist_n, hist_head;
    /* staged change */
    int stage_left;
    double stage_delta;
    double stage_interval_s;
    double stage_target;   /* final rate of this channel's staged change */
    int has_run;           /* the line has delivered before: never prime it again */
    int lm_trusted;        /* model was learned before running: residual may alarm at once */
    uint64_t resid_quiet_until; /* residual detector ignored until then (G_RESID_QUIET_MS) */
    ml_t ml;                    /* ML detector: 120 s of 1 s pressure means */
    uint64_t stage_next_ms;
} g_channel_t;

typedef struct {
    int valid;
    int ch, target;
    double from, to;
    ig_effect_t single;
    ig_effect_t staged;
    int staged_steps;
    double staged_interval_s;
} g_ig_t;

typedef struct {
    g_channel_t ch[EDDY_CHANNELS];
    line_geom_t geom;
    g_ig_t ig;
    uint64_t t_ms;
    int heartbeat;
    int mains_ok;
    int dirty;      /* a command changed state: journal it on the next tick */
    int trial_mode; /* measurement only: log detector alarms, stop only on hard limit, sensor fault or empty */
    int ml_off;     /* ML detector disabled (guardian -noml); it still scores, for telemetry */
    /* One alarm sound for the Pi buzzer line and every screen. Silence mutes the
     * alarms present now for a while; a new alarm sounds at once and ends it. */
    uint64_t silence_until;
    uint32_t silenced_bits[EDDY_CHANNELS];
    g_event_t events[G_EVENTS];
    int ev_head, ev_count;
} guardian_t;

typedef struct {
    int steps[EDDY_CHANNELS];
    int motor_enable;
    int heartbeat_level;
    int alarm_sound; /* any alarm (not POWER) that is not silenced: drive the buzzer line */
    uint32_t new_alarms[EDDY_CHANNELS];
    int ig_pending;
    int state_changed; /* journal a state snapshot now (alarm, state or rate change) */
} g_out_t;

void g_init(guardian_t *g, const syringe_t *s[2], const double fill_ml[2], const line_geom_t *geom);
void g_tick(guardian_t *g, uint64_t t_ms, const press_sample_t in[2], g_out_t *out);
int g_cmd_start(guardian_t *g, int ch);
int g_cmd_pause(guardian_t *g, int ch);
int g_cmd_resume(guardian_t *g, int ch);
int g_cmd_stop_all(guardian_t *g);
int g_cmd_set_rate(guardian_t *g, int ch, double rate, int mode);
void g_state(const guardian_t *g, eddy_state_t *out);
void g_restore(guardian_t *g, const eddy_state_t *s);
void g_power_event(guardian_t *g, int mains_ok);
void g_set_trial_mode(guardian_t *g, int on);
/* Blockage detectors that stop a channel (and are acknowledged by resume). */
#define G_DETECTOR_BITS (AL_THRESHOLD | AL_SD2 | AL_RESIDUAL | AL_CO_OCCLUSION | AL_ML)
void g_silence(guardian_t *g, uint32_t ms); /* 0 = sound again now */
int g_alarm_sounding(const guardian_t *g);
uint32_t g_silence_left_ms(const guardian_t *g);
int g_cmd_new_syringe(guardian_t *g, int ch, int ml);
double g_delivered_ml(const guardian_t *g, int ch);
double g_remaining_ml(const guardian_t *g, int ch);
int g_pop_event(guardian_t *g, g_event_t *e);
const char *g_state_name(ch_state_t s);

#endif
