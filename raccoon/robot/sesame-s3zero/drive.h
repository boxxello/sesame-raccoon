#pragma once
// Joystick for the phone: page /drive, commands on a WebSocket, port 81. If nothing arrives for 0.7 s (Wi-Fi lost,
// phone in a pocket) the robot stops.
#include <WebSocketsServer.h>
#include "dance.h"

struct PhoneSocket : WebSocketsServer {
  using WebSocketsServer::WebSocketsServer;

  // When a silent phone is dropped the library (2.7.2) keeps its count of missed answers, and would drop the next phone
  // in the same place after 1.5 s.
  void clearMissedAnswers(uint8_t n) { _clients[n].pongTimeoutCount = 0; }

  bool needsPin(uint8_t n) { return pinNeeded(*_clients[n].tcp); }
};

PhoneSocket ws(81);
#include "body.h"
#include "front.h"
#include "phone-page.h"
#include "map-page.h"

enum {
  EYES_NONE,
  EYES_HAPPY,
  EYES_LOVE,
  EYES_SURPRISED,
  EYES_SAD,
  EYES_ANGRY,
  EYES_SLEEPY,
  EYES_CURIOUS,
  EYES_WINK,
  EYES_CONFUSED,
  EYES_BOXER,
  EYES_DRIVE,
  EYES_RUN,
  EYES_TEXT
};

float lookX = 0, lookY = 0;    // where the eyes look
float leanNose = 0, leanSide = 0;  // see runLevel
float driveX = 0, driveY = 0;  // -1..1: right is positive, forward is positive
float driveAcross = 0;         // -1..1: walks sideways without turning, right is positive
unsigned long lastDriveMs = 0;
int light = 2;         // screen: 0 off, 1 low, 2 medium, 3 high
int theme = 0;         // resting face: 0 raccoon, 1 boxing raccoon
int boxerForced = -1;  // drawing of boxer.h chosen by the running move; -1 = normal animation
int gait = 1;          // 0 slow, 1 walk, 2 run; 3 is the walk of the advanced page
// Steps per second, stride length, degrees of lift: slow, walk, run, advanced page (its speed is a setting there).
// The run was chosen on the floor, on 30 December 2026: 3.2 steps with 38 degrees against 2.8 with 42, in turn, four times
// each ahead and four back: 8% faster ahead and 11% backwards.
float stepRate[4] = {0.8f, 1.7f, 3.2f, 1.4f}, stride[4] = {1, 1, 1, 1}, lift[4] = {42, 42, 38, 42};
// What those steps give on the floor, for the map: steps per second -> cm/s ahead and backwards with the whole stride.
// Measured with the webcam on 28 December 2026. Whoever changes walkStep() measures them again.
const float ROAD[][3] = {{0, 0, 0}, {0.8f, 7.0f, 7.0f}, {1.7f, 15.3f, 14.2f}, {2.8f, 22.3f, 20.5f},
                         {3.2f, 24.2f, 22.7f}};
// How much of that road it makes sideways, measured on 30 December 2026, and with the thighs that are 15 mm longer, which
// comes from the simulator.
const float ROAD_ACROSS = 0.65f, ROAD_LONG_LEGS = 1.18f;
uint8_t longLegs = 0;  // message "L 1": thighs 15 mm longer than the original ones
#include "place.h"
#include "level.h"
float holdAngle = 0.05f, holdRate = 0.003f;  // how hard it steers back to its heading, per degree and per degree/s
void softStop();
void endMove();
bool keepGoing(const char *cmd);
void setEyes(uint8_t m);
bool setEyesByName(const char *n);
void showText(const char *t, int size);
const float FIVE_TURNS = 1800;  // degrees
float turnsFrom = NAN;          // the heading before the five turns, if it has finished them
const char MOVES[] =
    " up down sleep level stretch wag spin race square home box stand rest forward backward left right wave dance swim "
    "point pushup bow cute freaky worm shake shrug dead crab turns getup something demo pick place ";
void tailLimp();  // tail.h
bool canGetUp();
void checkTail();
extern uint8_t tailMode, lifeMode, roofMode, gripMode;
const float RATE_WITH_CAMERA = 1.7f;  // steps/s at most, whoever asks
// In the simulator, with 110 g on the roof: the first two tip it over one time in seven, the others stall weak knees.
const char NOT_WITH_CAMERA[] = " worm freaky wave box ";
void panTo(float degrees);
String somethingToDo();  // life.h
void checkLife();
void panMessage(const char *m);  // pan.h
void panLimp();
void gripMessage(const char *m);  // grip.h
void gripLimp();
void checkGrip();
bool gripHolds();
int gripState();
extern const char NOT_WITH_GRIPPER[];
extern const float GRIP_RATE;
void checkPan();
extern float panAngle, panGoal;
extern bool panOn;

bool inList(const char *l, const char *n) {
  String q = String(" ") + n + " ";
  return strlen(n) > 1 && !strchr(n, ' ') && strstr(l, q.c_str());
}

void setScreenLight(int l, bool save) {
  static const uint8_t C[4] = {0, 1, 60, 207};
  light = constrain(l, 0, 3);
  display.ssd1306_command(light ? SSD1306_DISPLAYON : SSD1306_DISPLAYOFF);
  if (light) {
    display.ssd1306_command(SSD1306_SETCONTRAST);
    display.ssd1306_command(C[light]);
  }
  if (save) prefs.putInt("light", light);
}

// Low power: processor from 240 to 80 MHz, Wi-Fi listening less often, slower sensor and phone updates, screen off
// after 5 minutes. The first command wakes everything up.
bool restNow = false, screenOff = false;
unsigned long lastUseMs = 0;

void wakeUp() {
  lastUseMs = millis();
  if (wavesOn) wavesSleep = WIFI_PS_NONE;  // awake now: do not go back to the sleep of when they were turned on
  restNow = false;
  if (screenOff) {
    screenOff = false;
    setScreenLight(light, false);
  }
  if (lowPower) {
    lowPower = false;
    setCpuFrequencyMhz(240);
  }
  static bool first = true;
  if (first || WiFi.getSleep() != WIFI_PS_NONE) {
    first = false;
    WiFi.setSleep(WIFI_PS_NONE);
  }
}

void checkLowPower() {
  if (currentCommand != "" || motorsOn() || wavesOn) {
    if (currentCommand != "") lastUseMs = millis();
    return;
  }
  if (!lowPower && (restNow || millis() - lastUseMs > 60000)) {
    lowPower = true;
    restNow = false;
    WiFi.setSleep(WIFI_PS_MAX_MODEM);
    setCpuFrequencyMhz(80);
  }
  if (lowPower && !screenOff && millis() - lastUseMs > 300000) {
    screenOff = true;
    display.ssd1306_command(SSD1306_DISPLAYOFF);
  }
}

