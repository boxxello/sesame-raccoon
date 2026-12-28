// Part of render_eyes: a minimal stand-in for the Arduino core, for use on a computer.
// Copyright (C) 2026 boxxello, https://github.com/boxxello/sesame-raccoon
// SPDX-License-Identifier: GPL-3.0-or-later
//
// A 128x64 one-bit display in memory. All shapes come from the real Adafruit_GFX;
// this class only stores pixels, and like the real driver it ignores lines
// with a width or height of zero or less.
#pragma once
#include <Adafruit_GFX.h>
#include <Wire.h>
#include <cstring>

#define SSD1306_BLACK 0
#define SSD1306_WHITE 1
#define SSD1306_INVERSE 2
#define SSD1306_SWITCHCAPVCC 0x02

class Adafruit_SSD1306 : public Adafruit_GFX {
public:
  uint8_t pixels[1024];  // row by row, leftmost pixel in the highest bit

  Adafruit_SSD1306(uint8_t w, uint8_t h, TwoWire *, int8_t) : Adafruit_GFX(w, h) { clearDisplay(); }
  bool begin(uint8_t, uint8_t) { return true; }
  void clearDisplay() { memset(pixels, 0, sizeof pixels); }
  void display();  // in render_eyes.cpp

  void drawPixel(int16_t x, int16_t y, uint16_t color) override {
    if (x < 0 || y < 0 || x >= 128 || y >= 64) return;
    uint8_t &cell = pixels[y * 16 + x / 8];
    uint8_t bit = 0x80 >> (x & 7);
    if (color == SSD1306_WHITE) cell |= bit;
    else if (color == SSD1306_BLACK) cell &= ~bit;
    else cell ^= bit;
  }
  void drawFastHLine(int16_t x, int16_t y, int16_t w, uint16_t color) override {
    for (int16_t i = 0; i < w; i++) drawPixel(x + i, y, color);
  }
  void drawFastVLine(int16_t x, int16_t y, int16_t h, uint16_t color) override {
    for (int16_t i = 0; i < h; i++) drawPixel(x, y + i, color);
  }
};
