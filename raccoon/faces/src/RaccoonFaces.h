// Copyright (c) 2026 boxxello, https://github.com/boxxello/sesame-raccoon
// SPDX-License-Identifier: MIT
#pragma once
#include <Arduino.h>
#include <Adafruit_GFX.h>
#include <Adafruit_SSD1306.h>
#include "FaceStep.h"
#include "raccoon.h"
#include "boxer.h"

// Plays the animated faces on a 128x64 SSD1306 display.
//
//   Adafruit_SSD1306 display(128, 64, &Wire, -1);
//   RaccoonFaces face(display);
//
//   setup():  display.begin(...);  face.play(RaccoonFaces::RACCOON);
//   loop():   face.update();
//
// It never waits and never allocates memory. Everything that draws needs
// display.begin() to have been called before. Include this file from one
// source file only, or the drawings end up in flash more than once.
class RaccoonFaces {
 public:
  enum Scene : uint8_t { RACCOON, BOXER };

  explicit RaccoonFaces(Adafruit_SSD1306 &d) : display(d) { select(RACCOON); }

  // Starts a scene from its first step and draws it. The scene then repeats
  // for as long as update() is called.
  void play(Scene scene) {
    select(scene);
    update();
  }

  // Call this in loop(), as often as you like: it draws the next step when the
  // current one has been on for its time. Returns true if it drew something.
  bool update() {
    if (!advance()) return false;
    draw();
    return true;
  }

  // Shows one drawing and keeps it: update() does nothing until play().
  // The numbers are in the comments of raccoon.h and boxer.h, starting at 0.
  // A number that does not exist is ignored.
  void show(Scene scene, uint16_t drawing) {
    const uint16_t count = scene == BOXER ? sizeof(BOXER_FRAMES) / sizeof(BOXER_FRAMES[0])
                                          : sizeof(RACCOON_FRAMES) / sizeof(RACCOON_FRAMES[0]);
    if (drawing >= count) return;
    select(scene);
    playing = false;
    current = {drawing, 0, 0, 0};
    draw();
  }

  // Draws the current step again, for example after something else has used
  // the display.
  void draw() {
    display.clearDisplay();
    drawToBuffer();
    display.display();
  }

  // The next two are for sketches that draw their own things on top of the face.

  // Like update(), but only moves the scene on, without drawing.
  bool advance() {
    if (!playing) return false;
    const unsigned long now = millis();
    if (started) {
      if (now - stepStart < current.ms) return false;
      step = (step + 1) % steps;
    }
    started = true;
    stepStart = now;
    current = scene[step];
    return true;
  }

  // Adds the current step to the display buffer. It does not clear the buffer
  // first and does not send it to the display.
  void drawToBuffer() {
    display.drawBitmap(current.x, current.y, frames[current.f], 128, 64, SSD1306_WHITE);
  }

 private:
  void select(Scene s) {
    frames = s == BOXER ? BOXER_FRAMES : RACCOON_FRAMES;
    scene = s == BOXER ? BOXER_SCENE : RACCOON_SCENE;
    steps = s == BOXER ? BOXER_STEPS : RACCOON_STEPS;
    step = 0;
    current = scene[0];
    playing = true;
    started = false;
  }

  Adafruit_SSD1306 &display;
  const uint8_t (*frames)[1024];
  const FaceStep *scene;
  int steps, step;
  FaceStep current;
  unsigned long stepStart = 0;  // when the current step was first drawn
  bool playing, started;
};
