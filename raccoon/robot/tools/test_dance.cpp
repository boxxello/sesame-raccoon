// Limits, speed and continuity of the dance, without the robot. Needs only a C++ compiler:
// g++ -std=c++17 -O1 test_dance.cpp -o /tmp/test_dance && /tmp/test_dance
#include "../sesame-s3zero/dance.h"
#include <cstdio>
#include <algorithm>

int main() {
  const char *names[] = {"R1", "R2", "L1", "L2", "R4", "R3", "L3", "L4"};
  const float dt = .02f;
  float a[8], last[8], lowest[8], highest[8], speed[8] = {};
  float maxTotal = 0, maxTotalAt = 0, t = 0;
  bool first = true;
  std::fill(lowest, lowest + 8, 999.f);
  std::fill(highest, highest + 8, -999.f);

  while (danceStep(t, a)) {
    float total = 0;
    for (int i = 0; i < 8; i++) {
      lowest[i] = std::min(lowest[i], a[i]);
      highest[i] = std::max(highest[i], a[i]);
      if (!first) {
        float s = fabsf(a[i] - last[i]) / dt;
        speed[i] = std::max(speed[i], s);
        total += s;
      }
      last[i] = a[i];
    }
    if (total > maxTotal) {
      maxTotal = total;
      maxTotalAt = t;
    }
    first = false;
    t += dt;
  }

  // it must end standing
  bool ok = true;
  float endError = 0;
  for (int i = 0; i < 8; i++) endError = std::max(endError, fabsf(last[i] - STANDING[i]));
  for (int i = 0; i < 8; i++) {
    bool outside = lowest[i] < -.01 || highest[i] > 180.01;
    printf("%s %6.1f..%6.1f degrees, max %4.0f degrees/s%s\n", names[i], lowest[i], highest[i], speed[i],
           outside ? "  OUT OF RANGE" : "");
    if (outside) ok = false;
  }
  printf("length %.1f s, highest total speed %.0f degrees/s at %.1f s, end error %.2f degrees\n", t, maxTotal,
         maxTotalAt, endError);
  return !(ok && endError < 1);
}
