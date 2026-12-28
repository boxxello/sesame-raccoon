// Copyright (c) 2026 boxxello, https://github.com/boxxello/sesame-raccoon
// SPDX-License-Identifier: MIT
#pragma once
#include <stdint.h>

// One step of an animated scene: show drawing number f, shifted by (x, y)
// pixels, for ms milliseconds, then move on to the next step.
struct FaceStep { uint16_t f; int8_t x, y; uint16_t ms; };
