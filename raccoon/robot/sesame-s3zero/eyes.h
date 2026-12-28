#pragma once
// Animated eyes (FluxGarage RoboEyes library, GPL-3): they look where the joystick goes. The raccoon stays the resting
// face.
#include <FluxGarage_RoboEyes.h>
RoboEyes<Adafruit_SSD1306> eyes(display);
const char *const EYE_NAMES[] = {"",        "happy", "love",     "surprised", "sad",   "angry", "sleepy",
                                 "curious", "wink",  "confused", "boxer",     "drive", "run",   "text"};
#include "boxer.h"
// Boxing raccoon in training: screen only, the motors do not move.
int boxerShown = -1, boxerStep = 0;
unsigned long eyesSince = 0, eyesStepMs = 0;

void drawHeart(int x, int y, int r) {
  display.fillCircle(x - r / 2, y - r / 4, r / 2 + 1, SSD1306_WHITE);
  display.fillCircle(x + r / 2, y - r / 4, r / 2 + 1, SSD1306_WHITE);
  display.fillTriangle(x - r, y - 1, x + r, y - 1, x, y + r + 2, SSD1306_WHITE);
}

void setEyes(uint8_t m) {
  if (eyeMode == m && m >= EYES_DRIVE) return;
  static bool started = false;
  if (!started) {
    eyes.begin(128, 64, 20);
    started = true;
  }
  raccoonOn = false;
  showingWifiInfo = false;
  eyeMode = m;
  currentFaceName = EYE_NAMES[m];
  eyesSince = eyesStepMs = millis();
  if (m == EYES_BOXER) {
    // The next update starts from the first drawing.
    boxerShown = -1;
    boxerStep = BOXER_STEPS - 1;
    eyesStepMs -= 5000;
    return;
  }
  // The laugh and the shake last 0.5 s: they must not end inside the next expression.
  eyes.laugh = eyes.confused = false;
  eyes.laughToggle = eyes.confusedToggle = true;
  eyes.setVFlicker(false);
  int w = 36, h = 36, b = 10, s = 14;
  if (m == EYES_SURPRISED) {
    w = 42;
    h = 50;
    b = 20;
  }
  if (m == EYES_SLEEPY) h = 16;
  if (m == EYES_RUN) h = 28;
  eyes.setWidth(w, w);
  eyes.setHeight(h, h);
  eyes.setBorderradius(b, b);
  eyes.setSpacebetween(s);
  eyes.setMood(m == EYES_HAPPY                     ? HAPPY
               : m == EYES_SAD || m == EYES_SLEEPY ? TIRED
               : m == EYES_ANGRY || m == EYES_RUN  ? ANGRY
                                                   : DEFAULT);
  eyes.setPosition(m == EYES_SAD ? S : DEFAULT);
  eyes.setIdleMode(m == EYES_CURIOUS, 1, 1);
  eyes.setCuriosity(m == EYES_CURIOUS || m == EYES_DRIVE);
  eyes.setSweat(m == EYES_RUN);
  eyes.setAutoblinker(m != EYES_RUN, m == EYES_SLEEPY ? 1 : 3, 2);
  eyes.setHFlicker(m == EYES_ANGRY, 1);
  eyes.setFramerate(m >= EYES_DRIVE ? 10 : 20);
  eyes.open();
  if (m == EYES_HAPPY) eyes.anim_laugh();
  if (m == EYES_CONFUSED) eyes.anim_confused();
}

bool setEyesByName(const char *n) {
  for (uint8_t i = 1; i <= EYES_BOXER; i++)
    if (!strcmp(n, EYE_NAMES[i])) {
      setEyes(i);
      return true;
    }
  return false;
}

void updateEyes() {
  if (!light || screenOff || showingWifiInfo || eyeMode == EYES_TEXT) return;
  unsigned long now = millis();
  if (eyeMode == EYES_BOXER) {
    if (boxerForced >= 0) {
      if (boxerForced != boxerShown) {
        boxerShown = boxerForced;
        display.clearDisplay();
        display.drawBitmap(0, 0, BOXER_FRAMES[boxerForced], 128, 64, SSD1306_WHITE);
        display.display();
      }
      return;
    }
    boxerShown = -1;
    if (now - eyesStepMs < BOXER_SCENE[boxerStep].ms) return;
    eyesStepMs = now;
    boxerStep = (boxerStep + 1) % BOXER_STEPS;
    const FaceStep &q = BOXER_SCENE[boxerStep];
    display.clearDisplay();
    display.drawBitmap(q.x, q.y, BOXER_FRAMES[q.f], 128, 64, SSD1306_WHITE);
    display.display();
    return;
  }
  if (eyeMode == EYES_LOVE) {
    if (now - eyesStepMs < 60) return;
    eyesStepMs = now;
    float t = (now - eyesSince) / 1000.0f, p = fabsf(sinf(t * 4.2f));
    display.clearDisplay();
    drawHeart(36, 30, 17 + p * 5);
    drawHeart(92, 30, 17 + p * 5);
    display.display();
    return;
  }
  // The robot's right is the left of whoever looks at it.
  if (eyeMode == EYES_DRIVE || eyeMode == EYES_RUN)
    eyes.setPosition(lookX > 0.3f ? W : lookX < -0.3f ? E : lookY < -0.3f ? S : DEFAULT);
  if (now - eyesStepMs > 2600) {
    eyesStepMs = now;
    if (eyeMode == EYES_WINK) eyes.blink(1, 0);
    if (eyeMode == EYES_HAPPY) eyes.anim_laugh();
    if (eyeMode == EYES_CONFUSED) eyes.anim_confused();
  }
  eyes.update();
}

void showText(const char *t, int size) {
  exitIdle();  // otherwise the idle face covers the text
  raccoonOn = false;
  showingWifiInfo = false;
  eyeMode = EYES_TEXT;
  currentFaceName = EYE_NAMES[EYES_TEXT];
  display.clearDisplay();
  display.setTextColor(SSD1306_WHITE);
  display.setTextSize(size);
  display.setCursor((128 - (int)strlen(t) * 6 * size) / 2, (64 - 8 * size) / 2);
  display.print(t);
  display.display();
}