// ---- Orders that move the legs, and STOP
int driver = -1;             // phone that gave the last order; -1 = web request or cable
unsigned long activeMs = 0;  // last time the legs were moving
// For each phone: last joystick message (0 = none), and whether its stick no longer counts. A held finger, or a
// program, repeats the stick ten times a second: without this it would undo at once a STOP pressed somewhere else. It
// counts again after "r", "s" or an accepted move from the same phone, or after 1.5 s without a stick message from it.
const unsigned long STICK_FORGOTTEN_MS = 1500;
unsigned long stickMs[WEBSOCKETS_SERVER_CLIENT_MAX] = {};
bool stickBlocked[WEBSOCKETS_SERVER_CLIENT_MAX] = {};
// STOPs since power-on, falls included, and the times the program was stuck for more than 1.5 s. Phones and PC read it
// in the news and in /body, and every stick message carries the number known when the finger went down: with an old
// number it was pushed before the last STOP and is ignored, no matter how late the network delivers it. The moves
// ordered by the two pages carry it too.
unsigned stops = 0;
// The two pages send each STOP on both ways with the same number: "s NUMBER", then /cmd?stop=NUMBER. Here is the number
// of the last one from the WebSocket: its web copy can come seconds later, and must not cut what was ordered meanwhile.
// Any other late copy (the first of two quick STOPs) is one more STOP: it can only stop the robot once too often.
String stopSent;

// First the pins, all at once. Then the pulses are set to zero and one period (20 ms) goes by: a PWM channel keeps its
// last pulse, and the next leg that gets it would start with the angle of the leg that had it before.
void detachMotors() {
  tailLimp();
  if (!motorsOn()) return;
  for (int i = 0; i < 8; i++)
    if (servos[i].attached()) pinMatrixOutDetach(servoPins[i], false, false);
  for (Servo &s : servos) s.release();
  delay(21);
  for (Servo &s : servos) s.detach();
}

// STOP: all motors off at once, and no return to standing. Until the running move is back in loop() no order is
// accepted, not even one that was already waiting behind the STOP.
void stopRobot() {
  stopping = true;
  stops++;
  currentCommand = "";
  detachMotors();
  panLimp();
  gripLimp();
  for (int i = 0; i < WEBSOCKETS_SERVER_CLIENT_MAX; i++)
    if (stickMs[i] && millis() - stickMs[i] < STICK_FORGOTTEN_MS) stickBlocked[i] = true;
}

// The finger was lifted, or the phone went silent or left: the move ends gently and the robot stays standing. Standing
// up and sitting down go on to the end, half way they would leave it crouching on its motors.
void releaseRobot() {
  if (currentCommand == "up" || currentCommand == "down" || currentCommand == "sleep") return;
  // A tap so short that the walk has not started: if it interrupted one of those, the robot finishes standing up.
  bool tap = currentCommand == "drive" && activeMove != "drive";
  currentCommand = tap && motorsOn() && !isStanding(2) ? "up" : "";
}

void showHelp() {
  showText(tr("AIUTO!", "HELP!"), 3);
}

// Every order that moves the legs passes here first, sliders and cable included. who = number of the phone, or -1.
// False = refused: a STOP is still being carried out, or the robot has fallen (also with the motors off) and is not
// upright yet, or before the first order it is not lying as it did when it was last still (somebody is carrying it).
bool startMotion(int who) {
  if (stopping) return false;
  // Without the sensor the new order is enough.
  if ((fallLock || !uprightKnown || hasFallen()) && bodyOk && tilt > 40) {
    showHelp();
    return false;
  }
  fallLock = false;
  driver = who;
  motionMs = activeMs = millis();
  wakeUp();
  recordInput();
  return true;
}

// Some moves would tip the robot over with a camera on its roof, or push the gripper into the floor.
bool possible(const char *c) {
  if (roofMode && inList(NOT_WITH_CAMERA, c)) return false;
  return gripMode ? !inList(NOT_WITH_GRIPPER, c) : !inList(" pick place ", c);
}

bool startCommand(const String &asked, int who) {
  const String c = asked == "something" ? somethingToDo() : asked;
  if (!possible(c.c_str())) return false;
  if (c == "getup") {  // the only order for a robot that is not upright, see tail.h
    if (!canGetUp()) return false;
    driver = who;
    motionMs = activeMs = millis();
    wakeUp();
    recordInput();
  } else if (!startMotion(who))
    return false;
  uprightKnown = true;
  currentCommand = c;
  exitIdle();
  return true;
}

// The finger was lifted from the joystick. It ends only the walk of the same phone.
void releaseStick(uint8_t n) {
  if (currentCommand == "drive" && driver == n) releaseRobot();
}

bool advancedStick = false;  // the stick is an arrow of the advanced page, which has its own speed

// x, y and across from -1 to 1; all zero = finger still down, but in the centre.
void moveStick(uint8_t n, float x, float y, float across, bool advanced) {
  if (millis() - stickMs[n] > STICK_FORGOTTEN_MS) stickBlocked[n] = false;
  stickMs[n] = millis();
  if (stickBlocked[n]) return;
  if (!x && !y && !across) {
    wakeUp();
    recordInput();
    releaseStick(n);
    return;
  }
  if (!startMotion(n)) {
    stickBlocked[n] = true;
    return;
  }
  uprightKnown = true;
  advancedStick = advanced;
  driveX = constrain(x, -1.0f, 1.0f);
  driveY = constrain(y, -1.0f, 1.0f);
  driveAcross = constrain(across, -1.0f, 1.0f);
  lastDriveMs = millis();
  if (currentCommand != "drive") {
    currentCommand = "drive";
    exitIdle();
  }
}

bool pinOk[WEBSOCKETS_SERVER_CLIENT_MAX] = {};  // phones that already gave the PIN
String keyNumber[WEBSOCKETS_SERVER_CLIENT_MAX];  // for the proof of the main password, see provesMainPassword()

// #1 PIN needed, #2 wrong, #3 too many errors: each with a number, new at every arrival and after every try.
void askKey(uint8_t n, const char *code, bool fresh) {
  if (fresh) {
    char c[17];
    snprintf(c, sizeof c, "%08lx%08lx", (unsigned long)esp_random(), (unsigned long)esp_random());
    keyNumber[n] = c;
  }
  ws.sendTXT(n, (String(code) + " " + keyNumber[n]).c_str());
}

bool newsNow = false;  // a phone has just arrived: it needs the number of STOPs before its first touch

