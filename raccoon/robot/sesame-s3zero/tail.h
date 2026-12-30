#pragma once
// The tail: a ninth servo on GPIO1 that puts the robot back on its feet after a fall. DRAFT: the move comes from
// the simulator, nothing here has ever run on the robot.
//
// Off from the factory. "u 1" = only when somebody asks ("p getup"), "u 2" = by itself too, "u 0" = off. Before it moves
// it says HANDS OFF for 3 seconds, and a robot that is being held or carried is left alone. All 8 LEDC channels belong
// to the legs: the tail uses the other PWM of the chip, MCPWM.
extern const int TAIL_PIN = 1;
// In the simulator + is towards the right side. The servo looks backwards and a longer pulse turns it anticlockwise, seen
// from its shaft (like the hips): that is towards the left.
const int TAIL_SIGN = -1;
const int TAIL_ZERO = 0;      // us: straight up is 1500 + this, the teeth of the shaft are 18 degrees apart
const int8_t TAIL_REST = 78;  // lying on one side: at 90 it would be 1.5 mm from the thigh behind
const int TAIL_TRIES = 3;
uint8_t tailMode = 0;
bool gettingUp = false;  // the only moment when a fallen robot can move its motors
int tailPulse = 0;       // microseconds, 0 = the motor is limp
float tailAngle = TAIL_REST;
uint8_t getUpTry = 0, getUpPose = 0;  // where the move is, for the tests: 1, 2, 3 and 1 to 4

ServoPwm tailServo;
bool tailBegin() { return tailServo.begin(TAIL_PIN); }
void tailSend() { tailServo.send(tailPulse); }

void tailLimp() {
  tailPulse = 0;
  tailSend();
}

void writeTail(float degrees) {  // -90..90, 0 = straight up
  if (stopping || !gettingUp || !isfinite(degrees)) return;
  tailAngle = constrain(degrees, -90.0f, 90.0f);
  tailPulse = constrain(1500 + TAIL_ZERO + TAIL_SIGN * (int)(tailAngle * 1000 / 90), 500, 2500);
  tailSend();
}

// Four poses found with the simulator (stampa/camminata-virtuale/varianti/addon2.py). Order of the legs as everywhere:
// R1 R2 L1 L2 R4 R3 L3 L4. It works from the back and from either side, without knowing which side is up.
struct GetUpStep {
  uint16_t ms;
  int8_t tail;
  uint8_t legs[8];
};
const GetUpStep GET_UP[] = {
    {320, 87, {136, 13, 7, 158, 180, 10, 100, 2}},
    {850, 5, {171, 36, 12, 142, 38, 43, 153, 40}},
    {730, -88, {108, 75, 38, 167, 76, 38, 101, 3}},
    {790, -90, {160, 5, 9, 109, 115, 105, 180, 45}},
};
// With the camera on the roof it lies in another way, often head down on the camera: other moves, and first the camera
// looks sideways (stampa/coperchio-basso/rialzarsi). First B, then B mirrored, then A: in this
// order it stands up from a side 94 times in 96, starting with A 79 (simulated).
const GetUpStep GET_UP_A[] = {
    {350, -22, {173, 8, 10, 172, 28, 43, 2, 180}},
    {870, -88, {147, 9, 54, 171, 99, 104, 133, 2}},
    {900, 86, {108, 7, 35, 168, 169, 32, 89, 180}},
    {880, -34, {162, 19, 46, 175, 76, 66, 150, 2}},
};
const GetUpStep GET_UP_B[] = {
    {560, -61, {175, 37, 50, 160, 179, 0, 9, 33}},
    {880, 3, {151, 49, 5, 92, 15, 101, 111, 71}},
    {460, -90, {109, 26, 23, 174, 177, 168, 178, 85}},
    {900, -82, {142, 89, 85, 104, 38, 119, 141, 7}},
};
bool panAside();  // pan.h

bool calmNow() { return bodyOk && shake < 0.12f && stir < 10; }  // around any axis, not only the vertical one

// Waits with the countdown on the screen and the motors off. False if somebody touches it, or the order is gone.
bool handsOff(const char *cmd, int seconds) {
  int last = -1;
  for (unsigned long t0 = millis(); millis() - t0 < seconds * 1000UL;) {
    int left = seconds - (millis() - t0) / 1000;
    if (left != last) {
      last = left;
      showText((String(tr("VIA MANI ", "HANDS OFF ")) + left).c_str(), 2);
    }
    if (!keepGoing(cmd) || !calmNow()) return false;
  }
  return true;
}

