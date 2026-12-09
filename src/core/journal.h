/* Black-box journal (C5/C8): fixed 64-byte records with CRC32.
 * A full state snapshot is one J_STATE record per channel sharing a group id
 * (the seq of the first record). Recovery takes the newest complete, valid group
 * and restores every RUNNING or PRIMING channel as PAUSED, keeping alarms latched. */
#ifndef EDDY_JOURNAL_H
#define EDDY_JOURNAL_H

#include <stddef.h>
#include <stdint.h>

#include "eddy_types.h"

enum { J_STATE = 1, J_EVENT = 2, J_SAMPLE = 3 };

typedef struct {
    uint32_t seq;
    uint32_t type;
    uint64_t t_ms;
    uint8_t payload[44];
    uint32_t crc;
} jrec_t;

typedef struct {
    uint8_t state[EDDY_CHANNELS];
    double rate[EDDY_CHANNELS];
    double delivered_ml[EDDY_CHANNELS];
    double remaining_ml[EDDY_CHANNELS];
    uint32_t alarms[EDDY_CHANNELS];
    int syringe_ml[EDDY_CHANNELS];
} eddy_state_t;

uint32_t crc32(const void *p, size_t n);
void j_seal(jrec_t *r);
int j_valid(const jrec_t *r);
size_t j_encode_state(const eddy_state_t *s, uint32_t seq, uint64_t t, jrec_t *out, size_t max);
int j_recover(const jrec_t *recs, size_t n, eddy_state_t *out);

/* Event record: kind code, channel, a short ASCII detail (up to 36 chars). */
void j_encode_event(uint32_t seq, uint64_t t, uint32_t kind, int ch, const char *detail,
                    jrec_t *out);

#endif
