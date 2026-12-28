#pragma once
#include <math.h>

// Keeps the body flat when the floor is not: the knees of the higher side bend. Only mathematics here, so that the
// simulator can run the very same code. All in millimetres and radians.
//
// The sensor can be mounted in any direction: front is where the nose is, in the axes of the sensor, and findFront()
// learns it by lowering the nose, then the tail, and looking at which way the vertical moves.
struct Level {
  float front[3] = {0, 0, 0}, right[3] = {0, 0, 0};
  float frontSlope = 0, sideSlope = 0;  // the slope the legs are making up for: millimetres of leg per millimetre
  bool moving = false;
  float off = 0;  // how far it is from the wanted slope, as a sine

  const float PAW_FRONT = 47, PAW_SIDE = 57;  // paws from the centre of the body
  // Knee to paw: the paw stands on its outer edge, so the leg is longest with the knee 6 degrees open, not straight.
  const float LEG = 47.5f, LONGEST = 6;
  // How much shorter a leg gets. Never nothing: with the knee almost straight a hair of height is many degrees.
  const float LEAST = 1.6f, ROOM = 23.5f;  // the knee from 21 to 68 degrees

  bool known() const { return front[0] != 0 || front[1] != 0 || front[2] != 0; }

  void forget() { front[0] = front[1] = front[2] = 0; }

  void reset() {
    frontSlope = sideSlope = 0;
    moving = false;
  }

  // rest: the vertical when the body is flat. The part of front along it is taken away, right is square to both.
  bool setFront(const float *f, const float *rest) {
    float along = 0, n = 0, v[3];
    for (int i = 0; i < 3; i++) along += f[i] * rest[i];
    for (int i = 0; i < 3; i++) {
      v[i] = f[i] - along * rest[i];
      n += v[i] * v[i];
    }
    n = sqrtf(n);
    if (!(n > 0.06f)) return false;  // it hardly moved: the sensor or a motor does not work
    for (int i = 0; i < 3; i++) front[i] = v[i] / n;
    for (int i = 0; i < 3; i++) {
      int j = (i + 1) % 3, l = (i + 2) % 3;
      right[i] = front[j] * rest[l] - front[l] * rest[j];
    }
    return true;
  }

  // up: the vertical now, in the axes of the sensor. nose and side: how much higher the nose and the right side should
  // be, as sines (0 = flat). Gives the knee angles in degrees from the straight leg: front right, front left, rear
  // right, rear left.
  void step(const float *up, float nose, float side, float dt, float *knee) {
    const float GAIN = 4;  // per second
    float e = -nose, f = -side, s[4], low = 1e9f, high = -1e9f;
    for (int i = 0; i < 3; i++) {
      e += up[i] * front[i];
      f += up[i] * right[i];
    }
    // It starts beyond 1.2 degrees and stops below 0.4: in between the motors stay still instead of humming.
    off = sqrtf(e * e + f * f);
    if (off > 0.021f) moving = true;
    if (off < 0.007f) moving = false;
    if (moving) {
      frontSlope += GAIN * dt * e;
      sideSlope += GAIN * dt * f;
    }
    for (int i = 0; i < 4; i++) {
      s[i] = (i < 2 ? PAW_FRONT : -PAW_FRONT) * frontSlope + (i % 2 ? -PAW_SIDE : PAW_SIDE) * sideSlope;
      low = fminf(low, s[i]);
      high = fmaxf(high, s[i]);
    }
    // At the end of the room it keeps the direction and does not pile up what it cannot do.
    float k = high - low > ROOM ? ROOM / (high - low) : 1;
    frontSlope *= k;
    sideSlope *= k;
    for (int i = 0; i < 4; i++) knee[i] = LONGEST + acosf(1 - (LEAST + (s[i] - low) * k) / LEG) * 57.29578f;
  }
};
