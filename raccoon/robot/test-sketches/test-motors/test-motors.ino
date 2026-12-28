// Sesame, ESP32-S3-Zero:
// 1) voltage on every motor hole with the internal resistors (a plugged motor shifts it compared with the empty holes);
// 2) commands on the serial port: 1-8 moves only that column (1 = B, hole 4), 9 = all in turn, 0 = still.
// Between 60 and 120 degrees, never two motors together, stops after 15 minutes.
#include <ESP32Servo.h>
#include "driver/gpio.h"

const int PINS[8] = {4, 5, 6, 7, 10, 11, 12, 13};
int pulledUp[8], pulledDown[8];  // mV on each hole
Servo servos[8];

int readAverage(int pin) {
  long total = 0;
  for (int i = 0; i < 32; i++) {
    total += analogReadMilliVolts(pin);
    delayMicroseconds(200);
  }
  return total / 32;
}

void setup() {
  Serial.begin(115200);
  Serial.setTxTimeoutMs(50);
  for (int i = 0; i < 8; i++) {
    gpio_num_t pin = (gpio_num_t)PINS[i];
    analogReadMilliVolts(PINS[i]);
    gpio_pulldown_dis(pin);
    gpio_pullup_en(pin);
    delay(20);
    pulledUp[i] = readAverage(PINS[i]);
    gpio_pullup_dis(pin);
    gpio_pulldown_en(pin);
    delay(20);
    pulledDown[i] = readAverage(PINS[i]);
    gpio_pulldown_dis(pin);
  }
  for (int t = 0; t < 4; t++) ESP32PWM::allocateTimer(t);
  for (int i = 0; i < 8; i++) {
    servos[i].setPeriodHertz(50);
    servos[i].attach(PINS[i], 500, 2500);
  }
}

int choice = 0;  // 1-8 = moves only that column, 0 = still, 9 = all in turn
unsigned long choiceMs = 0;

// true if a new command arrived
bool readCommand() {
  bool changed = false;
  while (Serial.available()) {
    int k = Serial.read();
    if (k >= '0' && k <= '9') {
      choice = k - '0';
      choiceMs = millis();
      changed = true;
    }
  }
  return changed;
}

// true if a new command cut the wait short
bool waitOrCommand(int ms) {
  unsigned long t = millis();
  while (millis() - t < (unsigned long)ms) {
    if (readCommand()) return true;
    delay(5);
  }
  return false;
}

bool swing(int i) {
  for (int angle : {60, 120}) {
    servos[i].write(angle);
    if (waitOrCommand(600)) {
      servos[i].write(90);
      return false;
    }
  }
  return true;
}

void loop() {
  static int lastChoice = -1;
  readCommand();
  if (choice != lastChoice) {
    for (int i = 0; i < 8; i++)
      Serial.printf("column %d hole %d: up %d mV, down %d mV\n", i + 1, PINS[i], pulledUp[i], pulledDown[i]);
    Serial.printf("choice %d\n", choice);
    lastChoice = choice;
  }
  if (choice && millis() - choiceMs > 900000UL) {
    choice = 0;
    Serial.println("15 minutes: still");
  }
  if (choice >= 1 && choice <= 8) {
    int i = choice - 1;
    if (swing(i) && choice == 0) servos[i].write(90);
  } else if (choice == 9) {
    for (int i = 0; i < 8 && choice == 9; i++) {
      swing(i) && swing(i);
      servos[i].write(90);
      if (waitOrCommand(400)) break;
    }
    waitOrCommand(2500);
  } else {
    delay(20);
  }
}
