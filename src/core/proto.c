#include "proto.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

/* ---- minimal field extraction for flat JSON objects ---- */
static const char *find_key(const char *s, const char *key) {
    char pat[32];
    snprintf(pat, sizeof pat, "\"%s\"", key);
    const char *p = strstr(s, pat);
    if (!p) return NULL;
    p += strlen(pat);
    while (*p == ' ') p++;
    if (*p != ':') return NULL;
    p++;
    while (*p == ' ') p++;
    return p;
}

static int get_str(const char *s, const char *key, char *out, size_t n) {
    const char *p = find_key(s, key);
    if (!p || *p != '"') return -1;
    p++;
    size_t i = 0;
    while (*p && *p != '"' && i + 1 < n) out[i++] = *p++;
    if (*p != '"') return -1;
    out[i] = 0;
    return 0;
}

static int get_num(const char *s, const char *key, double *out) {
    const char *p = find_key(s, key);
    if (!p) return -1;
    char *end;
    double v = strtod(p, &end);
    if (end == p) return -1;
    *out = v;
    return 0;
}

static int get_bool(const char *s, const char *key, int *out) {
    const char *p = find_key(s, key);
    if (!p) return -1;
    if (strncmp(p, "true", 4) == 0) { *out = 1; return 0; }
    if (strncmp(p, "false", 5) == 0) { *out = 0; return 0; }
    return -1;
}

static int get_ch(const char *s, int *out) {
    char v[4];
    if (get_str(s, "ch", v, sizeof v)) return -1;
    if (strcmp(v, "A") == 0) *out = 0;
    else if (strcmp(v, "B") == 0) *out = 1;
    else return -1;
    return 0;
}

int proto_parse_cmd(const char *line, cmd_t *out) {
    size_t len = strlen(line);
    while (len && (line[len - 1] == '\n' || line[len - 1] == '\r' || line[len - 1] == ' ')) len--;
    if (len < 2 || line[0] != '{' || line[len - 1] != '}') return -1;
    char c[16];
    if (get_str(line, "c", c, sizeof c)) return -1;
    memset(out, 0, sizeof *out);
    out->ch = -1;
    if (!strcmp(c, "start") || !strcmp(c, "pause") || !strcmp(c, "resume")) {
        out->type = !strcmp(c, "start") ? CMD_START : !strcmp(c, "pause") ? CMD_PAUSE : CMD_RESUME;
        return get_ch(line, &out->ch);
    }
    if (!strcmp(c, "stop_all")) { out->type = CMD_STOP_ALL; return 0; }
    if (!strcmp(c, "reboot")) { out->type = CMD_REBOOT; return 0; }
    if (!strcmp(c, "set_rate")) {
        out->type = CMD_SET_RATE;
        if (get_ch(line, &out->ch) || get_num(line, "rate", &out->value) || out->value < 0) return -1;
        char m[16];
        out->mode = G_RATE_APPLY;
        if (!get_str(line, "mode", m, sizeof m)) {
            if (!strcmp(m, "preview")) out->mode = G_RATE_PREVIEW;
            else if (!strcmp(m, "staged")) out->mode = G_RATE_STAGED;
            else if (strcmp(m, "apply")) return -1;
        }
        return 0;
    }
    if (!strcmp(c, "syringe")) {
        out->type = CMD_SYRINGE;
        return (get_ch(line, &out->ch) || get_num(line, "ml", &out->value)) ? -1 : 0;
    }
    if (!strcmp(c, "occlude")) {
        out->type = CMD_OCCLUDE;
        return (get_ch(line, &out->ch) || get_bool(line, "on", &out->flag)) ? -1 : 0;
    }
    if (!strcmp(c, "speed")) {
        out->type = CMD_SPEED;
        return (get_num(line, "x", &out->value) || out->value <= 0) ? -1 : 0;
    }
    if (!strcmp(c, "sensor")) {
        out->type = CMD_SENSOR;
        return (get_ch(line, &out->ch) || get_bool(line, "ok", &out->flag)) ? -1 : 0;
    }
    if (!strcmp(c, "trial_mode")) {
        out->type = CMD_TRIAL;
        return get_bool(line, "on", &out->flag) ? -1 : 0;
    }
    if (!strcmp(c, "silence")) {
        out->type = CMD_SILENCE;
        return (get_num(line, "ms", &out->value) || out->value < 0 || out->value > 600000) ? -1 : 0;
    }
    if (!strcmp(c, "power")) {
        out->type = CMD_POWER;
        return get_bool(line, "mains", &out->flag) ? -1 : 0;
    }
    return -1;
}

