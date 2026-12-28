// Checks the wave and the boxing on the PC: angles, speeds, paws on the ground at the start and at the end.
// g++ -std=c++17 -O1 test_wave.cpp -o /tmp/test_wave && /tmp/test_wave
#include <cstdio>
#include <cmath>
#include "../sesame-s3zero/dance.h"

int scene;
bool bad = false;

// The boxing. Wrong if both front paws are up while the rear is not down, or if they are up together before the end.
bool checkedBoxing(float t, float *a) {
  bool more = boxing(t, a, &scene);
  float right = 180 - a[5], left = a[6], back = a[4];
  // Up means clearly more than the rear legs: when all four bend together it is only sitting down or standing up.
  if (back < 70 && right > back + 15 && left > back + 15) {
    printf("t %.2f: two paws up without the belly on the ground\n", t);
    bad = true;
  }
  if (t < 6 && right > 15 && left > 15) {
    printf("t %.2f: two paws together\n", t);
    bad = true;
  }
  return more;
}

bool test(bool (*move)(float, float *)) {
  const char *names[] = {"R1", "R2", "L1", "L2", "R4", "R3", "L3", "L4"};
  float a[8], last[8], lowest[8], highest[8], speed[8] = {0};
  bool ok = true;
  for (int i = 0; i < 8; i++) {
    lowest[i] = 999;
    highest[i] = -999;
    last[i] = STANDING[i];
  }
  for (float t = 0;; t += 0.01f) {
    bool more = move(t, a);
    for (int i = 0; i < 8; i++) {
      lowest[i] = fmin(lowest[i], a[i]);
      highest[i] = fmax(highest[i], a[i]);
      speed[i] = fmax(speed[i], fabs(a[i] - last[i]) / 0.01f);
      last[i] = a[i];
    }
    if (!more) break;
  }
  for (int i = 0; i < 8; i++) {
    printf("%s %6.1f..%6.1f  max %4.0f degrees/s\n", names[i], lowest[i], highest[i], speed[i]);
    if (lowest[i] < 0 || highest[i] > 180 || speed[i] > 520) ok = false;
    if (fabs(last[i] - STANDING[i]) > 1) ok = false;
  }
  puts(ok && !bad ? "OK" : "ERROR");
  return ok;
}

int main() {
  bool a = test(waveHello), b = test(checkedBoxing);
  return !(a && b) || bad;
}
