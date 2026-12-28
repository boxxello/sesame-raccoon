// Part of render_eyes: a minimal stand-in for the Arduino core, for use on a computer.
// Copyright (C) 2026 boxxello, https://github.com/boxxello/sesame-raccoon
// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <cstdlib>
#include <cstring>
#include <string>

typedef uint8_t byte;
typedef bool boolean;
typedef std::string String;
class __FlashStringHelper;
#define F(text) (text)
#define radians(degrees) ((degrees) * M_PI / 180.0)

#include "Print.h"
#include "pgmspace.h"

struct FakeSerial : Print {
  void begin(unsigned long) {}
  size_t write(uint8_t) override { return 1; }
};
extern FakeSerial Serial;

unsigned long millis();
void delay(unsigned long ms);
long random(long max);
