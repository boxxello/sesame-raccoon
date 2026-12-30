#pragma once
// The gripper under the nose (../../gripper): two geared fingers on a servo on GPIO44. DRAFT, tried only on the PC: the
// gripper itself has never been printed.
//
// "G 1" = it is mounted, "G 0" = it is not, as from the factory. "K o" opens, "K c" closes, "K 35" = 35 mm between the
// tips, "K" lets go. "p pick" = down on the belly, open, close, up again; "p place" = the other way round.
//
// Limp at power-on, after a STOP and after a fall: a finger caught in it comes out. Nothing tells this program that the
// fingers have met something, so once they have had the time to arrive it sends a third of the pulses: a servo without
// electronics of its own then pushes about a third as hard. After two minutes it lets go, before the motor gets too hot.
//
// Not 43: the board writes there at power-on, and the fingers would jump.
extern const int GRIP_PIN = 44;
const int GRIP_SIGN = 1;       // -1 if on the real robot it opens instead of closing
const int GRIP_ZERO = 0;       // us: the teeth of the shaft are 18 degrees apart
const float GRIP_WIDE = 84;    // mm between the tips, all open
const float GRIP_WALK = 16;    // while it walks with nothing in it: wider, the front legs would touch the fingers
const float GRIP_SPEED = 150;  // degrees/s of the horn
const float GRIP_RATE = 1.4f;  // steps/s at most while it holds something: legs and gripper share the same 5 V
const unsigned long GRIP_ARRIVED = 700, GRIP_MOST = 120000;
const char NOT_WITH_GRIPPER[] = " worm freaky box stretch bow pushup swim race level wag crab wave demo ";  // nose down
// The angles of the simulated grip: front hips 30 degrees from straight sideways, so that the legs stay off the fingers.
const float PICK_LOW[8] = {120, 45, 60, 135, 80, 100, 80, 100}, PICK_CARRY[8] = {120, 45, 60, 135, 11, 178, 2, 169};
ServoPwm gripServo;
uint8_t gripMode = 0;
bool gripOn = false, gripGentle = false;
int gripPulse = 0;
float gripHorn = NAN, gripGoal = 0, gripWidth = 0;  // horn: degrees, NAN = nobody knows where it is
unsigned long gripMs = 0, gripStillMs = 0;

// The horn for a distance between the tips. The fingers are 50 mm long and turn 9 mm from the middle; the table is the
// linkage as drawn in gripper.py, one finger from closed to 51 degrees.
float gripHornFor(float mm) {
  static const float OPEN[] = {0, 8, 16, 25, 35, 45, 51}, HORN[] = {71, 51, 36, 18, -4, -28, -40};
  float finger = constrain(10.04f + asinf((constrain(mm, 0.0f, GRIP_WIDE) / 2 - 9) / 50.78f) * 180 / PI, 0.0f, 51.0f);
  int i = 1;
  while (i < 6 && finger > OPEN[i]) i++;
  return HORN[i - 1] + (HORN[i] - HORN[i - 1]) * (finger - OPEN[i - 1]) / (OPEN[i] - OPEN[i - 1]);
}

void gripLimp() {
  gripOn = false;
  gripPulse = 0;
  gripServo.send(0);
}

void gripTo(float mm) {
  if (!gripMode || stopping || fallLock || !isfinite(mm) || !gripServo.begin(GRIP_PIN)) return;
  gripWidth = constrain(mm, 0.0f, GRIP_WIDE);
  gripGoal = gripHornFor(gripWidth);
  if (isnan(gripHorn)) gripHorn = gripGoal;  // the first time it goes there at its own speed
  if (!gripOn) gripMs = millis();
  gripOn = true;
  gripStillMs = millis();
}

void gripMessage(const char *m) {
  float mm;
  if (!m[1])
    gripLimp();
  else if (!strcmp(m, "K o"))
    gripTo(GRIP_WIDE);
  else if (!strcmp(m, "K c"))
    gripTo(0);
  else if (sscanf(m + 1, "%f", &mm) == 1)
    gripTo(mm);
}

void checkGrip() {
  if (!gripOn) return;
  unsigned long now = millis();
  if (fallLock || !gripMode || now - gripStillMs > GRIP_MOST) {
    gripLimp();
    return;
  }
  if (currentCommand == "drive" && gripWidth > GRIP_WALK) gripTo(GRIP_WALK);
  float step = GRIP_SPEED * min(0.05f, (now - gripMs) / 1000.0f);
  gripMs = now;
  if (gripHorn != gripGoal) gripStillMs = now;
  gripHorn += constrain(gripGoal - gripHorn, -step, step);
  gripGentle = now - gripStillMs > GRIP_ARRIVED;
  gripServo.sparse(gripGentle);
  gripPulse = constrain(1500 + GRIP_ZERO + GRIP_SIGN * (int)lroundf((gripHorn - 15.5f) * 1000 / 90), 500, 2500);
  gripServo.send(gripPulse);
}

// Holding something, or about to: closed, and not only narrow to walk.
bool gripHolds() { return gripOn && gripWidth < GRIP_WALK; }

int gripState() { return !gripMode ? 0 : !gripOn ? 1 : gripHolds() ? 3 : 2; }  // for the page

bool gripWait(const char *cmd, unsigned long ms) {
  for (unsigned long t0 = millis(); millis() - t0 < ms;)
    if (!keepGoing(cmd)) return false;
  return true;
}

// Interrupted half way it stands up again, with what it has in its fingers. A STOP leaves it where it is.
void gripMoveOver(const char *cmd, bool complete) {
  if (complete && currentCommand == cmd)
    currentCommand = "";
  else if (currentCommand == "" && !stopping)
    currentCommand = motorsOn() && !isStanding(2) ? "up" : "";
}

void runPick() {
  if (!standFirst("pick")) return;
  setEyes(EYES_DRIVE);
  gripTo(GRIP_WIDE);
  bool ok = gripWait("pick", 800) && rampTo(PICK_LOW, 0, 8, 900, "pick") && gripWait("pick", 350);
  if (ok) gripTo(0);
  ok = ok && gripWait("pick", 1000) && rampTo(PICK_CARRY, 0, 8, 1100, "pick");
  gripMoveOver("pick", ok);
}

void runPlace() {
  if (!standFirst("place")) return;
  setEyes(EYES_DRIVE);
  bool ok = rampTo(PICK_LOW, 0, 8, 1000, "place") && gripWait("place", 200);
  if (ok) gripTo(GRIP_WIDE);
  ok = ok && gripWait("place", 900) && rampTo(STANDING, 0, 8, 1000, "place");
  gripMoveOver("place", ok);
}
