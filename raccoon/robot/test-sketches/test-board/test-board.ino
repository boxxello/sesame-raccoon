// Bench test of Sesame with the Waveshare ESP32-S3-Zero and Miuzei MG90S servos.
// From firmware/debugging-firmware/sesame-motor-tester.ino of https://github.com/dorianborian/sesame-robot, Apache-2.0.
// Original author: Dorian Todd, with the contributors of the project.
// Changed: S3-Zero pins, 500-2500 us pulses, a screen test and the rest/stand poses.
// Serial monitor: 115200, newline at the end of each line.
#include <Arduino.h>
#include <Wire.h>
#include <ESP32Servo.h>

const char *NAMES[8] = {"R1", "R2", "L1", "L2", "R4", "R3", "L3", "L4"};
const int PINS[8] = {4, 5, 6, 7, 10, 11, 12, 13};
const int STAND[8] = {135, 45, 45, 135, 0, 180, 0, 180};  // from movement-sequences.h
const int SDA_PIN = 8, SCL_PIN = 9, LED_PIN = 21;
Servo servos[8];

void moveMotor(int i, int angle) {
  if (i < 0 || i > 7) {
    Serial.println("Motor from 0 to 7");
    return;
  }
  angle = constrain(angle, 0, 180);
  if (!servos[i].attached()) {
    servos[i].setPeriodHertz(50);
    servos[i].attach(PINS[i], 500, 2500);
  }
  servos[i].write(angle);
  Serial.printf("Motor %d (%s, GPIO %d) -> %d degrees\n", i, NAMES[i], PINS[i], angle);
}

// One at a time, for a lower current peak. Without angles: all at 90.
void setPose(const int *angles) {
  for (int i = 0; i < 8; i++) {
    moveMotor(i, angles ? angles[i] : 90);
    delay(200);
  }
}

void testMotor(int i) {
  const int angles[] = {90, 45, 90, 135, 90, 10, 170, 90};
  for (int angle : angles) {
    moveMotor(i, angle);
    delay(700);
  }
}

void findScreen() {
  int n = 0;
  for (int a = 1; a < 127; a++) {
    Wire.beginTransmission(a);
    if (Wire.endTransmission() == 0) {
      n++;
      Serial.printf("Found I2C 0x%02X%s\n", a, a == 0x3C ? " = screen OK" : "");
    }
  }
  if (!n) Serial.println("No screen: check SDA (8), SCL (9), 3V3 and GND");
}

void help() {
  Serial.println(
      "\n--- Sesame S3-Zero test ---\n"
      "3,90      motor 3 to 90 degrees\n"
      "test,3    test round of motor 3 (servo horn free!)\n"
      "rest      all to 90, one at a time\n"
      "stand     standing pose, one at a time\n"
      "i2c       looks for the screen\n"
      "stop      motors off");
}

void setup() {
  Serial.begin(115200);
  Serial.setTimeout(200);
  Wire.begin(SDA_PIN, SCL_PIN);
  for (int t = 0; t < 4; t++) ESP32PWM::allocateTimer(t);
}

void loop() {
  static uint32_t lastBlink = 0;
  static bool lit = false;
  if (millis() - lastBlink > 800) {
    lastBlink = millis();
    lit = !lit;
    rgbLedWrite(LED_PIN, 0, lit ? 20 : 0, 0);
  }
  if (!Serial.available()) return;
  String s = Serial.readStringUntil('\n');
  s.trim();
  s.toLowerCase();
  int comma = s.indexOf(',');
  if (s == "rest")
    setPose(nullptr);
  else if (s == "stand")
    setPose(STAND);
  else if (s == "i2c")
    findScreen();
  else if (s == "stop") {
    for (auto &m : servos)
      if (m.attached()) m.detach();
    Serial.println("Motors off");
  } else if (comma > 0 && s.startsWith("test") && isDigit(s[comma + 1]))
    testMotor(s.substring(comma + 1).toInt());
  else if (comma > 0 && isDigit(s[0]) && isDigit(s[comma + 1]))
    moveMotor(s.substring(0, comma).toInt(), s.substring(comma + 1).toInt());
  else
    help();
}
