/* Independent safety supervisor rule, shared by the Arduino sketch and the host tests.
 * Motors may run only while the Pi requests it AND the guardian's heartbeat pin
 * toggled within the last SUP_TIMEOUT_MS. A stale heartbeat while motors are
 * requested is an alarm: the controller hung, so the Arduino stops the motors
 * and sounds the buzzer on its own. */
#ifndef EDDY_SUPERVISOR_LOGIC_H
#define EDDY_SUPERVISOR_LOGIC_H

#include <stdint.h>

#define SUP_TIMEOUT_MS 300u

typedef struct {
    uint8_t motors_enabled;
    uint8_t alarm;
} sup_out_t;

static inline sup_out_t sup_decide(uint32_t now_ms, uint32_t last_edge_ms, uint8_t enable_request) {
    sup_out_t o;
    uint8_t fresh = (uint32_t)(now_ms - last_edge_ms) <= SUP_TIMEOUT_MS; /* wrap-safe */
    o.motors_enabled = (uint8_t)(enable_request && fresh);
    o.alarm = (uint8_t)(enable_request && !fresh);
    return o;
}

#endif
