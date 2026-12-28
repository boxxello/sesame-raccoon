/*
 * RaccoonDemo - shows the two animated scenes on a 128x64 SSD1306 OLED:
 * first the raccoon, then the raccoon in boxing training, over and over.
 *
 * Only the display is used: no motors, no Wi-Fi.
 * Libraries to install: Adafruit SSD1306 and Adafruit GFX Library.
 *
 * Copyright (c) 2026 boxxello, https://github.com/boxxello/sesame-raccoon
 * SPDX-License-Identifier: MIT
 */

#include <Wire.h>
#include <Adafruit_GFX.h>
#include <Adafruit_SSD1306.h>
#include <RaccoonFaces.h>

// I2C pins of the display. SDA and SCL are the usual pins of the board chosen
// in the Arduino IDE: 21 and 22 on "ESP32 Dev Module", 8 and 9 on "ESP32S3 Dev
// Module", 33 and 35 on "LOLIN S2 Mini". If your display is wired to other
// pins, write their numbers here, for example: const int PIN_SDA = 5;
#ifdef ARDUINO_WAVESHARE_ESP32_S3_ZERO
const int PIN_SDA = 8;  // this board has no usual I2C pins: these are the ones of our robot
const int PIN_SCL = 9;
#else
const int PIN_SDA = SDA;
const int PIN_SCL = SCL;
#endif

// Most of these displays answer at 0x3C, some at 0x3D.
const uint8_t OLED_ADDRESS = 0x3C;

// How long one full round of a scene lasts, in ms.
unsigned long sceneLength(const FaceStep *scene, int steps) {
  unsigned long total = 0;
  for (int i = 0; i < steps; i++) total += scene[i].ms;
  return total;
}

// How long each scene stays on: one full round.
const unsigned long RACCOON_TIME = sceneLength(RACCOON_SCENE, RACCOON_STEPS);
const unsigned long BOXER_TIME = sceneLength(BOXER_SCENE, BOXER_STEPS);

Adafruit_SSD1306 display(128, 64, &Wire, -1);
RaccoonFaces face(display);

bool boxing = false;
unsigned long sceneStart = 0;

void setup() {
  Serial.begin(115200);
  Wire.begin(PIN_SDA, PIN_SCL);
  if (!display.begin(SSD1306_SWITCHCAPVCC, OLED_ADDRESS)) {
    Serial.println("Not enough memory for the display");  // it cannot tell if one is connected
    while (true) delay(1000);
  }
  sceneStart = millis();
  face.play(RaccoonFaces::RACCOON);

  // To show one single drawing instead, use for example:
  //   face.show(RaccoonFaces::RACCOON, 8);  // 8 is the wink
  // and leave loop() empty. The numbers are in src/raccoon.h and src/boxer.h.
}

void loop() {
  if (millis() - sceneStart >= (boxing ? BOXER_TIME : RACCOON_TIME)) {
    boxing = !boxing;
    sceneStart = millis();  // before play(), which takes a while to send the first drawing
    face.play(boxing ? RaccoonFaces::BOXER : RaccoonFaces::RACCOON);
  }
  face.update();  // never waits: your own code can go here too
}
