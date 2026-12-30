// Bench test of the two resistors that let the robot read its battery, before they go into the robot.
// ESP32-S3-Zero, USB only. It does not touch the motors.
//
//   battery + ---[ 47k ]---+---[ 10k ]--- GND
//                          |
//                        pin 2
//
// NEVER the battery here: battery and USB cable are never connected together. The board itself gives what is needed.
// 1. The "battery +" end on 3V3: it must say RIGHT. With the resistors swapped, or without the 10k, the battery would put
//    7 or 8 V on the pin and break the board; 3.3 V breaks nothing.
// 2. Only then the same end on 5V. Measure between 5V and GND with a multimeter and type the volts, for example 4.93. The
//    answer is the message for the robot: the resistors are never exactly 47k and 10k.
const int PIN = 2;

int pinMillivolts() {
  uint32_t sum = 0;
  for (int i = 0; i < 64; i++) sum += analogReadMilliVolts(PIN);
  return sum / 64;
}

void setup() {
  Serial.begin(115200);
  Serial.setTxTimeoutMs(50);
  Serial.setTimeout(50);
  analogReadMilliVolts(PIN);  // a reading first: only then the range can be set
  analogSetAttenuation(ADC_11db);  // up to 3.1 V, to see also what is wrong. The robot uses ADC_6db
}

void loop() {
  int mv = pinMillivolts();
  if (Serial.available()) {
    float measured = Serial.readStringUntil('\n').toFloat();
    float scale = measured * 1000 / max(mv, 1);
    if (measured < 4.5f || measured > 5.5f)
      Serial.println("type the volts between 5V and GND, from 4.5 to 5.5");
    else if (scale < 5 || scale > 6.5f)
      Serial.printf("these do not match: %.2f V and %d mV on the pin. Is it 47k and 10k?\n", measured, mv);
    else
      Serial.printf("message for the robot: b %.2f\n", scale);
  }
  bool on3V3 = mv >= 500 && mv < 680, on5V = mv >= 760 && mv < 1050;
  const char *what = mv < 30     ? "nothing arrives on pin 2"
                     : on3V3     ? "RIGHT, if it is on 3V3. Now move it to 5V"
                     : on5V      ? "RIGHT, if it is on 5V. Now type the volts you measure"
                     : mv > 1650 ? "WRONG: swapped, or the 10k is not connected"
                                 : "strange: check the two resistors";
  Serial.printf("%4d mV on the pin   %s\n", mv, what);
  bool good = on3V3 || on5V;
  rgbLedWrite(21, good ? 0 : 30, good ? 20 : 0, 0);  // green = right, red = not
  delay(700);
}