int proto_alarm_list(uint32_t bits, char *buf, size_t n) {
    static const struct { uint32_t bit; const char *name; } names[] = {
        {AL_HARD_LIMIT, "HARD_LIMIT"}, {AL_THRESHOLD, "THRESHOLD"}, {AL_SD2, "SD2"},
        {AL_RESIDUAL, "RESIDUAL"},     {AL_CO_OCCLUSION, "CO_OCCLUSION"},
        {AL_SENSOR_FAULT, "SENSOR_FAULT"}, {AL_EMPTY, "EMPTY"}, {AL_HEARTBEAT, "HEARTBEAT"},
        {AL_POWER, "POWER"},           {AL_ML, "ML"},
    };
    size_t used = 0;
    int first = 1;
    used += snprintf(buf + used, n - used, "[");
    for (size_t i = 0; i < sizeof names / sizeof names[0] && used < n; i++) {
        if (!(bits & names[i].bit)) continue;
        used += snprintf(buf + used, n - used, "%s\"%s\"", first ? "" : ",", names[i].name);
        first = 0;
    }
    if (used < n) used += snprintf(buf + used, n - used, "]");
    return (int)used;
}

int proto_tel(const guardian_t *g, int sim, uint64_t t_ms, char *buf, size_t n) {
    size_t used = 0;
    used += snprintf(buf + used, n - used, "{\"t\":\"tel\",\"ts\":%llu,\"sim\":%s,\"ch\":[",
                     (unsigned long long)t_ms, sim ? "true" : "false");
    for (int i = 0; i < EDDY_CHANNELS && used < n; i++) {
        const g_channel_t *c = &g->ch[i];
        char al[160];
        proto_alarm_list(c->alarms, al, sizeof al);
        used += snprintf(buf + used, n - used,
                         "%s{\"id\":\"%c\",\"state\":\"%s\",\"rate\":%.3f,\"delivered\":%.4f,"
                         "\"remaining\":%.4f,\"p\":%.2f,\"alarms\":%s,\"syringe\":%d,"
                         "\"learned\":%s,\"compliance\":%.2f,\"expect\":%.2f,\"ml\":%.3f}",
                         i ? "," : "", 'A' + i, g_state_name(c->state), c->rate,
                         g_delivered_ml(g, i), g_remaining_ml(g, i), c->last_p, al,
                         (int)c->syringe->nominal_ml, lm_ready(&c->lm) ? "true" : "false",
                         lm_ready(&c->lm) ? lm_compliance_ul_per_mmhg(&c->lm) : 0.0,
                         lm_ready(&c->lm) ? c->lm.p_model : c->last_p, c->ml.prob);
    }
    if (used < n)
        used += snprintf(buf + used, n - used, "],\"power\":\"%s\",\"buzz\":%s,\"silenced\":%u,\"limit\":%.0f}", g->mains_ok ? "MAINS" : "BATTERY",
                         g_alarm_sounding(g) ? "true" : "false", (unsigned)g_silence_left_ms(g), detect_threshold());
    return used < n ? (int)used : -1;
}

static const char *kind_name(g_event_kind_t k) {
    switch (k) {
    case EV_ALARM: return "ALARM";
    case EV_CLEAR: return "CLEAR";
    case EV_CMD: return "CMD";
    case EV_RESTORE: return "RESTORE";
    case EV_POWER: return "POWER";
    case EV_IG: return "IG";
    case EV_STATE: return "STATE";
    }
    return "EVENT";
}

int proto_event(const g_event_t *e, char *buf, size_t n) {
    char al[160];
    proto_alarm_list(e->bits, al, sizeof al);
    char ch[8];
    if (e->ch >= 0) snprintf(ch, sizeof ch, "\"%c\"", 'A' + e->ch);
    else snprintf(ch, sizeof ch, "null");
    return snprintf(buf, n, "{\"t\":\"evt\",\"ts\":%llu,\"kind\":\"%s\",\"ch\":%s,\"alarms\":%s,\"detail\":\"%s\"}",
                    (unsigned long long)e->t_ms, kind_name(e->kind), ch, al, e->detail);
}

int proto_ig(const guardian_t *g, uint64_t t_ms, char *buf, size_t n) {
    const g_ig_t *ig = &g->ig;
    if (!ig->valid) return 0;
    return snprintf(buf, n,
                    "{\"t\":\"ig\",\"ts\":%llu,\"ch\":\"%c\",\"from\":%.3f,\"to\":%.3f,\"target\":\"%c\","
                    "\"peak_dev_pct\":%.1f,\"t_peak_s\":%.0f,\"extra_ml\":%.4f,"
                    "\"staged\":{\"steps\":%d,\"interval_s\":%.0f,\"peak_dev_pct\":%.1f}}",
                    (unsigned long long)t_ms, 'A' + ig->ch, ig->from, ig->to, 'A' + ig->target,
                    ig->single.peak_dev_pct, ig->single.t_peak_s, ig->single.extra_ml,
                    ig->staged_steps, ig->staged_interval_s, ig->staged.peak_dev_pct);
}