void onDriveMessage(uint8_t n, WStype_t type, uint8_t *data, size_t length) {
  if (type == WStype_CONNECTED) {
    ws.clearMissedAnswers(n);
    newsNow = true;
    pinOk[n] = false;
    if (ws.needsPin(n)) askKey(n, "#1", true);
    wakeUp();
    return;
  }
  if (type == WStype_DISCONNECTED) {
    stickMs[n] = 0;  // the stick of whoever takes its place counts
    stickBlocked[n] = false;
    if (n == driver) {  // another phone that leaves changes nothing
      driver = -1;
      releaseRobot();
    }
    return;
  }
  if (type != WStype_TEXT || length < 1) return;
  if (data[0] == 's') {  // STOP: always, also without the PIN
    stopRobot();
    // Only a long number, as the pages make it from the clock: a short one can come from any program on the network,
    // and the /cmd?stop=1 of the PC programs must always stop the robot.
    stopSent = length >= 12 && length < 20 ? String((const char *)data + 2, length - 2) : String();
    stickBlocked[n] = false;
    wakeUp();
    recordInput();
    return;
  }
  bool needed = ws.needsPin(n);
  if (data[0] == 'n') {  // n 1234 = the PIN, n =abc... = the proof of the main password, which opens also after 5 errors
    String key = length > 2 ? String((const char *)data + 2, length - 2) : String();
    pinOk[n] = needed && key.length() && (key[0] == '=' && provesMainPassword(key.substring(1), keyNumber[n]) || checkKey(key));
    if (!needed || pinOk[n])
      ws.sendTXT(n, "#0");
    else
      askKey(n, tooManyErrors() ? "#3" : "#2", true);
    return;
  }
  if (data[0] == 'N' && (!needed || pinOk[n])) {  // N = a new password for the robot's own Wi-Fi, N - = the factory one
    bool own = length == 1, factory = length == 3 && data[2] == '-';
    wakeUp();  // the screen is where the password can be read
    if (!light) setScreenLight(1, false);
    ws.sendTXT(n, (own || factory) && changeOwnPassword(own) ? "#6" : "#7");
    return;
  }
  if (length > 40) return;
  char m[44] = {};
  memcpy(m, data, length);
  if (needed && !pinOk[n]) {  // nothing else works without the PIN
    askKey(n, "#1", false);
    return;
  }
  // p NAME stops, z stops: a move ordered before the last STOP does not count. Programs can leave the number out.
  char *known = m[0] == 'p' ? strchr(m + 2, ' ') : m[0] == 'z' ? strchr(m, ' ') : nullptr;
  if (known) {
    *known = 0;
    if (String(known + 1) != String(stops)) return;
  }
  if (m[0] == 'z') {  // "Low power" button: sits down and switches to low power
    // Already sitting with the motors off: nothing to move.
    if ((currentCommand != "" || motorsOn() || isStanding()) && !startCommand("down", n)) return;
    restNow = true;
    return;
  }
  // g x y stops across: joystick; the third number, see stops above, can be missing, and so can the fourth, which walks
  // sideways. a x y stops: arrow of the advanced page.
  if (m[0] == 'g' || m[0] == 'a') {
    float x, y, across = 0;
    unsigned known = stops;
    int numbers = sscanf(m + 1, "%f %f %u %f", &x, &y, &known, &across);
    if (numbers >= (m[0] == 'a' ? 3 : 2) && isfinite(x) && isfinite(y) && isfinite(across) && known == stops)
      moveStick(n, x, y, across, m[0] == 'a');
    return;  // a stick that does not count must not even keep the robot awake
  }
  if (onMapMessage(m)) return;  // from the PC, see place.h
  wakeUp();
  recordInput();
  if (m[0] == 'r') {  // finger lifted, or end of a trip
    stickBlocked[n] = false;
    releaseStick(n);
  } else if (m[0] == 'p' && inList(MOVES, m + 2)) {
    if (startCommand(m + 2, n)) stickBlocked[n] = false;
  } else if (m[0] == 'f') {
    exitIdle();
    if (!setEyesByName(m + 2)) enterIdle();  // an unknown name (raccoon, normal) goes back to the resting face
  } else if (m[0] == 'h') {
    startHere();
  } else if (m[0] == 'k') {                  // tuning from the PC, lost at power-off
    float a, b, c;
    if (sscanf(m + 1, "%f %f %f", &a, &b, &c) == 3 && isfinite(a) && isfinite(b) && isfinite(c)) {
      stepRate[gait] = constrain(a, 0.3f, 3.2f);
      stride[gait] = constrain(b, 0.2f, 1.1f);
      lift[gait] = constrain(c, 10.0f, 45.0f);
    }
  } else if (m[0] == 't' && (m[2] == '0' || m[2] == '1')) {
    theme = m[2] - '0';
    prefs.putInt("theme", theme);
    if (currentCommand == "" && !fallLock) enterIdle();
  } else if (m[0] == 'w') {  // w 1234 = new PIN, w - = no PIN. Answer: #4 stored, #5 not stored
    String p(m + 2);
    bool good = p == "-" || (p.length() == 4 && strspn(p.c_str(), "0123456789") == 4);
    if (p == "-") p = "";
    if (!good || !saveText("pin", p)) {
      ws.sendTXT(n, "#5");
      return;
    }
    pin = p;
    for (bool &e : pinOk) e = false;
    pinOk[n] = ws.needsPin(n);  // whoever has set it knows it; at home it is not asked, so it proves nothing
    ws.sendTXT(n, "#4");
  } else if (m[0] == 'i' && (m[2] == '0' || m[2] == '1')) {
    language = m[2] - '0';
    prefs.putInt("lang", language);
  } else if (m[0] == 'l' && m[2] >= '0' && m[2] <= '3')
    setScreenLight(m[2] - '0', true);
  else if (m[0] == 'c') {  // "Battery charged": restarts the estimate ("c -1" turns it off)
    float v = 0;
    if (length > 1 && (sscanf(m + 1, "%f", &v) != 1 || !isfinite(v))) return;
    whUsed = constrain(v, -1.0f, BATTERY_WH);
    prefs.putFloat("wh", whUsed);
  } else if (m[0] == 'b') {  // battery scale, see body.h
    float v;
    if (sscanf(m + 1, "%f", &v) != 1 || !isfinite(v)) return;
    batteryScale = constrain(v, 0.0f, 12.0f);
    volts = 0;
    setupBattery();
    prefs.putFloat("kbat", batteryScale);
  } else if (m[0] == 'd') {  // compass scale, see body.h; alone: after the five turns it is straight again
    float v;
    if (length < 2) {
      if (moveRunning || !bodyOk) return;
      v = compassScale * FIVE_TURNS / (heading - turnsFrom);
      showText(v >= 0.9f && v <= 1.1f ? "OK!" : tr("RIPETI", "AGAIN"), 2);
      turnsFrom = NAN;
    } else if (sscanf(m + 1, "%f", &v) != 1)
      return;
    if (!(v >= 0.9f && v <= 1.1f)) return;
    compassScale = v;
    prefs.putFloat("compass", v);
  } else if (m[0] == 'y') {  // from the PC, while it keeps level: how much higher the nose and the right side, degrees
    float a, b;
    if (sscanf(m + 1, "%f %f", &a, &b) == 2 && isfinite(a) && isfinite(b)) {
      leanNose = sinf(constrain(a, -8.0f, 8.0f) * PI / 180);
      leanSide = sinf(constrain(b, -8.0f, 8.0f) * PI / 180);
    }
  } else if (m[0] == 'e') {  // tuning from the PC, lost at power-off: how hard it keeps the heading
    float a, b;
    if (sscanf(m + 1, "%f %f", &a, &b) == 2 && isfinite(a) && isfinite(b)) {
      holdAngle = constrain(a, 0.0f, 0.1f);
      holdRate = constrain(b, 0.0f, 0.01f);
    }
  } else if (m[0] == 'u' && m[2] >= '0' && m[2] <= '2') {  // the tail that puts it back on its feet, see tail.h
    tailMode = m[2] - '0';
    prefs.putInt("tail", tailMode);
  } else if (m[0] == 'j' && m[2] >= '0' && m[2] <= '2') {  // a life of its own, see life.h
    lifeMode = m[2] - '0';
    prefs.putInt("life", lifeMode);
  } else if (m[0] == 'D' && (m[2] == '0' || m[2] == '1')) {  // stops in front of obstacles, see front.h
    frontMode = m[2] - '0';
    prefs.putInt("front", frontMode);
  } else if (m[0] == 'o' && (m[2] == '0' || m[2] == '1')) {  // what is on the roof, see pan.h
    roofMode = m[2] - '0';
    prefs.putInt("roof", roofMode);
    if (!roofMode) panLimp();
  } else if (m[0] == 'G' && (m[2] == '0' || m[2] == '1')) {  // the gripper is there or not, see grip.h
    gripMode = m[2] - '0';
    prefs.putInt("grip", gripMode);
    if (!gripMode) gripLimp();
  } else if (m[0] == 'L' && (m[2] == '0' || m[2] == '1')) {  // which thighs are mounted
    longLegs = m[2] - '0';
    prefs.putInt("legs", longLegs);
  } else if (m[0] == 'K') {
    gripMessage(m);
  } else if (m[0] == 'v') {  // the camera that turns, see pan.h
    panMessage(m);
  } else if (m[0] == 'm' && m[2] >= '0' && m[2] <= '2')
    gait = m[2] - '0';
}

