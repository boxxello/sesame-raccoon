// Checks the solder joints of Sesame (ESP32-S3-Zero): tells which holes touch GND, 3V3 or another hole, then looks for
// the screen. Only internal resistors and open drain outputs pulled to ground for 50 us: no pulses to the motors.
// Serial 115200, repeats every 3 s.
#include <Arduino.h>
#include <Wire.h>

const int PINS[] = {1, 2, 3, 4, 5, 6, 7, 8, 9, 10, 11, 12, 13};
const int N = sizeof(PINS) / sizeof(PINS[0]);
bool grounded[N], high[N];
int rounds = 0;

void setAll(int mode) {
  for (int pin : PINS) pinMode(pin, mode);
  delay(3);
}

void setup() {
  Serial.begin(115200);
  Serial.setTxTimeoutMs(50);
}

void loop() {
  rgbLedWrite(21, 0, 0, 20);
  Serial.printf("\n=== round %d ===\n", ++rounds);
  setAll(INPUT_PULLUP);
  for (int i = 0; i < N; i++) grounded[i] = !digitalRead(PINS[i]);
  setAll(INPUT_PULLDOWN);
  for (int i = 0; i < N; i++) high[i] = digitalRead(PINS[i]);
  for (int i = 0; i < N; i++)
    if (grounded[i] || high[i])
      Serial.printf("hole %d: touches %s\n", PINS[i], grounded[i] ? "GND" : "3V3 (or pulled up)");
  setAll(INPUT_PULLUP);
  int bridges = 0;
  for (int i = 0; i < N; i++) {
    if (grounded[i] || high[i]) continue;
    digitalWrite(PINS[i], LOW);
    pinMode(PINS[i], OUTPUT_OPEN_DRAIN);
    digitalWrite(PINS[i], LOW);
    delayMicroseconds(50);
    for (int j = i + 1; j < N; j++)
      if (!grounded[j] && !digitalRead(PINS[j])) {
        bridges++;
        Serial.printf("BRIDGE between %d and %d\n", PINS[i], PINS[j]);
      }
    pinMode(PINS[i], INPUT_PULLUP);
    delay(2);
  }
  Serial.printf("bridges found: %d\n", bridges);
  Serial.flush();
  if (!grounded[7] && !grounded[8]) {
    Wire.begin(8, 9);
    Wire.setTimeOut(20);
    int n = 0;
    for (int a = 1; a < 127; a++) {
      Wire.beginTransmission(a);
      if (!Wire.endTransmission()) {
        n++;
        Serial.printf("I2C 0x%02X%s\n", a, a == 0x3C ? " = SCREEN OK" : "");
      }
    }
    if (!n) Serial.println("no screen");
    Wire.end();
  } else {
    Serial.println("screen not searched: 8 or 9 is grounded");
  }
  rgbLedWrite(21, 0, 20, 0);
  delay(3000);
}
