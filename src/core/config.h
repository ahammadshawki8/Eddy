/* Mechanics, syringe table, pin map and default parameters. */
#ifndef EDDY_CONFIG_H
#define EDDY_CONFIG_H

#include <stddef.h>

/* Mechanics: M8 threaded rod, NEMA17 at 1/16 microstepping. */
#define LEAD_MM_PER_REV 1.25
#define STEPS_PER_REV 200
#define MICROSTEPS 16

#define HARD_LIMIT_MMHG 300.0
#define SAMPLE_HZ 10
#define SENSOR_FAULT_MS 500
#define BACKOFF_ML 0.05

/* Raspberry Pi 4 pins, BCM numbering. */
#define PIN_POWER_FAIL 4
#define PIN_STEP_A 5
#define PIN_DIR_A 6
#define PIN_STEP_B 16
#define PIN_DIR_B 20
#define PIN_MOTOR_ENABLE_REQ 21
#define PIN_HEARTBEAT 26
#define PIN_HX_A_CLK 23
#define PIN_HX_A_DATA 24
#define PIN_HX_B_CLK 17
#define PIN_HX_B_DATA 27
/* Clamp A sits on the second L298N channel (IN3/IN4, Pi pins 32/33) and clamp B on
 * the first (IN1/IN2, pins 15/22): swapped from the wiring guide on the built rig. */
#define PIN_CLAMP_A_IN1 12
#define PIN_CLAMP_A_IN2 13
#define PIN_CLAMP_B_IN1 22
#define PIN_CLAMP_B_IN2 25
#define PIN_BUZZER 18
#define PIN_LED_RED 19
#define PIN_LED_YELLOW 7
#define PIN_LED_GREEN 8
#define PIN_BTN_RESUME 9
#define PIN_BTN_STOP 10

typedef struct {
    const char *name;
    double nominal_ml;
    double inner_d_mm;
    double compliance_ul_per_mmhg;
} syringe_t;

/* Returns the table entry for 10, 20 or 50 mL, else NULL. */
const syringe_t *syringe_by_ml(int ml);

/* Microsteps needed to move the plunger by one millilitre. */
double steps_per_ml(const syringe_t *s);

#endif