// Before a movement: the motors that are off come on one at a time, 20 ms apart, each where it should already be. All
// together they could be too much for the 5 V. Only a STOP interrupts it: nobody is left with half of the legs on.
void powerOn(int from, int to) {
  for (int i = from; i < to && !stopping; i++) {
    if (servos[i].attached()) continue;
    writeAngle(i, readAngle(i));
    for (unsigned long t0 = millis(); millis() - t0 < 20 && !stopping;) keepGoing("");
  }
}

// Goes slowly to the pose: first the hips or first the legs, so the motors do not all start together.
bool rampTo(const float *target, int from, int to, int ms, const char *cmd) {
  powerOn(from, to);
  float start[8];
  for (int i = from; i < to; i++) start[i] = readAngle(i);
  for (MoveClock clock;;) {
    float k = min(1.0f, clock.passed() / ms);
    for (int i = from; i < to; i++) writeAngle(i, start[i] + (target[i] - start[i]) * smooth(k));
    if (k >= 1) return true;
    server.handleClient();
    dnsServer.processNextRequest();
    updateDrive();
    delay(15);
    if (currentCommand != cmd) return false;
  }
}

void runUp(const char *cmd) {
  if (rampTo(STANDING, 0, 4, 450, cmd)) rampTo(STANDING, 4, 8, 1100, cmd);
}

// Sits down on its belly. There the motors are not needed and draw nothing: off after 0.25 s, the next order attaches
// them again. False if something interrupted it.
bool runDown(const char *cmd) {
  static const float R[8] = {90, 90, 90, 90, 90, 90, 90, 90};
  setFaceWithMode("rest", FACE_ANIM_BOOMERANG);
  if (!rampTo(R, 4, 8, 1100, cmd) || !rampTo(R, 0, 4, 450, cmd)) return false;
  for (unsigned long t0 = millis(); millis() - t0 < 250;)
    if (!keepGoing(cmd)) return false;
  currentCommand = "";
  detachMotors();
  return true;
}

bool isStanding(float margin) {
  for (int i = 0; i < 8; i++)
    if (fabsf(readAngle(i) - STANDING[i]) > margin) return false;
  return true;
}

// Before a move: stands up if it is sitting. False if the move must not start.
bool standFirst(const char *cmd, float margin = 50) {
  if (isStanding(margin)) {
    powerOn(0, 8);
    return true;
  }
  runUp(cmd);
  if (currentCommand == cmd) return true;
  // Released half way: it finishes standing up, slowly as it began.
  if (currentCommand == "" && !stopping) currentCommand = "up";
  return false;
}

// One smooth move: f fills in the angles at time t (s) and says whether to go on. Starts and ends standing.
bool runMove(const char *cmd, uint8_t mood, bool (*f)(float, float *)) {
  if (!standFirst(cmd, 2)) return false;  // after a STOP the legs can be anywhere
  setEyes(mood);
  float a[8];
  for (MoveClock clock; currentCommand == cmd;) {
    if (!f(clock.passed() / 1000, a)) break;
    for (int i = 0; i < 8; i++) writeAngle(i, a[i]);
    server.handleClient();
    dnsServer.processNextRequest();
    updateDrive();
    updateAnimatedFace();
    delay(15);
  }
  bool complete = currentCommand == cmd;
  if (complete) currentCommand = "";
  endMove();
  return complete;
}

bool stretch(float t, float *a) {  // like a cat: down at the front, then down at the back
  float d = smooth(t / 1.0f) * smooth((3.0f - t) / 0.9f), r = smooth((t - 3.1f) / 1.0f) * smooth((6.0f - t) / 0.9f);
  setPose(a, d * 4 * sinf(t * 5), r * 45, d * 48, d * 48, r * 45);
  return t < 6;
}

bool wag(float t, float *a) {  // front down and rear wagging
  float e = smooth(t / 0.6f) * smooth((4.2f - t) / 0.6f);
  setPose(a, e * 7 * sinf(t * 22), 0, e * 36, e * 36, 0);
  return t < 4.2f;
}

void runSleep() {
  if (runDown("sleep")) setEyes(EYES_SLEEPY);
}

// From finger to direction. Stick almost straight (within about 14 degrees) = straight. Going back, the steering is
// reversed as in a car: stick down and right = goes back towards the right.
// With the stick only sideways (y above -0.2) it turns on the spot towards the stick; between -0.2 and -0.45 it moves
// gradually from one mode to the other.
void steer(float &x, float &y) {
  float deadZone = 0.1f + 0.15f * fabsf(y);
  x = fabsf(x) < deadZone ? 0 : (x > 0 ? 1 : -1) * (fabsf(x) - deadZone) / (1 - deadZone);
  if (y < -0.2f) x *= 1 - 2 * min(1.0f, (-0.2f - y) / 0.25f);
}

// Continuous walk: diagonal legs move together, each hip goes back and forth without jerks, the paw is up only while it
// returns to the front.
//
// Found with a simulator made from the 3D parts, then measured on the floor with a webcam: 22 cm/s against the 14 of
// the same robot with the angles of the official walk, and less swaying. The hips swing around a point nearer to
// straight sideways, and the knee opens at the ends of the swing: the paw goes straight instead of along an arc, and
// pushes for the whole step. To turn on the spot the legs go back to the diagonal, where they turn the body more.
unsigned long walkStartMs = 0;
float walkFrom[8];  // angles at walkStartMs: the first 0.2 s go from there to the walk

// Hip in degrees from straight sideways (45 = diagonal, as when it stands), knee in degrees from straight down.
// turn: 0 straight on, 0.7 on the spot. aside: 0 straight on, 1 sideways; there the hips use all the room they have, from
// 11 to 68 degrees: with those of the turn the robot would also turn a little. Beyond 68 degrees the rear legs touch the
// frame.
void legAngles(float phase, float side, float turn, float aside, bool front, int mode, float &hip, float &knee) {
  // Millimetres: from the paw to the hip axis with the leg straight down, from the knee to the paw.
  const float ARM = longLegs ? 50.88f : 35.88f, SHIN = 47.3f, DEG = 57.29578f;
  float more = 16 * turn + 5.5f * aside, centre = min(50.0f, 34 + more), room = 68 - centre;
  float swing = constrain((23 + more) * stride[mode] * side, -room, room);
  hip = centre + swing * cosf(phase) * (front ? 1 : -1);
  float rest = ARM + SHIN * sinf((front ? 10.5f : 2.0f) / DEG);
  // How straight the paw goes: turning on the spot, and sideways, an arc is right.
  float s = 0.85f * max(0.0f, 1 - turn / 0.7f - aside);
  float reach = rest * (1 - s + s / cosf(hip / DEG)) / (1 - s + s / cosf(centre / DEG));
  knee = asinf(constrain((reach - ARM) / SHIN, 0.0f, 0.95f)) * DEG;
  knee += powf(max(0.0f, -sinf(phase - 0.2513f)), 0.6f) * lift[mode];
}

