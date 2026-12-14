/* Shared types for the Eddy control core. Portable C11, no OS headers.
 * Units: pressure mmHg, volume mL, rate mL/h, time ms unless a name says otherwise. */
#ifndef EDDY_TYPES_H
#define EDDY_TYPES_H

#include <stdint.h>

#define EDDY_CHANNELS 2

typedef enum {
    CH_IDLE = 0,
    CH_PRIMING,
    CH_RUNNING,
    CH_PAUSED,
    CH_ALARM,
    CH_EMPTY
} ch_state_t;

typedef enum {
    AL_NONE = 0,
    AL_HARD_LIMIT = 1,
    AL_THRESHOLD = 2,
    AL_SD2 = 4,
    AL_RESIDUAL = 8,
    AL_CO_OCCLUSION = 16,
    AL_SENSOR_FAULT = 32,
    AL_EMPTY = 64,
    AL_HEARTBEAT = 128,
    AL_POWER = 256,
    AL_ML = 512 /* trained blockage classifier (ml_detect.h) */
} alarm_bits_t;

typedef struct {
    uint64_t t_ms;
    float mmhg;
    uint8_t valid;
} press_sample_t;

#endif
