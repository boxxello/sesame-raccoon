// Part of render_eyes: a minimal stand-in for the Arduino core, for use on a computer.
// Copyright (C) 2026 boxxello, https://github.com/boxxello/sesame-raccoon
// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once
#define PROGMEM
#define pgm_read_byte(address) (*(const uint8_t *)(address))
#define pgm_read_word(address) (*(const uint16_t *)(address))
#define pgm_read_dword(address) (*(const uint32_t *)(address))