// left and right: stride on each side; +1/+1 forward, right +1 and left -1 = turns left on the spot.
// reverse goes from 0 to 1 little by little: front and rear legs swap their work.
// across: +1 walks to the right without turning. The two diagonals push opposite ways: ahead and back cancel out, what is
// left goes sideways. twist: the front pushes to the right more than the rear, so the body turns to the right.
void walkStep(float phase, float left, float right, float reverse, int mode, float across = 0, float twist = 0) {
  const int HIP[4] = {R1, L2, L1, R2}, KNEE[4] = {R3, L4, L3, R4};  // diagonal A, then B half a step later
  const float REAR = 0.2827f;                                       // the rear paws are a little ahead
  float k = smooth((millis() - walkStartMs) / 200.0f), turn = min(0.7f, fabsf(left - right) / 2);
  for (int i = 0; i < 4; i++) {
    bool front = i == 0 || i == 2;
    float push = constrain(across + (front ? twist : -twist), -1.0f, 1.0f);
    float side = constrain((i == 0 || i == 3 ? right : left) + (i < 2 ? -push : push), -1.0f, 1.0f), from = phase + (i < 2 ? 0 : PI), hip, knee, backHip, backKnee;
    legAngles(from + (front ? 0 : REAR), side, turn, fabsf(across), front, mode, hip, knee);
    legAngles(from + (front ? REAR : 0), -side, turn, fabsf(across), !front, mode, backHip, backKnee);
    hip += (backHip - hip) * reverse;
    knee += (backKnee - knee) * reverse;
    hip = 90 + (i < 2 ? hip : -hip);
    if (i < 2) knee = 180 - knee;
    writeAngle(HIP[i], walkFrom[HIP[i]] + (hip - walkFrom[HIP[i]]) * k);
    writeAngle(KNEE[i], walkFrom[KNEE[i]] + (knee - walkFrom[KNEE[i]]) * k);
  }
}

// Back to standing in 0.2 s. Not after STOP or a fall.
void softStop() {
  powerOn(0, 8);
  float from[8];
  for (int i = 0; i < 8; i++) from[i] = readAngle(i);
  for (unsigned long t0 = millis();;) {
    float k = min(1.0f, (millis() - t0) / 200.0f);
    for (int i = 0; i < 8; i++) writeAngle(i, from[i] + (STANDING[i] - from[i]) * smooth(k));
    if (k >= 1 || stopping) break;
    server.handleClient();
    dnsServer.processNextRequest();
    updateDrive();
    delay(12);
  }
}

void endMove() {
  if (stopping) return;
  softStop();
  if (!stopping) enterIdle();
}

// One round of network and face; false if the command has changed.
bool keepGoing(const char *cmd) {
  server.handleClient();
  updateDrive();
  dnsServer.processNextRequest();
  updateAnimatedFace();
  delay(5);
  return currentCommand == cmd;
}

// One stretch of road. dir = heading to keep (NAN: the starting one), fx and fy like the joystick. Ends by itself when
// done() is true.
//
// Shared by all moves: between straight and curve the legs do not jump and do not start again from
// standing still.
float phase = 0, walkX = 0, walkY = 0, walkAcross = 0, walkReverse = 0;
float acrossTwist = 0;     // learned while it goes sideways: how much twist keeps it from turning, to the right
unsigned long heldMs = 0;  // since when the legs have been still in front of an obstacle, 0 = they are not

template <typename F>
bool travel(const char *cmd, int fixedMode, float dir, bool joystick, float fx, float fy, F done, float aside = 0) {
  float &x = walkX, &y = walkY;
  unsigned long last = millis(), straightSince = 0;
  bool headingFree = false;
  if (isnan(dir)) dir = heading;
  while (keepGoing(cmd)) {
    if (done()) return true;
    unsigned long now = millis();
    float dt = min(0.05f, (now - last) / 1000.0f), tx = joystick ? driveX : fx, ty = joystick ? driveY : fy,
          across = joystick ? driveAcross : aside;
    last = now;
    lookX = tx;
    lookY = ty;
    if (joystick) steer(tx, ty);
    if (fabsf(across) < 0.1f + 0.15f * fabsf(ty)) across = 0;
    if (across) {  // both together are never more than one whole stride
      float most = max(1.0f, fabsf(across) + fabsf(ty));
      across /= most;
      ty = fabsf(ty) < 0.1f + 0.15f * fabsf(across) ? 0 : ty / most;
      lookX = across;
    }
    // Something ahead: the legs stay where they are. Ending the step would take twice the road. The stick can still turn
    // and go back; a move that goes by itself gives up after a second.
    if (frontBlocks(ty)) {
      if (!heldMs) heldMs = now;
      setEyes(EYES_SURPRISED);
      if (!joystick && now - heldMs > 1000) {
        currentCommand = "";
        heldMs = 0;
      }
      continue;
    }
    if (heldMs) {  // on from where the legs are
      heldMs = 0;
      x = y = walkAcross = walkReverse = 0;
      walkStartMs = now;
      for (int i = 0; i < 8; i++) walkFrom[i] = readAngle(i);
    }
    int mode = fixedMode >= 0 ? fixedMode : advancedStick ? 3 : gait;
    if ((roofMode || gripHolds()) && mode == 2) mode = 1;  // running with the camera is too much for the hips
    if (volts > 3 && volts < 7.0f) mode = 0;
    if (!across)
      setEyes(mode == 2 ? EYES_RUN : EYES_DRIVE);
    else if (eyeMode || currentFaceName != "crab")
      setFaceWithMode("crab", FACE_ANIM_LOOP);
    if (bodyOk && fabsf(tx) < 0.12f && (fabsf(ty) > 0.1f || across)) {  // keeps the heading with the gyroscope
      if (headingFree && !straightSince) straightSince = now;
      if (headingFree) {
        dir = heading;
        // After a curve it waits until the body stops turning, otherwise it swings back a few degrees.
        if (fabsf(turnRate) < 15 || now - straightSince > 400) headingFree = false;
      }
      tx = constrain((heading - dir) * holdAngle + turnRate * holdRate, -0.5f, 0.5f);
    } else {
      headingFree = true;
      straightSince = 0;
    }
    float k = min(1.0f, dt * 7);
    x += (tx - x) * k;
    y += (ty - y) * k;
    walkAcross += (across - walkAcross) * k;
    float rate = roofMode ? min(stepRate[mode], RATE_WITH_CAMERA) : stepRate[mode];
    if (gripHolds()) rate = min(rate, GRIP_RATE);
    phase += 2 * PI * rate * dt;
    if (phase > 2 * PI) phase -= 2 * PI;
    // Sideways the two sides cannot steer: they are already at the whole stride. Front and rear can. On the real robot the
    // front goes faster and turns it towards the side where it is going, about 10 degrees a second: it learns how much to
    // hold it back.
    float turning = across ? 0 : x, twist = 0;
    if (across) {
      if (bodyOk && !headingFree) acrossTwist = constrain(acrossTwist + tx * walkAcross * dt * 1.5f, -0.6f, 0.6f);
      twist = x + acrossTwist * walkAcross;
    }
    float left = constrain(y + turning * 0.7f, -1.0f, 1.0f), right = constrain(y - turning * 0.7f, -1.0f, 1.0f);
    walkReverse += constrain((left + right < -0.05f ? 1 : 0) - walkReverse, -dt * 5, dt * 5);  // in 0.2 s
    walkStep(phase, left, right, walkReverse, mode, walkAcross, twist);
    trackWalk(dt, left, right, rate, stride[mode], walkAcross);
  }
  return false;
}

