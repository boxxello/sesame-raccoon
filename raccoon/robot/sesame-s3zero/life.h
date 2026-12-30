#pragma once
// A life of its own: what the robot does when nobody gives it orders. DRAFT, tried only on the PC.
//
// Message "j 0" = off, as from the factory. "j 1" = the screen only: it looks sleepy for a minute before the screen goes
// off, and a touch wakes it up. "j 2" = the legs too: it stands up, stretches and lies down again, up to three times.
//
// Legs that start by themselves can frighten or pinch. So: only within 10 minutes of the last order, never after a STOP
// until a new order, only from lying down with the motors off, after half a minute without the smallest movement, and 3
// seconds after writing it on the screen. It never walks: it does not know where the edge of a table is.
uint8_t lifeMode = 0;
const unsigned long LIFE_AT[] = {90000, 210000, 330000};  // ms after the last order
const unsigned long LIFE_CALM = 30000, LIFE_SLEEPY = 240000, LIFE_END = 600000;
unsigned lifeStops = ~0u;  // the number of STOPs when it last did something: another number means that somebody said stop
uint8_t lifeTurns = 0;

bool lifeBattery() {
  return volts > 3 ? batteryPercent() >= 20 : whUsed < 0 || whUsed < BATTERY_WH * 0.8f;
}

void checkLife() {
  static unsigned long order = 0, calmSince = 0;
  static float restTilt = 0;
  if (currentCommand != "") lifeStops = stops;
  if (lastInputTime != order) {
    order = lastInputTime;
    lifeTurns = 0;
  }
  if (!bodyOk || currentCommand != "" || shake > 0.06f || stir > 3 || fabsf(tilt - restTilt) > 1.5f) {
    restTilt = tilt;
    calmSince = millis();
  }
  if (!lifeMode || currentCommand != "" || moveRunning || stopping || fallLock) return;
  if (lowPower && !screenOff && millis() - lastUseMs > LIFE_SLEEPY && eyeMode != EYES_SLEEPY && eyeMode != EYES_TEXT) {
    exitIdle();
    setEyes(EYES_SLEEPY);
  }
  unsigned long alone = millis() - lastInputTime;
  if (lifeMode < 2 || lifeTurns >= 3 || alone < LIFE_AT[lifeTurns] || alone > LIFE_END) return;
  if (lifeStops != stops || motorsOn() || !bodyOk || !uprightKnown || tilt > 8 || wavesOn || !lifeBattery()) return;
  if (millis() - calmSince < LIFE_CALM) return;
  if (!startCommand("alone", -1)) return;
  lastInputTime = order;  // this was not an order
  lifeTurns++;
}

// Between two parts of the same move, which ends every time standing: false if a STOP or another order came meanwhile.
bool nextPart(const char *cmd) {
  if (stopping || currentCommand != "") return false;
  currentCommand = cmd;
  return true;
}

bool sayFor(const char *cmd, const char *text, int size, unsigned long ms, bool untouched) {
  showText(text, size);
  for (unsigned long t0 = millis(); millis() - t0 < ms;) {
    if (!keepGoing(cmd)) {
      if (!stopping && currentCommand == "") enterIdle();  // the text would stay for ever
      return false;
    }
    if (untouched && (!bodyOk || shake > 0.12f || stir > 10 || tilt > 8)) {
      currentCommand = "";
      enterIdle();
      return false;
    }
  }
  return true;
}

void runAlone() {
  if (!sayFor("alone", tr("MI STIRO", "STRETCH"), 2, 3000, true)) return;
  if (runMove("alone", EYES_SLEEPY, stretch) && nextPart("alone")) runDown("alone");
}

// "p something": one of the moves that stay on the spot, never the same twice in a row.
String somethingToDo() {
  static const char *const LIST[] = {"stretch", "wag", "bow", "cute", "shrug", "point", "shake", "wave"};
  static const char *last = "";
  const char *can[sizeof LIST / sizeof *LIST];
  int n = 0;
  for (const char *move : LIST)
    if (move != last && possible(move)) can[n++] = move;
  return last = can[random(0, n)];
}

// "p demo": half a minute for the friends.
void runDemo() {
  if (!sayFor("demo", tr("CIAO!", "HELLO!"), 3, 1500, false)) return;
  if (!roofMode && (!runMove("demo", EYES_HAPPY, waveHello) || !nextPart("demo"))) return;
  if (!runMove("demo", EYES_SLEEPY, stretch) || !nextPart("demo")) return;
  if (!roofMode) {
    boxerForced = 1;
    bool boxed = runMove("demo", EYES_BOXER, boxingMove);
    boxerForced = -1;
    if (!boxed || !nextPart("demo")) return;
  }
  if (!runMove("demo", EYES_HAPPY, wag) || !nextPart("demo")) return;
  runDown("demo");
}
