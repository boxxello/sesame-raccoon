/*
 * render_eyes - runs the EyeMoods sketch on a computer and writes its frames.
 *
 * The sketch, the FluxGarage RoboEyes header and Adafruit_GFX.cpp are the real
 * files. Only the board is fake: the stub folder supplies a clock that this
 * program moves by hand, a repeatable random() and a 128x64 pixel buffer.
 *
 * Usage: render_eyes MOOD SECONDS SEED DISPLAY_MS > frames.bin
 *        render_eyes --list
 * Each frame is the time in ms (32 bit, little endian) and 1024 bytes of
 * pixels, row by row, leftmost pixel in the highest bit.
 *
 * FluxGarage RoboEyes: Copyright (C) 2024-2025 Dennis Hoelscher,
 * GPL-3.0-or-later, https://github.com/FluxGarage/RoboEyes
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

#include <cstdio>
#include <cstdlib>
#include <cstring>

#include "EyeMoods.ino"

unsigned long clockMs = 0;
unsigned long displayMs = 0;
uint32_t randomState = 1;
bool recording = false;
FakeSerial Serial;
TwoWire Wire;

unsigned long millis() { return clockMs; }
void delay(unsigned long ms) { clockMs += ms; }

// xorshift32: small, and gives the same numbers on every computer.
long random(long max) {
  if (max <= 0) return 0;
  randomState ^= randomState << 13;
  randomState ^= randomState >> 17;
  randomState ^= randomState << 5;
  return randomState % (uint32_t)max;
}

// On the board the program stands still while the frame travels over I2C.
void Adafruit_SSD1306::display() {
  clockMs += displayMs;
  if (!recording) return;
  uint8_t head[4] = {uint8_t(clockMs), uint8_t(clockMs >> 8), uint8_t(clockMs >> 16), uint8_t(clockMs >> 24)};
  fwrite(head, 1, sizeof head, stdout);
  fwrite(pixels, 1, sizeof pixels, stdout);
}

int main(int argc, char **argv) {
  if (argc == 2 && !strcmp(argv[1], "--list")) {
    for (const char *name : MOOD_NAMES) puts(name);
    return 0;
  }
  int chosen = -1;
  for (int i = 0; argc == 5 && i < MOOD_COUNT; i++)
    if (!strcmp(argv[1], MOOD_NAMES[i])) chosen = i;
  if (chosen < 0) {
    fprintf(stderr, "usage: render_eyes MOOD SECONDS SEED DISPLAY_MS\n       render_eyes --list\n");
    return 2;
  }
  unsigned long end = strtoul(argv[2], nullptr, 10) * 1000;
  randomState = strtoul(argv[3], nullptr, 10);
  if (!randomState) randomState = 1;  // xorshift never leaves zero
  displayMs = strtoul(argv[4], nullptr, 10);

  setup();
  recording = true;
  showMood(chosen);
  for (; clockMs < end; clockMs++) updateMood();
  return 0;
}
