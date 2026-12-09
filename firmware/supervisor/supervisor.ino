// Eddy independent safety supervisor (Arduino Uno).
// Wiring:
//   D2  <- Pi GPIO 26 heartbeat (toggles every guardian tick)
//   D3  <- Pi GPIO 21 motor enable request
//   D8  -> both A4988 EN pins (active low). Add a 10 kOhm pull-up from EN to 5 V,
//          so the drivers stay disabled if this board is unplugged or resetting.
//   D9  -> buzzer
//   D13 -> on-board LED (lit while motors are allowed)
//   GND -> Pi GND and A4988 GND
// Fit 10 kOhm pull-down resistors from D2 and D3 to GND: if the Pi is off or unplugged,
// floating inputs must read LOW (no enable request, no heartbeat edges), never HIGH.
#include "supervisor_logic.h"

const uint8_t PIN_HEARTBEAT = 2;
const uint8_t PIN_ENABLE_REQ = 3;
const uint8_t PIN_EN_OUT = 8;
const uint8_t PIN_BUZZER = 9;
const uint8_t PIN_LED = 13;

volatile uint32_t lastEdgeMs = 0;

void onHeartbeat() { lastEdgeMs = millis(); }

void setup() {
  pinMode(PIN_HEARTBEAT, INPUT);   // external 10 kOhm pull-down required
  pinMode(PIN_ENABLE_REQ, INPUT);  // external 10 kOhm pull-down required
  pinMode(PIN_EN_OUT, OUTPUT);
  digitalWrite(PIN_EN_OUT, HIGH);  // drivers disabled
  pinMode(PIN_BUZZER, OUTPUT);
  pinMode(PIN_LED, OUTPUT);
  attachInterrupt(digitalPinToInterrupt(PIN_HEARTBEAT), onHeartbeat, CHANGE);
  Serial.begin(115200);
  Serial.println(F("eddy-supervisor ready"));
}

void loop() {
  noInterrupts();
  uint32_t last = lastEdgeMs;
  interrupts();
  uint32_t now = millis();
  sup_out_t o = sup_decide(now, last, digitalRead(PIN_ENABLE_REQ) == HIGH);

  digitalWrite(PIN_EN_OUT, o.motors_enabled ? LOW : HIGH);
  digitalWrite(PIN_LED, o.motors_enabled ? HIGH : LOW);

  static uint8_t wasAlarm = 0;
  if (o.alarm) {
    // 500 ms on / 500 ms off, 2 kHz
    if ((now / 500) % 2 == 0) tone(PIN_BUZZER, 2000); else noTone(PIN_BUZZER);
    if (!wasAlarm) Serial.println(F("ALARM heartbeat lost: motors disabled"));
  } else {
    noTone(PIN_BUZZER);
    if (wasAlarm) Serial.println(F("heartbeat back"));
  }
  wasAlarm = o.alarm;
}