// Legs and tail together to a pose. False = stop here.
bool getUpTo(const float *legs, float tail, float ms, float pause, const char *cmd) {
  float from[8], tailFrom = tailAngle;
  for (int i = 0; i < 8; i++) from[i] = readAngle(i);
  for (MoveClock clock;;) {
    float t = clock.passed(), k = smooth(min(1.0f, t / ms));
    for (int i = 0; i < 8; i++) writeAngle(i, from[i] + (legs[i] - from[i]) * k);
    writeTail(tailFrom + (tail - tailFrom) * k);
    if (t >= ms + pause) return true;
    if (!keepGoing(cmd) || !bodyOk) return false;
  }
}

// It is allowed only to a robot that lies on its back or on a side, with the tail switched on.
// It must have stood up at least once, or it does not know what upright is.
bool canGetUp() { return tailMode && !stopping && bodyOk && uprightKnown && tilt > 55; }

void runGetUp() {
  const char *cmd = "getup";
  static const float KNEES_OPEN[8] = {135, 45, 45, 135, 95, 85, 95, 85};
  bool up = false;
  detachMotors();  // they are still on if the order comes before the fall is noticed
  if (canGetUp() && tailBegin() && handsOff(cmd, 3) && canGetUp()) {  // still so after the countdown
    gettingUp = true;
    panLimp();  // it can be on: a robot turned over with the motors off is not a fall
    powerOn(0, 8);
    bool ok = getUpTo(STANDING, TAIL_REST, 900, 200, cmd);
    for (unsigned long t0 = millis(); ok && roofMode && !panAside() && millis() - t0 < 3000;) ok = keepGoing(cmd) && bodyOk;
    for (int n = 0; ok && !up && n < TAIL_TRIES; n++) {
      getUpTry = n + 1;
      getUpPose = 0;
      const bool mirror = n == 1;
      const GetUpStep *steps = !roofMode ? GET_UP : n < 2 ? GET_UP_B : GET_UP_A;
      for (int step = 0; step < 4; step++) {
        const GetUpStep &s = steps[step];
        getUpPose++;
        float legs[8];
        for (int i = 0; i < 8; i++) {  // the second try is the mirror image: right and left swapped
          static const uint8_t OTHER[8] = {2, 3, 0, 1, 7, 6, 5, 4};
          legs[i] = mirror ? 180 - s.legs[OTHER[i]] : s.legs[i];
        }
        ok = ok && getUpTo(legs, mirror ? -s.tail : s.tail, s.ms, 120, cmd);
      }
      // The tilt is filtered and comes late: half a second before looking at it.
      for (unsigned long t0 = millis(); ok && millis() - t0 < 500;) ok = keepGoing(cmd) && bodyOk;
      // On its belly or on its feet: legs under the body, then it stands up slowly.
      if (ok && tilt < 60)
        ok = getUpTo(KNEES_OPEN, TAIL_REST, 500, 300, cmd) && getUpTo(STANDING, TAIL_REST, 800, 400, cmd);
      up = ok && tilt < 20;
      if (ok && !up) ok = getUpTo(STANDING, TAIL_REST, 700, 200, cmd);
    }
  }
  gettingUp = false;
  tailLimp();
  if (up) {
    fallLock = false;
    if (panOn) panTo(0);
    if (currentCommand == cmd) currentCommand = "";
    enterIdle();
    return;
  }
  detachMotors();
  panLimp();
  if (currentCommand == cmd) currentCommand = "";
  if (!stopping && (fallLock || tilt > 40)) showHelp();
}

// Called at every round. In mode 2 it tries once per fall, 3 seconds after the robot has stopped moving.
void checkTail() {
  static unsigned long calmSince = 0;
  static bool tried = false, known = false;
  static unsigned fallStops = 0;  // the STOPs counted with this fall, itself included
  if (!fallLock) tried = known = false;
  else if (!known) {
    known = true;
    fallStops = stops;
  }
  // A STOP after the fall, or somebody has put it upright: from now on only an order moves it.
  if (known && (stops != fallStops || tilt < 40)) tried = true;
  if (tailMode != 2 || !fallLock || tried || stopping || moveRunning || currentCommand != "" || !canGetUp() || !calmNow()) {
    calmSince = millis();
    return;
  }
  if (millis() - calmSince < 3000) return;
  tried = true;
  wakeUp();  // the countdown must be seen
  currentCommand = "getup";
  exitIdle();
}
