#include "journal.h"

#include <string.h>

_Static_assert(sizeof(jrec_t) == 64, "journal record must be 64 bytes");

uint32_t crc32(const void *p, size_t n) {
    const uint8_t *b = (const uint8_t *)p;
    uint32_t c = 0xFFFFFFFFu;
    for (size_t i = 0; i < n; i++) {
        c ^= b[i];
        for (int k = 0; k < 8; k++) c = (c >> 1) ^ (0xEDB88320u & (0u - (c & 1u)));
    }
    return ~c;
}

void j_seal(jrec_t *r) { r->crc = crc32(r, offsetof(jrec_t, crc)); }

int j_valid(const jrec_t *r) {
    return (r->type == J_STATE || r->type == J_EVENT || r->type == J_SAMPLE) &&
           r->crc == crc32(r, offsetof(jrec_t, crc));
}

/* J_STATE payload layout (36 bytes used) */
typedef struct {
    uint32_t group;
    uint8_t ch, state, syringe_ml, pad;
    double rate, delivered, remaining;
    uint32_t alarms;
} state_payload_t;

_Static_assert(sizeof(state_payload_t) <= 44, "state payload too large");

size_t j_encode_state(const eddy_state_t *s, uint32_t seq, uint64_t t, jrec_t *out, size_t max) {
    if (max < EDDY_CHANNELS) return 0;
    for (int c = 0; c < EDDY_CHANNELS; c++) {
        state_payload_t sp;
        memset(&sp, 0, sizeof sp);
        sp.group = seq;
        sp.ch = (uint8_t)c;
        sp.state = s->state[c];
        sp.syringe_ml = (uint8_t)s->syringe_ml[c];
        sp.rate = s->rate[c];
        sp.delivered = s->delivered_ml[c];
        sp.remaining = s->remaining_ml[c];
        sp.alarms = s->alarms[c];
        jrec_t *r = &out[c];
        memset(r, 0, sizeof *r);
        r->seq = seq + (uint32_t)c;
        r->type = J_STATE;
        r->t_ms = t;
        memcpy(r->payload, &sp, sizeof sp);
        j_seal(r);
    }
    return EDDY_CHANNELS;
}

int j_recover(const jrec_t *recs, size_t n, eddy_state_t *out) {
    for (size_t i = n; i-- > 0;) {
        if (!j_valid(&recs[i]) || recs[i].type != J_STATE) continue;
        state_payload_t last;
        memcpy(&last, recs[i].payload, sizeof last);
        /* collect the group that ends here */
        int have[EDDY_CHANNELS] = {0};
        eddy_state_t s;
        memset(&s, 0, sizeof s);
        for (size_t j = i + 1; j-- > 0 && (i - j) < EDDY_CHANNELS;) {
            if (!j_valid(&recs[j]) || recs[j].type != J_STATE) break;
            state_payload_t sp;
            memcpy(&sp, recs[j].payload, sizeof sp);
            if (sp.group != last.group || sp.ch >= EDDY_CHANNELS) break;
            have[sp.ch] = 1;
            s.state[sp.ch] = sp.state;
            s.syringe_ml[sp.ch] = sp.syringe_ml;
            s.rate[sp.ch] = sp.rate;
            s.delivered_ml[sp.ch] = sp.delivered;
            s.remaining_ml[sp.ch] = sp.remaining;
            s.alarms[sp.ch] = sp.alarms;
        }
        int complete = 1;
        for (int c = 0; c < EDDY_CHANNELS; c++) complete &= have[c];
        if (!complete) continue;
        for (int c = 0; c < EDDY_CHANNELS; c++) {
            if (s.state[c] == CH_RUNNING || s.state[c] == CH_PRIMING) s.state[c] = CH_PAUSED;
        }
        *out = s;
        return 1;
    }
    return 0;
}

void j_encode_event(uint32_t seq, uint64_t t, uint32_t kind, int ch, const char *detail,
                    jrec_t *out) {
    memset(out, 0, sizeof *out);
    out->seq = seq;
    out->type = J_EVENT;
    out->t_ms = t;
    memcpy(out->payload, &kind, 4);
    out->payload[4] = (uint8_t)ch;
    if (detail) strncpy((char *)out->payload + 8, detail, 35);
    j_seal(out);
}