bool getReady(const char *cmd) {
  if (!isStanding()) setEyes(EYES_DRIVE);
  if (!standFirst(cmd)) return false;
  phase = walkX = walkY = walkAcross = walkReverse = 0;
  heldMs = 0;
  walkStartMs = millis();
  for (int i = 0; i < 8; i++) walkFrom[i] = readAngle(i);
  return true;
}

void walkFor(const char *cmd, unsigned long duration, float fx, float fy, int fixedMode) {
  if (!getReady(cmd)) return;
  unsigned long t0 = millis();
  if (travel(cmd, fixedMode, NAN, !duration, fx, fy, [&]() { return duration && millis() - t0 > duration; }))
    currentCommand = "";
  endMove();
}

// Turns until the heading is the wanted one: at the pace of the run while there is a lot to turn, then slowing down. False
// if it does not get there in time or the sensor disappears.
bool turnTo(const char *cmd, float dir, unsigned long most = 9000, float close = 12, bool fast = true) {
  unsigned long t0 = millis();
  if (volts > 3 && volts < 7.0f) most = most * 11 / 5;  // travel() takes the slow steps
  while (bodyOk && millis() - t0 < most) {
    float e = dir - heading;
    if (fabsf(e) < close) return true;
    if (!travel(cmd, fast && fabsf(e) > 80 ? 2 : 1, NAN, false, e > 0 ? -constrain(e * 0.02f, 0.45f, 1.0f) : constrain(-e * 0.02f, 0.45f, 1.0f), 0,
                [&]() {
                  return !bodyOk || fabsf(dir - heading) < close || (dir - heading) * e < 0 || millis() - t0 > most ||
                         fabsf(dir - heading) < fabsf(e) * 0.5f;
                }))
      return false;
  }
  bool ok = bodyOk && fabsf(dir - heading) < close;
  if (!ok && currentCommand == cmd) currentCommand = "";
  return ok;
}

void runSpin() {
  if (!bodyOk) {
    walkFor("spin", 3600, -1, 0, 1);
    return;
  }
  if (!getReady("spin")) return;
  if (turnTo("spin", heading + 360)) currentCommand = "";
  endMove();
}

// Runs sideways to the right, to the left and back to where it was, always looking ahead.
void runCrab() {
  if (!getReady("crab")) return;
  float dir = heading;
  bool ok = true;
  for (int part = 0; part < 3 && ok; part++) {
    unsigned long t0 = millis(), most = part == 1 ? 2600 : 1300;
    ok = travel("crab", 2, dir, false, 0, 0, [&]() { return millis() - t0 > most; }, part == 1 ? -1 : 1);
  }
  if (currentCommand == "crab") currentCommand = "";
  endMove();
}

// For the compass correction: five turns, then the user puts it straight along the line it started from (message "d").
void runTurns() {
  turnsFrom = NAN;
  if (!bodyOk) showText(tr("SENSORE?", "SENSOR?"), 2);
  if (!bodyOk || !getReady("turns")) {
    if (currentCommand == "turns") currentCommand = "";
    return;
  }
  float from = heading;
  if (turnTo("turns", from + FIVE_TURNS, 60000, 5, false)) {
    turnsFrom = from;
    currentCommand = "";
  }
  endMove();
}

void runSquare() {  // four sides of 2 s and four corners of 90 degrees, ends about where it started
  if (!bodyOk) {
    currentCommand = motorsOn() && !isStanding(2) ? "up" : "";  // it can have interrupted Stand up or Sit down
    showText(tr("SENSORE?", "SENSOR?"), 2);
    return;
  }
  if (!getReady("square")) return;
  float dir = heading;
  bool ok = true;
  for (int i = 0; i < 4 && ok; i++) {
    unsigned long t0 = millis();
    ok = travel("square", 1, dir, false, 0, 1, [&]() { return !bodyOk || millis() - t0 > 2000; });
    if (ok) {
      dir += 90;
      ok = turnTo("square", dir);  // false without the sensor
    }
  }
  if (currentCommand == "square") currentCommand = "";
  endMove();
  if (stopping || currentCommand != "") return;
  if (ok) setEyes(EYES_HAPPY);
  if (!bodyOk) showText(tr("SENSORE?", "SENSOR?"), 2);
}

// Keeps the body flat on a floor that is not (level.h), until another order arrives. After 5 minutes it stops by
// itself: with the knees bent the motors work all the time. The first time after power-on it nods, to learn where its
// nose is. Flat is how it was resting before its first order.
Level level;

void setKnees(const float *k) {  // degrees from the straight leg: front right, front left, rear right, rear left
  writeAngle(R3, 180 - k[0]);
  writeAngle(L3, k[1]);
  writeAngle(R4, k[2]);
  writeAngle(L4, 180 - k[3]);
}

bool learnFront(float *knee) {
  float flat[3], low[3];
  bool noseDown = false;
  for (int i = 0; i < 3; i++) flat[i] = upFast[i];
  for (MoveClock clock; keepGoing("level") && bodyOk;) {
    float t = clock.passed() / 1000;
    if (t < 1.45f)
      for (int i = 0; i < 3; i++) low[i] = upFast[i];
    noseDown = noseDown || t < 1.45f;
    float nose = t < 1.45f ? smooth(t / 0.5f) : 1 - smooth((t - 1.45f) / 0.5f);
    knee[0] = knee[1] = 55 * nose;
    knee[2] = knee[3] = t < 1.45f ? 0 : 55 * (1 - nose);
    setKnees(knee);
    if (t < 2.9f) continue;
    // From nose down to nose up is about twice the way that it did first, the other way round. If not, a hand is moving
    // it: with a wrong front it would lean more and more instead of less.
    float way[3], wrong = 0, all = 0;
    for (int i = 0; i < 3; i++) {
      way[i] = upFast[i] - low[i];
      float o = way[i] + 2 * (low[i] - flat[i]);
      wrong += o * o;
      all += way[i] * way[i];
    }
    return noseDown && wrong < 0.25f * all && level.setFront(way, upStart);
  }
  return false;
}

