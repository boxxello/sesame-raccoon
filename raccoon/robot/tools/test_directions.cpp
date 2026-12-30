// Where the robot goes according to the REAL walking formulas: steer() and walkStep() of the robot program. The paws
// on the ground push and the body moves accordingly (least squares).
// Run with ../tests/run.sh, which also compares the result with ../tests/directions.txt.
#include "../tests/robot.h"

// ---- the body: half width, half length and leg length in metres, estimated
struct Point {
  double x, y;
};

const double HALF_WIDTH = .035, HALF_LENGTH = .035, LEG = .055;

// Where the four paws are and how many degrees each leg is raised.
void findPaws(Point *paws, double *raised) {
  const int hip[4] = {R1, R2, L1, L2}, leg[4] = {R3, R4, L3, L4};
  for (int i = 0; i < 4; i++) {
    double angle = readAngle(hip[i]) * M_PI / 180;
    bool right = i < 2, front = i % 2 == 0;
    paws[i].x = right ? HALF_WIDTH + LEG * sin(angle) : -HALF_WIDTH - LEG * sin(angle);
    paws[i].y = (front ? HALF_LENGTH : -HALF_LENGTH) + (right ? -cos(angle) : cos(angle)) * LEG;
    raised[i] = (leg[i] == R3 || leg[i] == L4) ? 180 - readAngle(leg[i]) : readAngle(leg[i]);
  }
}

int main() {
  struct {
    const char *name;
    float x, y, across = 0;
  } sticks[] = {
      {"forward", 0, 1},
      {"forward-right", .7, .7},
      {"right", 1, 0},
      {"back-right", .7, -.7},
      {"back", 0, -1},
      {"back-left", -.7, -.7},
      {"left", -1, 0},
      {"forward-left", -.7, .7},
      {"almost right, slightly back", .95, -.15},
      {"right, further back", .94, -.33},
      {"back, finger 10 degrees off", .17, -.98},
      {"forward, finger 10 degrees off", .17, .98},
      {"forward, finger 20 degrees off", .34, .94},
      {"sideways to the right", 0, 0, 1},
      {"sideways to the left", 0, 0, -1},
      {"sideways and ahead", 0, .5, .5},
  };

  const int STEPS = 400, CYCLES = 3;         // points per walking cycle, cycles
  const double resting[4] = {9, 14, 10, 4};  // degrees of each leg when its paw is on the ground

  for (auto &stick : sticks) {
    float x = stick.x, y = stick.y;
    steer(x, y);
    float left = constrain(y + x * .7f, -1.f, 1.f), right = constrain(y - x * .7f, -1.f, 1.f);
    double bodyX = 0, bodyY = 0, turned = 0;
    Point before[4], now[4];
    double raised[4];
    float reverse = left + right < -0.05f ? 1 : 0;
    walkStep(0, left, right, reverse, 1, stick.across);
    findPaws(before, raised);

    for (int n = 1; n <= STEPS * CYCLES; n++) {
      walkStep(fmod(2 * PI * n / STEPS, 2 * PI), left, right, reverse, 1, stick.across);
      findPaws(now, raised);
      // the two least raised paws are on the ground
      int order[4] = {0, 1, 2, 3};
      std::sort(order, order + 4, [&](int i, int j) { return raised[i] - resting[i] < raised[j] - resting[j]; });

      // they do not slide: find the movement of the body (x, y, turn) that keeps them in place
      double M[3][4] = {{0}};
      for (int k = 0; k < 2; k++) {
        int i = order[k];
        double dx = -(now[i].x - before[i].x), dy = -(now[i].y - before[i].y), px = before[i].x, py = before[i].y;
        double rowX[4] = {1, 0, -py, dx}, rowY[4] = {0, 1, px, dy};
        for (auto row : {rowX, rowY})
          for (int g = 0; g < 3; g++)
            for (int h = 0; h < 4; h++) M[g][h] += row[g] * row[h];
      }
      // Gauss-Jordan
      for (int g = 0; g < 3; g++) {
        int pivot = g;
        for (int k = g; k < 3; k++)
          if (fabs(M[k][g]) > fabs(M[pivot][g])) pivot = k;
        for (int h = 0; h < 4; h++) std::swap(M[g][h], M[pivot][h]);
        for (int k = 0; k < 3; k++)
          if (k != g) {
            double f = M[k][g] / M[g][g];
            for (int h = 0; h < 4; h++) M[k][h] -= f * M[g][h];
          }
      }
      double vx = M[0][3] / M[0][0], vy = M[1][3] / M[1][1], turn = M[2][3] / M[2][2];
      bodyX += vx * cos(turned) - vy * sin(turned);
      bodyY += vx * sin(turned) + vy * cos(turned);
      turned += turn;
      std::copy(now, now + 4, before);
    }
    printf("%-32s left %+.2f right %+.2f | forward %+6.1f cm  to the right %+6.1f cm  turns %+7.1f degrees (%s)\n",
           stick.name, left, right, bodyY * 100, bodyX * 100, -turned * 180 / M_PI,
           turned < -.02  ? "right"
           : turned > .02 ? "left"
                          : "straight");
  }
}
