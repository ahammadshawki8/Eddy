/* JSON-lines protocol between the controller (host simulator or the Pi bridge)
 * and the dashboard. One JSON object per line.
 *   out: {"t":"tel",...} every 250 ms, {"t":"evt",...} per event, {"t":"ig",...}
 *   in:  {"c":"start|pause|resume","ch":"A|B"}, {"c":"stop_all"},
 *        {"c":"set_rate","ch":"B","rate":3.0,"mode":"apply|preview|staged"},
 *        {"c":"syringe","ch":"A","ml":20}
 *        sim only: {"c":"occlude","ch":"A","on":true}, {"c":"speed","x":60},
 *        {"c":"power","mains":false}, {"c":"reboot"},
 *        {"c":"sensor","ch":"A","ok":false}
 *        measurement: {"c":"trial_mode","on":true}
 *        {"c":"silence","ms":120000} mutes the alarms present now; ms 0 sounds again
 *   tel carries "buzz":true|false and "silenced":ms left */
#ifndef EDDY_PROTO_H
#define EDDY_PROTO_H

#include <stddef.h>
#include <stdint.h>

#include "guardian.h"

typedef enum {
    CMD_START = 1,
    CMD_PAUSE,
    CMD_RESUME,
    CMD_STOP_ALL,
    CMD_SET_RATE,
    CMD_SYRINGE,
    CMD_OCCLUDE,
    CMD_SPEED,
    CMD_POWER,
    CMD_REBOOT,
    CMD_TRIAL,
    CMD_SENSOR,
    CMD_SILENCE
} cmd_type_t;

typedef struct {
    cmd_type_t type;
    int ch;       /* 0 = A, 1 = B, -1 when not applicable */
    double value; /* rate, ml or speed */
    int mode;     /* G_RATE_* */
    int flag;     /* on / mains */
} cmd_t;

int proto_parse_cmd(const char *line, cmd_t *out);
int proto_tel(const guardian_t *g, int sim, uint64_t t_ms, char *buf, size_t n);
int proto_event(const g_event_t *e, char *buf, size_t n);
int proto_ig(const guardian_t *g, uint64_t t_ms, char *buf, size_t n);
int proto_alarm_list(uint32_t bits, char *buf, size_t n);

#endif
