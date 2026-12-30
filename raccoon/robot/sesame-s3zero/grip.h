#pragma once
// The gripper under the nose (../../gripper): two parallel fingers on a servo on GPIO44. DRAFT, tried only on the PC: the
// gripper itself has never been printed.
//
// "G 1" = it is mounted, "G 0" = it is not, as from the factory. "K o" opens, "K c" closes, "K 37" = 37 mm between
// them, "K" lets go. "p pick" = open, down on the belly, close, up again; "p place" = the other way round.
//
// Limp at power-on, after a STOP and after a fall: a finger caught in it comes out. Nothing tells this program that the
// fingers have met something, so once they have had the time to arrive it sends a third of the pulses: a servo without
// electronics of its own then pushes about a third as hard. After two minutes it lets go, before the motor gets too hot.
//
// Not 43: the board writes there at power-on, and the fingers would jump. 44 only stays high until the program starts. If
// they move all the same, 10k between the signal and ground.
extern const int GRIP_PIN = 44;
const int GRIP_SIGN = 1;       // -1 if on the real robot it closes instead of opening
const int GRIP_ZERO = 0;       // us: the teeth of the shaft are 18 degrees apart
const float GRIP_WIDE = 64;    // mm between the fingers, all open
const float GRIP_TIGHT = -4;   // closed: past the point where they touch, to push on thin things too
const float GRIP_MIDDLE = 23;  // the crank with the servo at 1500 us: the fingers are 37 mm apart
const float GRIP_WALK = 16;    // while the legs do anything else: all open, the front ones would touch the fingers
const float GRIP_SPEED = 120;  // degrees/s of the crank
const float GRIP_RATE = 1.4f;  // steps/s at most while it holds something: legs and gripper share the same 5 V
const unsigned long GRIP_ARRIVED = 700, GRIP_MOST = 120000;
// In the simulation these push the gripper into the floor, up to 7 N, or lean the robot almost over. "level" was not
// simulated. All the others never touch.
const char NOT_WITH_GRIPPER[] = " bow pushup worm shake dance freaky level ";
// The angles of the simulated grip: front hips 30 degrees from straight sideways, so that the legs stay off the fingers.
const float PICK_LOW[8] = {120, 45, 60, 135, 80, 100, 80, 100}, PICK_CARRY[8] = {120, 45, 60, 135, 11, 178, 2, 169};
ServoPwm gripServo;
uint8_t gripMode = 0;
bool gripOn = false, gripGentle = false;
int gripPulse = 0;
float gripCrank = NAN, gripGoal = 0, gripWidth = 0;  // crank: degrees, NAN = nobody knows where it is
unsigned long gripMs = 0, gripStillMs = 0;

// The crank for a distance between the fingers, degrees from straight ahead: it is 28 mm long, turns 11.5 mm from the
// middle, and a finger grips 4 mm inside its pin. The servo turns it directly.
float gripCrankFor(float mm) { return asinf((constrain(mm, GRIP_TIGHT, GRIP_WIDE) / 2 - 7.5f) / 28) * 180 / PI; }

void gripLimp() {
  gripOn = false;
  gripPulse = 0;
  gripServo.send(0);
}

void gripTo(float mm) {
  if (!gripMode || stopping || fallLock || !isfinite(mm) || !gripServo.begin(GRIP_PIN)) return;
  gripWidth = constrain(mm, GRIP_TIGHT, GRIP_WIDE);
  gripGoal = gripCrankFor(gripWidth);
  if (isnan(gripCrank)) gripCrank = gripGoal;  // the first time it goes there at its own speed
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
    gripTo(GRIP_TIGHT);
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
  bool own = currentCommand == "" || currentCommand == "pick" || currentCommand == "place";
  if (!own && gripWidth > GRIP_WALK) gripTo(GRIP_WALK);
  float step = GRIP_SPEED * min(0.05f, (now - gripMs) / 1000.0f);
  gripMs = now;
  if (gripCrank != gripGoal) gripStillMs = now;
  gripCrank += constrain(gripGoal - gripCrank, -step, step);
  gripGentle = now - gripStillMs > GRIP_ARRIVED;
  gripServo.sparse(gripGentle);
  gripPulse = constrain(1500 + GRIP_ZERO + GRIP_SIGN * (int)lroundf((gripCrank - GRIP_MIDDLE) * 1000 / 90), 500, 2500);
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
  // First the hips, then the fingers: all open they would touch the front legs where these stand.
  bool ok = rampTo(PICK_LOW, 0, 4, 450, "pick");
  if (ok) gripTo(GRIP_WIDE);
  ok = ok && gripWait("pick", 800) && rampTo(PICK_LOW, 0, 8, 900, "pick") && gripWait("pick", 350);
  if (ok) gripTo(GRIP_TIGHT);
  ok = ok && gripWait("pick", 1000) && rampTo(PICK_CARRY, 0, 8, 1100, "pick");
  gripMoveOver("pick", ok);
}

void runPlace() {
  if (!standFirst("place")) return;
  setEyes(EYES_DRIVE);
  bool ok = rampTo(PICK_LOW, 0, 8, 1000, "place") && gripWait("place", 200);
  if (ok) gripTo(GRIP_WIDE);
  // The same back: up with the hips where they are, the fingers narrower, then the hips.
  ok = ok && gripWait("place", 900) && rampTo(STANDING, 4, 8, 1000, "place");
  if (ok) gripTo(GRIP_WALK);
  ok = ok && gripWait("place", 500) && rampTo(STANDING, 0, 4, 450, "place");
  gripMoveOver("place", ok);
}