void runLevel() {
  leanNose = leanSide = 0;
  if (!standFirst("level", 2)) return;
  float knee[4] = {0, 0, 0, 0}, wanted[4];
  setEyes(EYES_DRIVE);
  if (level.known() || learnFront(knee)) {
    level.reset();
    unsigned long start = millis(), last = start;
    while (keepGoing("level") && bodyOk && millis() - start < 300000) {
      unsigned long now = millis();
      float dt = min(0.05f, (now - last) / 1000.0f);
      last = now;
      level.step(upFast, leanNose, leanSide, dt, wanted);
      for (int i = 0; i < 4; i++) knee[i] += constrain(wanted[i] - knee[i], -150 * dt, 150 * dt);
      setKnees(knee);
    }
  }
  bool blind = !bodyOk || !level.known();
  if (level.off > 0.05f) level.forget();  // it did not get there: the next time it nods again
  bool ended = currentCommand == "level";
  if (ended) currentCommand = "";
  endMove();
  if (ended && blind && !stopping) showText(tr("SENSORE?", "SENSOR?"), 2);
}

// Back to the start of the map (place.h), around the obstacles that the PC has put on it, then it turns as it was at
// the start. It gets as near as the estimate is good. STOP, the stick, any other order or a fall end it like every
// move.
void runHome() {
  if (!bodyOk || !placeSure) {
    currentCommand = motorsOn() && !isStanding(2) ? "up" : "";  // it can have interrupted Stand up or Sit down
    showText(bodyOk ? tr("DOVE SONO?", "WHERE AM I?") : tr("SENSORE?", "SENSOR?"), bodyOk ? 1 : 2);
    return;
  }
  if (!getReady("home")) return;
  unsigned long t0 = millis();
  auto lost = [&]() { return !bodyOk || !placeSure || millis() - t0 > 100000; };
  bool ok = true, closed = false;
  auto far = []() { return hypotf(placeX, placeY); };
  // Until it is there and looks the right way: a correction from the PC can arrive during the last turn too.
  for (int legs = 0; ok && legs < 40; legs++) {
    if (far() <= (legs ? 10 : 5)) {
      if (fabsf(placeDirection()) < 8) break;
      ok = turnTo("home", heading - wrapDegrees(placeDirection()), 12000, 5) && !lost();
      continue;
    }
    float x, y;
    unsigned map = mapNumber;
    closed = !nextPoint(x, y);
    if (closed) break;
    // Directions on the map, the nearest turn: ahead is (-sin, cos).
    auto towards = [&]() { return atan2f(placeX - x, y - placeY) * 180 / PI; };
    float way = towards(), dir = heading + wrapDegrees(way - placeDirection()), zero = startHeading;
    ok = turnTo("home", dir, 12000);
    if (!ok) break;
    auto arrived = [&]() {
      if (map != mapNumber) {  // the PC has put or taken away an obstacle
        float nx, ny;
        map = mapNumber;
        if (!nextPoint(nx, ny) || hypotf(nx - x, ny - y) > 5) return true;
      }
      float dx = x - placeX, dy = y - placeY, a = way * PI / 180;
      // Beside the point, or the way has changed (a push, a correction from the PC): it aims again.
      return lost() || dy * cosf(a) - dx * sinf(a) < 2 || fabsf(startHeading - zero) > 5 ||
             (hypotf(dx, dy) > 15 && fabsf(wrapDegrees(towards() - way)) > 15);
    };
    ok = travel("home", 1, dir, false, 0, 1, arrived) && !lost();
  }
  bool there = ok && !closed && hypotf(placeX, placeY) < 10;
  if (currentCommand == "home") currentCommand = "";
  endMove();
  if (stopping || currentCommand != "") return;
  if (there) setEyes(EYES_HAPPY);
  if (closed) showText(tr("CHIUSO?", "NO WAY?"), 2);
  if (!bodyOk) showText(tr("SENSORE?", "SENSOR?"), 2);
}

// Goes to the pose in 0.4 s and holds it.
bool holdPose(const char *cmd, const float *a, int ms, float tremble) {
  float from[8];
  for (int i = 0; i < 8; i++) from[i] = readAngle(i);
  for (unsigned long t0 = millis(); (long)(millis() - t0) < ms;) {
    float k = smooth((millis() - t0) / 400.0f), q = tremble * sinf((millis() - t0) * 0.06f) * k;
    for (int i = 0; i < 8; i++) writeAngle(i, from[i] + (a[i] - from[i]) * k + (i < 4 ? q : 0));
    if (!keepGoing(cmd)) return false;
  }
  return true;
}

void runRace() {  // ready (front down), set (rear up, trembling), go (2 s of running)
  float a[8];
  if (!standFirst("race")) return;
  showText(tr("PRONTI", "READY"), 3);
  setPose(a, 0, 26, 44, 44, 26);
  bool ok = holdPose("race", a, 1300, 0);
  if (ok) {
    showText(tr("PARTENZA", "SET"), 2);
    setPose(a, 0, 0, 58, 58, 0);
    a[R2] -= 14;
    a[L2] += 14;
    ok = holdPose("race", a, 1300, 2.0f);
  }
  if (ok) {
    showText(tr("VIA!", "GO!"), 5);
    setPose(a, 0, 0, 0, 0, 0);
    ok = holdPose("race", a, 160, 0);
  }
  if (ok)
    walkFor("race", 2200, 0, 1, 2);
  else
    endMove();
}

bool boxingMove(float t, float *a) {
  return boxing(t, a, &boxerForced);
}

void runBoxing() {
  boxerForced = 1;
  runMove("box", EYES_BOXER, boxingMove);
  boxerForced = -1;
}

// Resting face for the chosen theme; true if this function took care of it.
bool themeRestFace(const String &n) {
  if (theme != 1 || !(n == "rest" || n == "idle" || n == "idle_blink" || n == "default")) return false;
  if (eyeMode != EYES_BOXER) setEyes(EYES_BOXER);
  currentFaceName = n;
  return true;
}

#include "servo-pwm.h"
#include "tail.h"
#include "life.h"
#include "pan.h"
#include "grip.h"

bool runDriveCommand(const String &c) {  // true if the command belongs to this file
  if (c == "drive")
    walkFor("drive", 0, 0, 0, -1);
  else if (c == "spin")
    runSpin();
  else if (c == "square")
    runSquare();
  else if (c == "crab")
    runCrab();
  else if (c == "turns")
    runTurns();
  else if (c == "home")
    runHome();
  else if (c == "level")
    runLevel();
  else if (c == "race")
    runRace();
  else if (c == "up") {
    runUp("up");
    if (currentCommand == "up") {
      currentCommand = "";
      enterIdle();
    }
  } else if (c == "down")
    runDown("down");
  else if (c == "sleep")
    runSleep();
  else if (c == "stretch")
    runMove("stretch", EYES_SLEEPY, stretch);
  else if (c == "wave")
    runMove("wave", EYES_HAPPY, waveHello);
  else if (c == "box")
    runBoxing();
  else if (c == "getup")
    runGetUp();
  else if (c == "pick")
    runPick();
  else if (c == "place")
    runPlace();
  else if (c == "alone")
    runAlone();
  else if (c == "demo")
    runDemo();
  else if (c == "wag")
    runMove("wag", EYES_HAPPY, wag);
  else
    return false;
  return true;
}

