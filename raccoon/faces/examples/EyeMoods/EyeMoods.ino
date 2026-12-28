/*
 * EyeMoods - nine animated eye moods for a 128x64 SSD1306 OLED.
 *
 * Shows happy, love, surprised, sad, angry, sleepy, curious, wink and
 * confused, one after the other. Only the display is used: no motors, no Wi-Fi.
 *
 * Eight of the moods are drawn by the FluxGarage RoboEyes library,
 * Copyright (C) 2024-2025 Dennis Hoelscher, GPL-3.0-or-later,
 * https://github.com/FluxGarage/RoboEyes
 * This sketch only chooses its settings and starts its animations.
 * The beating hearts of "love" are drawn here, without the library.
 *
 * Because it links RoboEyes, this example is GPL-3.0-or-later too
 * (full text in the LICENSE file next to this sketch).
 *
 * Libraries to install: Adafruit SSD1306, Adafruit GFX, FluxGarage RoboEyes.
 *
 * Copyright (C) 2026 boxxello, https://github.com/boxxello/sesame-raccoon
 * SPDX-License-Identifier: GPL-3.0-or-later
 *
 * This program is free software: you can redistribute it and/or modify
 * it under the terms of the GNU General Public License as published by
 * the Free Software Foundation, either version 3 of the License, or
 * (at your option) any later version.
 *
 * This program is distributed in the hope that it will be useful,
 * but WITHOUT ANY WARRANTY; without even the implied warranty of
 * MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE. See the
 * GNU General Public License for more details.
 *
 * You should have received a copy of the GNU General Public License
 * along with this program. If not, see <https://www.gnu.org/licenses/>.
 */

#include <Wire.h>
#include <Adafruit_GFX.h>
#include <Adafruit_SSD1306.h>

// I2C pins of the display: change them to match your board.
const int PIN_SDA = 8;
const int PIN_SCL = 9;
const uint8_t OLED_ADDRESS = 0x3C;

const unsigned long MOOD_TIME = 6000;  // how long each mood stays on, in ms
const uint8_t EYES_FPS = 20;           // upper limit; sending a frame over I2C takes time too

Adafruit_SSD1306 display(128, 64, &Wire, -1);

#include <FluxGarage_RoboEyes.h>  // also defines HAPPY, ANGRY, TIRED, DEFAULT and S (south)
RoboEyes<Adafruit_SSD1306> eyes(display);

enum {
  MOOD_HAPPY, MOOD_LOVE, MOOD_SURPRISED, MOOD_SAD, MOOD_ANGRY,
  MOOD_SLEEPY, MOOD_CURIOUS, MOOD_WINK, MOOD_CONFUSED, MOOD_COUNT
};
const char *const MOOD_NAMES[MOOD_COUNT] = {
  "happy", "love", "surprised", "sad", "angry", "sleepy", "curious", "wink", "confused"
};

uint8_t mood = MOOD_HAPPY;
unsigned long moodStart = 0;   // when the mood began
unsigned long lastAction = 0;  // last laugh, wink, shake or heart frame

// Two circles and a triangle. r is half the width of the heart. The triangle
// starts one row above y, or some sizes get a notch where it meets the circles.
void drawHeart(int x, int y, int r) {
  display.fillCircle(x - r / 2, y - r / 4, r / 2 + 1, SSD1306_WHITE);
  display.fillCircle(x + r / 2, y - r / 4, r / 2 + 1, SSD1306_WHITE);
  display.fillTriangle(x - r, y - 1, x + r, y - 1, x, y + r + 2, SSD1306_WHITE);
}

// Starts a mood. Call it once, then keep calling updateMood().
void showMood(uint8_t m) {
  mood = m;
  moodStart = lastAction = millis();
  if (m == MOOD_LOVE) return;  // the hearts do not use RoboEyes

  // Stop a laugh or a shake that the previous mood may have left half done.
  eyes.laugh = eyes.confused = false;
  eyes.laughToggle = eyes.confusedToggle = true;
  eyes.setVFlicker(false);

  int width = 36, height = 36, radius = 10;
  if (m == MOOD_SURPRISED) { width = 42; height = 50; radius = 20; }
  if (m == MOOD_SLEEPY) height = 16;
  eyes.setWidth(width, width);
  eyes.setHeight(height, height);
  eyes.setBorderradius(radius, radius);
  eyes.setSpacebetween(14);

  switch (m) {
    case MOOD_HAPPY:  eyes.setMood(HAPPY); break;
    case MOOD_SAD:
    case MOOD_SLEEPY: eyes.setMood(TIRED); break;
    case MOOD_ANGRY:  eyes.setMood(ANGRY); break;
    default:          eyes.setMood(DEFAULT); break;
  }

  eyes.setPosition(DEFAULT);
  eyes.setIdleMode(m == MOOD_CURIOUS, 1, 1);  // look somewhere else every second
  eyes.setCuriosity(m == MOOD_CURIOUS);       // the outer eye grows when looking sideways
  eyes.setAutoblinker(true, m == MOOD_SLEEPY ? 1 : 3, 2);
  eyes.setHFlicker(m == MOOD_ANGRY, 1);       // trembling with rage
  eyes.open();
  if (m == MOOD_HAPPY) eyes.anim_laugh();
  if (m == MOOD_CONFUSED) eyes.anim_confused();
}

// Draws the next frame when it is due. Never waits, so call it as often as you like.
void updateMood() {
  unsigned long now = millis();

  if (mood == MOOD_LOVE) {
    if (now - lastAction < 60) return;
    lastAction = now;
    float beat = fabsf(sinf((now - moodStart) / 1000.0f * 4.2f));
    display.clearDisplay();
    drawHeart(36, 30, 17 + beat * 5);
    drawHeart(92, 30, 17 + beat * 5);
    display.display();
    return;
  }

  // The library works out the centre from the current eye width, which is still
  // changing just after a new mood: ask again so that the eyes end up centred.
  if (mood != MOOD_CURIOUS) eyes.setPosition(mood == MOOD_SAD ? S : DEFAULT);

  if (now - lastAction > 2600) {
    lastAction = now;
    if (mood == MOOD_HAPPY) eyes.anim_laugh();
    if (mood == MOOD_WINK) eyes.blink(true, false);  // only the eye on the left of the screen
    if (mood == MOOD_CONFUSED) eyes.anim_confused();
  }
  eyes.update();
}

void setup() {
  Serial.begin(115200);
  Wire.begin(PIN_SDA, PIN_SCL);
  if (!display.begin(SSD1306_SWITCHCAPVCC, OLED_ADDRESS)) {
    Serial.println("Not enough memory for the display");  // it cannot tell if one is connected
    while (true) delay(1000);
  }
  eyes.begin(128, 64, EYES_FPS);
}

void loop() {
  static uint8_t next = 0;
  static unsigned long lastChange = 0;
  static bool started = false;

  if (!started || millis() - lastChange >= MOOD_TIME) {
    started = true;
    lastChange = millis();
    Serial.println(MOOD_NAMES[next]);
    showMood(next);
    next = (next + 1) % MOOD_COUNT;
  }
  updateMood();
}
