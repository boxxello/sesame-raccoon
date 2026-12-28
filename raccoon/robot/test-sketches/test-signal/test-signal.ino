// Sesame, ESP32-S3-Zero: measures from inside the pulse sent to each of the 8 motor holes, then moves them all together
// slowly (60-120 degrees) for 5 minutes.
// With ONLY ONE motor plugged in: it moves whatever column it is in. Expected pulse: 60 degrees 1167 us, 120 degrees
// 1833 us.
#include <ESP32Servo.h>
#include "driver/gpio.h"

const int PINS[8] = {4, 5, 6, 7, 10, 11, 12, 13};
Servo servos[8];

int measurePulse(int pin) {
  gpio_input_enable((gpio_num_t)pin);
  pulseIn(pin, HIGH, 60000);
  return pulseIn(pin, HIGH, 60000);
}

void setup() {
  Serial.begin(115200);
  Serial.setTxTimeoutMs(50);
  for (int t = 0; t < 4; t++) ESP32PWM::allocateTimer(t);
  for (int i = 0; i < 8; i++) {
    servos[i].setPeriodHertz(50);
    servos[i].attach(PINS[i], 500, 2500);
  }
}

void loop() {
  static int round = 0;
  round++;
  if (millis() > 300000) {
    for (auto &s : servos)
      if (s.attached()) s.detach();
    Serial.println("done: motors off");
    delay(2000);
    return;
  }
  int angle = round % 2 ? 60 : 120;
  for (auto &s : servos) s.write(angle);
  delay(1200);
  Serial.printf("degrees %d:", angle);
  for (int i = 0; i < 8; i++) Serial.printf(" hole%d=%dus", PINS[i], measurePulse(PINS[i]));
  Serial.println();
}