void startDrive() {
  startNumber = mapNumber = 1 + esp_random() % 1000000;
  // Original page: Wi-Fi, settings, motors one by one.
  server.on("/advanced", []() { sendPage(index_html); });
  server.on("/drive", handleRoot);
  theme = prefs.getInt("theme", 0);
  tailMode = constrain(prefs.getInt("tail", 0), 0, 2);
  lifeMode = constrain(prefs.getInt("life", 0), 0, 2);
  roofMode = constrain(prefs.getInt("roof", 0), 0, 1);
  gripMode = constrain(prefs.getInt("grip", 0), 0, 1);
  longLegs = constrain(prefs.getInt("legs", 0), 0, 1);
  frontMode = constrain(prefs.getInt("front", 1), 0, 1);
  language = prefs.getInt("lang", 0);
  pin = prefs.getString("pin", "");
  setScreenLight(prefs.getInt("light", 2), false);
  startBody();
  frontBegin();
  whUsed = prefs.getFloat("wh", -1);
  batteryScale = prefs.getFloat("kbat", 0);
  setupBattery();
  compassScale = prefs.getFloat("compass", 1);
  // What the screen shows now, 128 x 64 dots.
  server.on("/screen", []() {
    // The scrolling line can hold the password of the robot's own Wi-Fi: only who has the robot in front of them reads it.
    if (showingWifiInfo)
      server.send(409, "text/plain", "not now: the screen shows the Wi-Fi");
    else
      server.send_P(200, "application/octet-stream", (const char *)display.getBuffer(), 1024);
  });
  server.on("/body", []() {
    char b[420];
    snprintf(b, sizeof b,
             "{\"sensor\":%s,\"heading\":%.1f,\"compass\":%.3f,\"deg_per_s\":%.1f,\"tilt\":%.1f,\"shake\":%.2f,"
             "\"volt\":%.2f,\"wh_used\":%.2f,\"low_power\":%s,\"mhz\":%d,\"motors_on\":%s,\"pan\":%.0f,\"pan_on\":%s,\"front\":%d,\"front_sensor\":\"%s\",\"kept\":%s,\"stops\":%u}",
             bodyOk ? "true" : "false", heading, compassScale, turnRate, tilt, shake, volts, whUsed,
             lowPower ? "true" : "false", (int)getCpuFrequencyMhz(), motorsOn() ? "true" : "false",
             panAngle, panOn ? "true" : "false", frontMm, frontName(), programKept ? "true" : "false", stops);
    server.send(200, "application/json", b);
  });
  server.on("/map.js", []() {
    server.sendHeader("Cache-Control", "no-store");
    server.send_P(200, "text/javascript; charset=utf-8", map_js);
  });
  server.on("/map", []() { server.send(200, "application/json", mapJson()); });
  // Joystick: refuses pages of other sites.
  ws.onValidateHttpHeader([](String n, String v) { return !n.equalsIgnoreCase("Origin") || isOurPage(v); }, nullptr, 0);
  ws.begin();
  // A phone that has vanished is dropped after 3 to 5 s, before the news for it pile up and block the program for 10 s.
  ws.enableHeartbeat(2000, 1500, 2);
  ws.onEvent(onDriveMessage);
}

void sendNews();

// One round of network, sensor and safety checks. The moves call it at every step.
void updateDrive() {
  ws.loop();
  while (moveRunning && Serial.available()) readSerial();  // STOP from the cable
  // Joystick silent for 0.7 s: Wi-Fi lost, or phone in a pocket.
  if (currentCommand == "drive" && millis() - lastDriveMs > 700) releaseRobot();
  // Moves that would never end by themselves, started by a web request or the cable: 2 minutes. Those started by a
  // phone end when it leaves.
  if (driver < 0 && (currentCommand == "dance" || currentCommand == "square") && millis() - motionMs > 120000)
    releaseRobot();
  bool sensorWasOk = bodyOk;
  readBody();
  // A sensor that goes silent while the robot is lying on its side is a fall too: it has pulled off the wire.
  if ((hasFallen() || (sensorWasOk && !bodyOk && max(tilt, lastTilt) >= 55)) && !fallLock && currentCommand != "getup" &&
      (currentCommand != "" || motorsOn())) {
    fallLock = true;
    stopRobot();
  }
  // Standing still for 5 minutes without orders (half a minute with the camera, that weighs on the knees): the motors go
  // off where they are, without any movement.
  if (moveRunning)
    activeMs = millis();
  else if (motorsOn() && millis() - activeMs > (roofMode ? 30000 : 300000))
    detachMotors();
  readBattery();
  estimateBattery();
  checkLowPower();
  if (lowPower && currentCommand == "") delay(15);
  // Picked up or bumped: only the face reacts, never the motors.
  static unsigned long surprisedMs = 0;
  if (currentCommand == "" && !moveRunning && bodyOk && shake > (lifeMode && screenOff ? 0.25f : 0.45f) && !surprisedMs && (raccoonOn || eyeMode) &&
      eyeMode != EYES_TEXT && eyeMode != EYES_BOXER) {
    surprisedMs = millis();
    if (lifeMode) wakeUp();  // a touch: awake for another five minutes
    exitIdle();
    setEyes(EYES_SURPRISED);
  }
  if (surprisedMs && millis() - surprisedMs > 3000) {
    surprisedMs = 0;
    if (eyeMode == EYES_SURPRISED) enterIdle();
  }
  checkFront();
  checkTail();
  checkLife();
  checkPan();
  checkGrip();
  keepProgram();
  checkPlace();
  updateWifiSetup();  // here and not in loop(): the network must come back during a long move too
  sendNews();
  // The program was stuck for a while in the middle of a move (a phone that vanished, for example): the legs would jump
  // to where the move should be by now. Or just before or after the order: by now there can be a hand near the legs.
  // With nothing to stop the number changes all the same: the orders still waiting were given before.
  if (millis() - lastPollMs > 1500) {
    if (moveRunning || currentCommand != "")
      stopRobot();
    else
      stops++;
  }
  lastPollMs = millis();
}

// Once a second, news to the connected phones; four times a second while the robot moves on the map; at once after a
// STOP, and when a phone arrives.
void sendNews() {
  static unsigned long t = 0;
  static unsigned told = 0;
  unsigned long wait = millis() - t;
  if (!newsNow && stops == told && wait < (lowPower ? 5000 : 1000) && (wait < 250 || lowPower || !placeChanged()))
    return;
  t = millis();
  told = stops;
  newsNow = false;
  if (ws.connectedClients() > 0) {
    // The volts are cut and not rounded: 6.98 must not become 7.0, the page warns below 7.
    String s = currentCommand + "|" + String(WiFi.RSSI()) + "|" + String(gait) + "|" + String(light) + "|" +
               (volts > 3     ? String(batteryPercent())
                : whUsed >= 0 ? String((int)constrain(100 - whUsed / BATTERY_WH * 100, 0.0f, 100.0f))
                              : String("-1")) +
               "|" + String(floorf(volts * 100) / 100, 2) + "|" + String(lowPower ? 1 : 0) + "|" + String(theme) + "|" +
               String(language) + "|" + String(pin.length() ? 1 : 0) + "|" + String(stops) + placeNews() + "|" + String(tailMode) +
               "|" + String(lifeMode) + "|" + String((int)lroundf(panGoal)) + "|" + String(panOn ? 1 : 0) + "|" + String(roofMode) +
               "|" + String(frontState()) + "|" + String(gripState()) + "|" + String(longLegs);
    ws.broadcastTXT(s);
  }
}
