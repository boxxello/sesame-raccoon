#pragma once
// The real robot program, compiled for the PC. SKETCH can point to another version of it.
#include "fake_arduino.h"
#ifndef SKETCH
#define SKETCH "../sesame-s3zero/sesame-s3zero.ino"
#endif
#include SKETCH
