// Part of render_eyes: a minimal stand-in for the Arduino core, for use on a computer.
// Copyright (C) 2026 boxxello, https://github.com/boxxello/sesame-raccoon
// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once
struct TwoWire {
  bool begin(int, int) { return true; }
};
extern TwoWire Wire;
