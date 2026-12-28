#pragma once
// Our dance moves: the angles of the 8 motors at time t (seconds), all with smooth curves. Only maths: the same
// functions run in the checks on the PC (../tools/test_dance.cpp, ../tools/test_wave.cpp).
//
// Motor order. Hips: 0 R1 front right, 1 R2 back right, 2 L1 front left, 3 L2 back left. Legs: 4 R4 back right, 5 R3
// front right, 6 L3 front left, 7 L4 back left.
#include <math.h>
const float BEAT_S = 0.56f;  // one beat, about 107 per minute
const float STANDING[8] = {135, 45, 45, 135, 0, 180, 0, 180};

inline float smooth(float x) {
  x = x < 0 ? 0 : x > 1 ? 1 : x;
  return x * x * x * (x * (x * 6 - 15) + 10);
}

// Goes 0 -> 1 -> 0 over the given length.
inline float fadeInOut(float b, float length, float edge) {
  return smooth(b / edge) * smooth((length - b) / edge);
}

// turn: all hips together, rotates the body. The other four are leg bends: 0 leg straight, 90 stretched out to the
// side.
inline void setPose(float a[8], float turn, float backRight, float frontRight, float frontLeft, float backLeft) {
  for (int i = 0; i < 4; i++) a[i] = STANDING[i] + turn;
  a[4] = backRight;
  a[5] = 180 - frontRight;
  a[6] = frontLeft;
  a[7] = 180 - backLeft;
}

// Fills a[8]; returns false when the dance is over.
inline bool danceStep(float t, float a[8]) {
  const float G = 2 * (float)M_PI;
  float b = t / BEAT_S;
  setPose(a, 0, 0, 0, 0, 0);
  if ((b -= 1) < 0) return true;  // stand still for one beat
  // Bouncy twist.
  if (b < 8) {
    float e = fadeInOut(b, 8, 1), p = e * 8 * (1 - cosf(G * b));
    setPose(a, e * 14 * sinf(G * b / 2), p, p, p, p);
    return true;
  }
  b -= 8;
  if (b < 8) {  // hip circle: the bend travels from one leg to the next
    float e = fadeInOut(b, 8, 1.5f), w = G * b / 2;
    auto p = [&](float f) { return e * 14 * (1 + sinf(w - f * G / 4)); };
    setPose(a, 0, p(1), p(0), p(3), p(2));
    return true;
  }
  b -= 8;
  if (b < 9) {  // wave with the front left paw: leg positions taken from runWavePose
    float e = fadeInOut(b, 9, 2), s = smooth(b - 2) * smooth(7 - b);
    a[4] += e * 80;
    a[3] -= e * 45;
    a[0] -= e * 35;
    a[6] += e * 140 + s * 28 * sinf(G * b);
    return true;
  }
  b -= 9;
  // Hip sway.
  if (b < 8) {
    float e = fadeInOut(b, 8, 1), s = sinf(G * b / 2);
    setPose(a, e * 9 * sinf(G * b / 4), e * 13 * (1 + s), e * 13 * (1 + s), e * 13 * (1 - s), e * 13 * (1 - s));
    return true;
  }
  b -= 8;
  // Tail wag.
  if (b < 3) {
    setPose(a, fadeInOut(b, 3, 1) * 7 * sinf(G * b * 2), 0, 0, 0, 0);
    return true;
  }
  b -= 3;
  // Bow forward.
  if (b < 5) {
    float e = fadeInOut(b, 5, 1.7f);
    setPose(a, 0, 0, e * 48, e * 48, 0);
    return true;
  }
  return false;
}

// Wave with the front RIGHT paw: sits on its back legs (positions from paw-control.h of the official project), moves
// the paw out to the side and swings its tip right and left.
//
// Knee R3: 180 on the ground, 90 to the side, 0 up. The paw is back on the ground before the rear rises.
inline bool waveHello(float t, float *a) {
  float sit = smooth(t / 0.8f) * smooth((6.0f - t) / 0.8f), up = smooth((t - 0.7f) / 1.0f) * smooth((5.3f - t) / 1.0f),
        swing = smooth((t - 1.6f) / 0.3f) * smooth((4.4f - t) / 0.3f);
  setPose(a, 0, sit * 78, 0, 0, sit * 78);
  a[1] += sit * 15;
  a[3] -= sit * 15;
  a[0] -= up * 35;
  a[5] -= up * 142 - swing * 24 * sinf((t - 1.6f) * 2 * (float)M_PI * 1.6f);
  return t < 6;
}

// Boxing: sitting on its back legs, two right jabs and two left ones (never two paws up together), then belly down and
// front paws to the sky.
//
// scene = drawing of boxer.h to show: 1-2 guard, 4 punch towards the viewer's left (the robot's right paw), 6 to the
// right, 12-13 victory.
inline float jab(float t, float t0) {
  return smooth((t - t0) / 0.2f) * smooth((t0 + 0.55f - t) / 0.25f);
}

inline bool boxing(float t, float *a, int *scene) {
  float right = smooth((t - 0.8f) / 0.6f) * smooth((3.3f - t) / 0.6f),
        left = smooth((t - 3.3f) / 0.6f) * smooth((5.8f - t) / 0.6f), jabRight = jab(t, 1.5f) + jab(t, 2.1f),
        jabLeft = jab(t, 4.0f) + jab(t, 4.6f);
  float down = smooth((t - 5.8f) / 1.0f) * smooth((10.6f - t) / 1.1f),
        v = smooth((t - 6.9f) / 0.6f) * smooth((9.5f - t) / 0.6f), sit = t < 8 ? smooth(t / 0.8f) : 0;
  float back = t < 8 ? sit * 78 + down * 12 : down * 90,
        up = down * 90 + v * (70 + 12 * sinf((t - 7.5f) * 2 * (float)M_PI * 1.5f)), spread = sit * 15 * (1 - down);
  setPose(a, 0, back, up + right * (140 - 45 * jabRight), up + left * (140 - 45 * jabLeft), back);
  a[1] += spread;
  a[3] -= spread;
  a[0] += right * (48 * jabRight - 15) - v * 25;
  a[2] -= left * (48 * jabLeft - 15) - v * 25;
  *scene = jabRight > 0.6f  ? 4
           : jabLeft > 0.6f ? 6
           : v > 0.5f       ? 12 + ((int)(t / 0.3f) & 1)
                            : 1 + ((int)(t / 0.25f) & 1);
  return t < 10.7f;
}
