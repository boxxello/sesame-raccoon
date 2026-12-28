// Part of render_eyes: a minimal stand-in for the Arduino core, for use on a computer.
// Copyright (C) 2026 boxxello, https://github.com/boxxello/sesame-raccoon
// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once
#include <cstddef>
#include <cstdint>

class Print {
public:
  virtual ~Print() {}
  virtual size_t write(uint8_t c) = 0;
  size_t print(const char *text) {
    size_t n = 0;
    while (*text) n += write((uint8_t)*text++);
    return n;
  }
  size_t println(const char *text) { return print(text) + write('\n'); }
};
