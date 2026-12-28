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
unsigned long lastDriveMs = 0;
int light = 2;         // screen: 0 off, 1 low, 2 medium, 3 high
int theme = 0;         // resting face: 0 raccoon, 1 boxing raccoon
int boxerForced = -1;  // drawing of boxer.h chosen by the running move; -1 = normal animation
int gait = 1;          // 0 slow, 1 walk, 2 run; 3 is the walk of the advanced page
// Steps per second, stride length, degrees of lift: slow, walk, run, advanced page (its speed is a setting there).
float stepRate[4] = {0.8f, 1.7f, 2.8f, 1.4f}, stride[4] = {1, 1, 1, 1}, lift[4] = {42, 42, 42, 42};
// What those steps give on the floor, for the map: steps per second -> cm/s ahead and backwards with the whole stride.
// Measured with the webcam on 28 December 2026. Whoever changes walkStep() measures them again.
const float ROAD[][3] = {{0, 0, 0}, {0.8f, 7.0f, 7.0f}, {1.7f, 15.3f, 14.2f}, {2.8f, 22.3f, 20.5f},
                         {3.2f, 25.5f, 23.5f}};  // the last one is a guess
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
    "point pushup bow cute freaky worm shake shrug dead crab turns ";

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

bool startCommand(const String &c, int who) {
  if (!startMotion(who)) return false;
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

// x and y from -1 to 1; both zero = finger still down, but in the centre.
void moveStick(uint8_t n, float x, float y, bool advanced) {
  if (millis() - stickMs[n] > STICK_FORGOTTEN_MS) stickBlocked[n] = false;
  stickMs[n] = millis();
  if (stickBlocked[n]) return;
  if (!x && !y) {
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
  lastDriveMs = millis();
  if (currentCommand != "drive") {
    currentCommand = "drive";
    exitIdle();
  }
}

bool pinOk[WEBSOCKETS_SERVER_CLIENT_MAX] = {};  // phones that already gave the PIN
bool newsNow = false;  // a phone has just arrived: it needs the number of STOPs before its first touch

void onDriveMessage(uint8_t n, WStype_t type, uint8_t *data, size_t length) {
  if (type == WStype_CONNECTED) {
    ws.clearMissedAnswers(n);
    newsNow = true;
    pinOk[n] = false;
    if (ws.needsPin(n)) ws.sendTXT(n, "#1");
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
  if (data[0] == 'n') {  // n 1234: the phone sends the PIN, or the update password, which can be long
    pinOk[n] = needed && length > 2 && checkKey(String((const char *)data + 2, length - 2));
    ws.sendTXT(n, !needed || pinOk[n] ? "#0" : tooManyErrors() ? "#3" : "#2");
    return;
  }
  if (length > 40) return;
  char m[44] = {};
  memcpy(m, data, length);
  if (needed && !pinOk[n]) {  // nothing else works without the PIN
    ws.sendTXT(n, "#1");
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
  // g x y stops: joystick; the third number, see stops above, can be missing. a x y stops: arrow of the advanced page.
  if (m[0] == 'g' || m[0] == 'a') {
    float x, y;
    unsigned known = stops;
    int numbers = sscanf(m + 1, "%f %f %u", &x, &y, &known);
    if (numbers >= (m[0] == 'a' ? 3 : 2) && isfinite(x) && isfinite(y) && known == stops)
      moveStick(n, x, y, m[0] == 'a');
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
// turn: 0 straight on, 0.7 on the spot. Beyond 68 degrees the rear legs touch the frame.
void legAngles(float phase, float side, float turn, bool front, int mode, float &hip, float &knee) {
  // Millimetres: from the paw to the hip axis with the leg straight down, from the knee to the paw.
  const float ARM = 35.88f, SHIN = 47.3f, DEG = 57.29578f;
  float centre = 34 + 16 * turn, room = 68 - centre;
  float swing = constrain((23 + 16 * turn) * stride[mode] * side, -room, room);
  hip = centre + swing * cosf(phase) * (front ? 1 : -1);
  float rest = ARM + SHIN * sinf((front ? 10.5f : 2.0f) / DEG);
  float s = 0.85f * (1 - turn / 0.7f);  // how straight the paw goes: turning on the spot an arc is right
  float reach = rest * (1 - s + s / cosf(hip / DEG)) / (1 - s + s / cosf(centre / DEG));
  knee = asinf(constrain((reach - ARM) / SHIN, 0.0f, 0.95f)) * DEG;
  knee += powf(max(0.0f, -sinf(phase - 0.2513f)), 0.6f) * lift[mode];
}

// left and right: stride on each side; +1/+1 forward, right +1 and left -1 = turns left on the spot.
// reverse goes from 0 to 1 little by little: front and rear legs swap their work.
void walkStep(float phase, float left, float right, float reverse, int mode) {
  const int HIP[4] = {R1, L2, L1, R2}, KNEE[4] = {R3, L4, L3, R4};  // diagonal A, then B half a step later
  const float REAR = 0.2827f;                                       // the rear paws are a little ahead
  float k = smooth((millis() - walkStartMs) / 200.0f), turn = min(0.7f, fabsf(left - right) / 2);
  for (int i = 0; i < 4; i++) {
    bool front = i == 0 || i == 2;
    float side = i == 0 || i == 3 ? right : left, from = phase + (i < 2 ? 0 : PI), hip, knee, backHip, backKnee;
    legAngles(from + (front ? 0 : REAR), side, turn, front, mode, hip, knee);
    legAngles(from + (front ? REAR : 0), -side, turn, !front, mode, backHip, backKnee);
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
float phase = 0, walkX = 0, walkY = 0, walkReverse = 0;

template <typename F>
bool travel(const char *cmd, int fixedMode, float dir, bool joystick, float fx, float fy, F done) {
  float &x = walkX, &y = walkY;
  unsigned long last = millis(), straightSince = 0;
  bool headingFree = false;
  if (isnan(dir)) dir = heading;
  while (keepGoing(cmd)) {
    if (done()) return true;
    unsigned long now = millis();
    float dt = min(0.05f, (now - last) / 1000.0f), tx = joystick ? driveX : fx, ty = joystick ? driveY : fy;
    last = now;
    lookX = tx;
    lookY = ty;
    if (joystick) steer(tx, ty);
    int mode = fixedMode >= 0 ? fixedMode : advancedStick ? 3 : gait;
    if (volts > 3 && volts < 7.0f) mode = 0;
    setEyes(mode == 2 ? EYES_RUN : EYES_DRIVE);
    if (bodyOk && fabsf(tx) < 0.12f && fabsf(ty) > 0.1f) {  // keeps the heading with the gyroscope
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
    phase += 2 * PI * stepRate[mode] * dt;
    if (phase > 2 * PI) phase -= 2 * PI;
    float left = constrain(y + x * 0.7f, -1.0f, 1.0f), right = constrain(y - x * 0.7f, -1.0f, 1.0f);
    walkReverse += constrain((left + right < -0.05f ? 1 : 0) - walkReverse, -dt * 5, dt * 5);  // in 0.2 s
    walkStep(phase, left, right, walkReverse, mode);
    trackWalk(dt, left, right, stepRate[mode], stride[mode]);
  }
  return false;
}

bool getReady(const char *cmd) {
  if (!isStanding()) setEyes(EYES_DRIVE);
  if (!standFirst(cmd)) return false;
  phase = walkX = walkY = walkReverse = 0;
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

// Turns until the heading is the wanted one, slowing down at the end. False if it does not get there in time or the
// sensor disappears.
bool turnTo(const char *cmd, float dir, unsigned long most = 9000, float close = 12) {
  unsigned long t0 = millis();
  if (volts > 3 && volts < 7.0f) most = most * 11 / 5;  // travel() takes the slow steps
  while (bodyOk && millis() - t0 < most) {
    float e = dir - heading;
    if (fabsf(e) < close) return true;
    if (!travel(cmd, 1, NAN, false, e > 0 ? -constrain(e * 0.02f, 0.45f, 1.0f) : constrain(-e * 0.02f, 0.45f, 1.0f), 0,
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

// For the compass correction: five turns, then the user puts it straight along the line it started from (message "d").
void runTurns() {
  turnsFrom = NAN;
  if (!bodyOk) showText(tr("SENSORE?", "SENSOR?"), 2);
  if (!bodyOk || !getReady("turns")) {
    if (currentCommand == "turns") currentCommand = "";
    return;
  }
  float from = heading;
  if (turnTo("turns", from + FIVE_TURNS, 60000, 5)) {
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

bool runDriveCommand(const String &c) {  // true if the command belongs to this file
  if (c == "drive")
    walkFor("drive", 0, 0, 0, -1);
  else if (c == "spin")
    runSpin();
  else if (c == "square")
    runSquare();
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
  else if (c == "wag")
    runMove("wag", EYES_HAPPY, wag);
  else
    return false;
  return true;
}

const char drive_html[] PROGMEM =
    R"HTML(<!DOCTYPE html>
<html lang="en">
<head>
<meta charset="utf-8">
<title>Sesame</title>
<meta name="viewport" content="width=device-width,initial-scale=1,maximum-scale=1,user-scalable=no,viewport-fit=cover">
<meta name="apple-mobile-web-app-capable" content="yes">
<meta name="mobile-web-app-capable" content="yes">
<meta name="theme-color" content="#14181d">
<style>
:root { --background: #14181d; --panel: #1d232b; --button: #28303a; --pressed: #3d4957; --accent: #f0a63a }
:root.boxer { --background: #1c0f12; --panel: #2a171b; --button: #40242a; --pressed: #5a343c; --accent: #ffd23f }

* {
  box-sizing: border-box;
  -webkit-tap-highlight-color: transparent;
  -webkit-user-select: none;
  user-select: none;
  -webkit-touch-callout: none;
}
html { height: 100% }
html, body {
  margin: 0;
  background: var(--background);
  color: #e9edf1;
  font: 600 17px -apple-system, system-ui, sans-serif;
  overscroll-behavior: none;
}
body {
  display: flex;
  flex-direction: column;
  gap: 14px;
  padding: max(14px, env(safe-area-inset-top)) 16px max(16px, env(safe-area-inset-bottom));
  min-height: 100%;
  max-width: 560px;
  margin: auto;
}
h2 { margin: 6px 0 -6px; font-size: 15px; color: #98a4b0; font-weight: 600 }
p { margin: -4px 0 0; font-size: 14px; font-weight: 500; color: #98a4b0 }
a { color: #98a4b0; text-align: center; padding: 10px; font-size: 15px }
button {
  font: inherit;
  color: #e9edf1;
  background: var(--button);
  border: 0;
  border-radius: 12px;
  min-height: 52px;
  padding: 0 8px;
  touch-action: manipulation;
}
button:active { background: var(--pressed) }
input {
  font: inherit;
  color: #e9edf1;
  background: var(--panel);
  border: 1px solid #38434f;
  border-radius: 12px;
  min-height: 52px;
  padding: 0 14px;
  min-width: 0;
  width: 100%;
  -webkit-user-select: text;
  user-select: text;
}

/* Top line: connection dot, what the robot is doing, battery, Wi-Fi */
#status { display: flex; align-items: center; gap: 9px; font-size: 16px; height: 40px; line-height: 20px }
#status i { width: 12px; height: 12px; border-radius: 50%; background: #e2574c }
#status.ok i { background: #3fbf6f }
#statusText { min-width: 0 }
#battery, #signal { margin-left: auto; white-space: nowrap }
#battery.low { color: var(--accent) }
#battery.empty { color: #e2574c }
#battery[hidden] { display: none }
#battery:not([hidden]) + #signal { margin-left: 12px }
#signal { color: #98a4b0; font-weight: 500 }
@media (max-width: 350px) { #status { gap: 6px; font-size: 13px } }

/* Two equal columns */
.row { display: grid; grid-template-columns: 1fr 1fr; gap: 10px }

/* One choice out of two, three or four */
.choice {
  display: grid;
  grid-template-columns: repeat(3, 1fr);
  background: var(--panel);
  border-radius: 12px;
  padding: 4px;
}
.choice.two { grid-template-columns: 1fr 1fr }
.choice.four { grid-template-columns: repeat(4, 1fr) }
.choice button { background: none; min-height: 46px; border-radius: 9px; color: #98a4b0 }
.choice .on { background: var(--accent); color: #14181d }

/* Moves and faces */
.grid { display: grid; grid-template-columns: repeat(3, 1fr); gap: 8px }
.grid button { min-height: 48px; font-size: 15px; padding: 0 4px }
.grid .wide { grid-column: 1 / -1; background: var(--accent); color: #14181d }

.stop { background: #c8372d; font-size: 22px; min-height: 64px; letter-spacing: .04em }
.stop:active { background: #e2574c }
/* Always in view, also far down among the moves. On a phone lying on its side it has its own column. */
#stop {
  position: sticky; z-index: 5; top: max(8px, env(safe-area-inset-top)); bottom: max(8px, env(safe-area-inset-bottom))
}
@media (orientation: landscape) and (max-height: 500px) and (min-width: 560px) {
  body { max-width: 700px; padding-right: 150px }
  #stop { position: fixed; right: max(12px, env(safe-area-inset-right)); width: 126px }
}

#joystick {
  position: relative;
  flex: 1 0 auto;
  width: min(84vw, 40vh, 360px);
  aspect-ratio: 1;
  margin: auto;
  border-radius: 50%;
  background: var(--panel);
  border: 2px solid #38434f;
  touch-action: none;
}
#joystick b {
  position: absolute;
  color: #6d7b89;
  font-size: 15px;
  transform: translate(-50%, -50%);
  pointer-events: none;
}
#knob {
  position: absolute;
  left: 50%;
  top: 50%;
  width: 36%;
  height: 36%;
  margin: -18% 0 0 -18%;
  border-radius: 50%;
  background: var(--accent);
  pointer-events: none;
}

/* The map: drawn by map-page.h */
#map { position: relative; height: 190px; flex: none; border-radius: 12px; background: var(--panel); overflow: hidden }
#mapView { display: block; width: 100%; height: 100%; touch-action: pan-y }
#mapText {
  position: absolute; left: 12px; right: 12px; bottom: 7px;
  font-size: 13px; line-height: 17px; font-weight: 500; color: #98a4b0; pointer-events: none;
}
#mapText.lost { color: var(--accent) }
button:disabled { opacity: .45 }

/* PIN screen, on top of everything */
#pinScreen {
  position: fixed;
  inset: 0;
  z-index: 9;
  background: var(--background);
  display: flex;
  flex-direction: column;
  overflow: auto;
  gap: 14px;
  padding: 28px;
}
/* In the middle; when the keyboard leaves little room it starts from STOP and scrolls */
#pinStop { margin-top: auto }
#pinError { margin-bottom: auto }
#pinScreen[hidden] { display: none }
#pinScreen input { text-align: center; font-size: 24px }
#pinError { min-height: 22px; color: #ff8a80; text-align: center }
</style>
</head>
<body>
<div id="pinScreen" hidden>
  <button id="pinStop" class="stop">STOP</button>
  <h2>Robot PIN</h2>
  <input id="pinInput" type="password" inputmode="numeric" autocomplete="off">
  <button id="pinEnter">Enter</button>
  <a id="pinForgot" href="#">I forgot the PIN: use the main password</a>
  <div id="pinError"></div>
</div>

<div id="status">
  <i></i>
  <span id="statusText">Connecting...</span>
  <span id="battery" hidden></span>
  <span id="signal"></span>
</div>
<div class="row">
  <button data-command="p up">Stand up</button>
  <button data-command="p down">Sit down</button>
</div>
<div id="joystick">
  <b style="left:50%;top:9%">forward</b>
  <b style="left:50%;top:91%">back</b>
  <b style="left:13%;top:50%">turn</b>
  <b style="left:87%;top:50%">turn</b>
  <div id="knob"></div>
</div>
<div class="choice">
  <button data-gait="0">Slow</button>
  <button data-gait="1" class="on">Walk</button>
  <button data-gait="2">Run</button>
</div>
<button id="stop" class="stop">STOP</button>

<div id="map">
  <canvas id="mapView"></canvas>
  <span id="mapText"></span>
</div>
<div class="row">
  <button id="goHome" data-command="p home">Back to the start</button>
  <button data-command="h">Start from here</button>
</div>

<h2>Theme</h2>
<div class="choice two">
  <button data-theme="0">Raccoon</button>
  <button data-theme="1">Boxer</button>
</div>
<h2>Language</h2>
<div class="choice two">
  <button data-language="0">Italiano</button>
  <button data-language="1">English</button>
</div>
<h2>PIN away from home</h2>
<div class="row">
  <input id="newPin" inputmode="numeric" maxlength="4" autocomplete="off">
  <button id="savePin"></button>
</div>
<p>Phones on your saved home Wi-Fi are not asked for it.</p>
<h2>Screen brightness</h2>
<div class="choice four">
  <button data-light="0">Off</button>
  <button data-light="1">Low</button>
  <button data-light="2">Medium</button>
  <button data-light="3">High</button>
</div>
<div class="row">
  <button data-command="z">Low power</button>
  <button data-command="c">Battery charged</button>
</div>
<h2>Compass</h2>
<p>To do once: put the robot along a line of the floor and make it turn.</p>
<div class="row">
  <button data-command="p turns">Turn 5 times</button>
  <button data-command="d">It is straight</button>
</div>
<p>If it ends askew, straighten it with the joystick. Then press the second button.</p>

<h2>Moves</h2>
<div class="grid">
  <button class="wide" data-command="p level">Keep level</button>
  <button class="wide" data-command="p race">Ready, set, go!</button>
  <button class="wide" data-command="p box">Boxing</button>
  <button data-command="p wag">Wag</button>
  <button data-command="p stretch">Stretch</button>
  <button data-command="p spin">Spin</button>
  <button data-command="p square">Square</button>
  <button data-command="p sleep">Sleep</button>
  <button data-command="p wave">Wave</button>
  <button data-command="p dance">Dance</button>
  <button data-command="p bow">Bow</button>
  <button data-command="p point">Point</button>
  <button data-command="p pushup">Push-ups</button>
  <button data-command="p shake">Shake</button>
  <button data-command="p cute">Cute</button>
  <button data-command="p shrug">Shrug</button>
  <button data-command="p swim">Swim</button>
  <button data-command="p worm">Worm</button>
  <button data-command="p crab">Crab</button>
</div>
<h2>Faces</h2>
<div class="grid">
  <button data-command="f happy">Happy</button>
  <button data-command="f love">Love</button>
  <button data-command="f surprised">Surprised</button>
  <button data-command="f sad">Sad</button>
  <button data-command="f angry">Angry</button>
  <button data-command="f sleepy">Sleepy</button>
  <button data-command="f curious">Curious</button>
  <button data-command="f wink">Wink</button>
  <button data-command="f confused">Confused</button>
  <button data-command="f normal">Normal</button>
</div>
<a href="/advanced">Advanced settings and Wi-Fi</a>

<script>
const $ = id => document.getElementById(id);

// ---- Language ----
// The page is written in English; this table has the Italian for every text of the HTML.
const ITALIAN = {
  'Robot PIN': 'PIN del robot',
  'Enter': 'Entra',
  'I forgot the PIN: use the main password': 'Ho dimenticato il PIN: uso la password principale',
  'Stand up': 'Alzati',
  'Sit down': 'Siediti',
  'forward': 'avanti',
  'back': 'indietro',
  'turn': 'gira',
  'Back to the start': 'Torna alla partenza',
  'Start from here': 'Parti da qui',
  'Slow': 'Piano',
  'Walk': 'Camminata',
  'Run': 'Corsa',
  'Theme': 'Tema',
  'Raccoon': 'Procione',
  'Boxer': 'Pugile',
  'Language': 'Lingua',
  'PIN away from home': 'PIN fuori casa',
  'Phones on your saved home Wi-Fi are not asked for it.': 'Non si chiede ai telefoni sul Wi-Fi di casa salvato.',
  'Screen brightness': 'Luce dello schermo',
  'Off': 'Spento',
  'Low': 'Bassa',
  'Medium': 'Media',
  'High': 'Forte',
  'Low power': 'Risparmio',
  'Battery charged': 'Batteria carica',
  'Compass': 'Bussola',
  'To do once: put the robot along a line of the floor and make it turn.':
    'Da fare una volta: metti il robot lungo una fuga del pavimento e fallo girare.',
  'If it ends askew, straighten it with the joystick. Then press the second button.':
    'Se finisce storto, raddrizzalo con la levetta. Poi premi il secondo pulsante.',
  'Turn 5 times': 'Gira 5 volte',
  'It is straight': '\u00c8 dritto',
  'Moves': 'Mosse',
  'Ready, set, go!': 'Pronti, partenza, via!',
  'Boxing': 'Pugilato',
  'Wag': 'Scodinzola',
  'Keep level': 'Resta piatto',
  'Stretch': 'Stiracchiati',
  'Spin': 'Piroetta',
  'Square': 'Quadrato',
  'Sleep': 'Nanna',
  'Wave': 'Saluta',
  'Dance': 'Balla',
  'Bow': 'Inchino',
  'Point': 'Indica',
  'Push-ups': 'Flessioni',
  'Shake': 'Scuotiti',
  'Cute': 'Tenero',
  'Shrug': 'Boh',
  'Swim': 'Nuota',
  'Worm': 'Verme',
  'Crab': 'Granchio',
  'Faces': 'Facce',
  'Happy': 'Felice',
  'Love': 'Amore',
  'Surprised': 'Sorpreso',
  'Sad': 'Triste',
  'Angry': 'Arrabbiato',
  'Sleepy': 'Assonnato',
  'Curious': 'Curioso',
  'Wink': 'Occhiolino',
  'Confused': 'Confuso',
  'Normal': 'Normale',
  'Advanced settings and Wi-Fi': 'Impostazioni avanzate e Wi-Fi',
};
// What the robot is doing, by command name: [Italian, English].
const DOING = {
  drive: ['sto camminando', 'walking'],
  up: ['mi alzo', 'standing up'],
  down: ['mi siedo', 'sitting down'],
  dance: ['ballo', 'dancing'],
  sleep: ['dormo', 'sleeping'],
  wag: ['scodinzolo', 'wagging'],
  stretch: ['mi stiracchio', 'stretching'],
  spin: ['piroetta', 'spinning'],
  race: ['pronti, partenza, via!', 'ready, set, go!'],
  box: ['mi alleno', 'training'],
  square: ['faccio un quadrato', 'walking a square'],
  home: ['torno indietro', 'going back'],
  turns: ['faccio cinque giri', 'turning five times'],
  level: ['resto piatto', 'keeping level'],
};
const texts = [...document.querySelectorAll('button,h2,b,a,p')]
  .filter(element => ITALIAN[element.textContent])
  .map(element => [element, element.textContent]);
let language = 0;  // 0 Italian, 1 English, as on the robot
const tr = (italian, english) => language ? english : italian;

function setLanguage(value) {
  language = value == '1' ? 1 : 0;
  texts.forEach(([element, english]) => element.textContent = tr(ITALIAN[english], english));
  document.documentElement.lang = tr('it', 'en');
  markChoice('language', language);
  showPinState();
}

// ---- PIN ----
let hasPin = 0, sentKey = '', triedSavedPin = 0, pinAsked = 0;
let newPin = null, notSaved = 0;  // PIN sent to the robot ('' = none), waiting for its answer
const savedPin = () => (document.cookie.match(/(?:^|; )pin=(\d{4})(?:;|$)/) || [])[1] || '';
const keepPin = pin => document.cookie = `pin=${pin};path=/;max-age=${pin ? 31536000 : 0};SameSite=Lax`;

function showPinState() {
  const typed = $('newPin').value;
  $('newPin').placeholder = hasPin ? tr('PIN attivo', 'PIN is on') : tr('4 numeri', '4 digits');
  $('savePin').textContent =
    notSaved ? tr('Non salvato', 'Not saved') :
    hasPin && !typed ? tr('Togli il PIN', 'Remove PIN') : tr('Salva', 'Save');
}

// The phone remembers the new PIN only after the robot has stored it.
function endSaving(stored) {
  if (newPin === null) return;
  if (stored) {
    keepPin(newPin);
    hasPin = newPin ? 1 : 0;
    $('newPin').value = '';
    $('newPin').blur();
  }
  notSaved = !stored;
  newPin = null;
  showPinState();
}

// Answers of the robot: #0 open, #1 PIN needed, #2 wrong, #3 too many errors, #4 new PIN stored, #5 not stored.
function onPinReply(code) {
  endSaving(code == '4');
  if (code > '3') return;
  pinAsked = code != '0';
  if (code == '0') {
    $('pinScreen').hidden = true;
    $('pinInput').value = '';
    if (/^\d{4}$/.test(sentKey)) keepPin(sentKey);
    return;
  }
  if (code == '1' && !$('pinScreen').hidden) return;
  if (code == '1' && !triedSavedPin && savedPin()) {
    triedSavedPin = 1;
    sentKey = savedPin();
    send('n ' + sentKey);
    return;
  }
  releaseStick();
  $('pinScreen').hidden = false;
  $('pinError').textContent =
    code == '2' ? tr('Sbagliato, riprova', 'Wrong, try again') :
    code == '3' ? tr('Troppi errori: aspetta un minuto', 'Too many errors: wait one minute') : '';
}

$('newPin').oninput = () => {
  notSaved = 0;
  showPinState();
};
$('savePin').onclick = () => {
  const typed = $('newPin').value;
  if (newPin !== null || (typed ? !/^\d{4}$/.test(typed) : !hasPin)) return;  // one at a time
  newPin = typed;
  if (!send('w ' + (typed || '-'))) endSaving(false);
};
$('pinEnter').onclick = () => {
  sentKey = $('pinInput').value;
  if (sentKey) send('n ' + sentKey);
};
$('pinInput').onkeydown = event => {
  if (event.key == 'Enter') $('pinEnter').onclick();
};
$('pinForgot').onclick = event => {
  event.preventDefault();
  $('pinInput').inputMode = 'text';
  $('pinInput').blur();
  $('pinInput').focus();
};

// ---- Connection ----
let socket, lastNews = 0;
let mapNews = null;  // the last news, for the map, which arrives after them
let stops = '';  // STOPs that the robot has counted; '' = no news from this connection yet

function connect() {
  socket = new WebSocket('ws://' + location.hostname + ':81/');
  socket.onopen = () => {
    lastNews = Date.now();
    stops = '';
    triedSavedPin = pinAsked = 0;
  };
  socket.onmessage = event => {
    lastNews = Date.now();
    if (event.data[0] == '#') return onPinReply(event.data[1]);
    showNews(event.data.split('|'));
  };
  socket.onclose = () => {
    showDisconnected();
    setTimeout(connect, 700);
  };
}

const connected = () => socket && socket.readyState == 1;

// False if it could not be sent. On a slow network the stick skips messages, STOP and release never.
function send(message) {
  if (!connected() || (socket.bufferedAmount >= 200 && !'sr'.includes(message[0]))) return false;
  socket.send(message);
  return true;
}

// The line the robot sends once a second.
function showNews(news) {
  const [command, dbm, gait, light, percent, volts, lowPower, theme, robotLanguage, robotHasPin, robotStops] = news;
  stops = robotStops;
  // The robot asks for the PIN before sending any news: news without the question means that it is not needed.
  if (!pinAsked || robotHasPin == '0') $('pinScreen').hidden = true;
  if (robotLanguage != language) setLanguage(robotLanguage);
  if (robotHasPin != hasPin) {
    hasPin = +robotHasPin;
    showPinState();
  }
  const measured = volts > 3;  // otherwise the percentage is an estimate
  $('battery').hidden = percent < 0;
  $('battery').textContent = tr('Batteria ', 'Battery ') + (measured ? '' : '~') + percent + '%';
  $('battery').className =
    (measured ? volts < 7 : percent < 10) ? 'empty' :
    (measured ? volts < 7.4 : percent < 25) ? 'low' : '';
  markChoice('gait', gait);
  markChoice('light', light);
  setTheme(theme);
  // It does not walk although the stick is pushed: STOP from another phone, or a fall. Only a new touch counts.
  if (pushedAt && command != 'drive' && Date.now() - pushedAt > 1200) releaseStick();
  $('status').className = 'ok';
  $('statusText').textContent =
    command ? (DOING[command] ? tr(...DOING[command]) : tr('faccio la mossa', 'doing the move')) :
    lowPower == '1' ? tr('A riposo', 'Resting') : tr('Collegato', 'Connected');
  // Between robot and router; 0 = the robot is only on its own network.
  $('signal').textContent = 'Wi-Fi' + (
    dbm == 0 ? '' :
    dbm > -60 ? tr(' forte', ' strong') :
    dbm > -72 ? tr(' medio', ' fair') : tr(' debole', ' weak'));
  mapNews = news;
  if (window.showMap) showMap(news);  // last: the rest must work without it
}

function showDisconnected() {
  dropStick();  // when the connection is back, only a new touch moves the robot
  endSaving(false);
  $('status').className = '';
  $('statusText').textContent = tr('Robot non collegato', 'Robot not connected');
  $('signal').textContent = '';
}

// ---- Joystick ----
const joystick = $('joystick'), knob = $('knob');
let pointer = null, touchedAt = 0, pushedAt = 0, x = 0, y = 0;  // pushedAt: 0 = the stick is in the centre
let touchStops = '';  // the STOPs known when the finger went down: after another one the robot ignores this touch

function moveStick(event) {
  const box = joystick.getBoundingClientRect(), radius = box.width / 2 * .68;
  let dx = (event.clientX - box.left - box.width / 2) / radius;
  let dy = (event.clientY - box.top - box.height / 2) / radius;
  const length = Math.hypot(dx, dy);
  if (length > 1) {
    dx /= length;
    dy /= length;
  }
  knob.style.transform = `translate(${dx * radius}px,${dy * radius}px)`;
  x = Math.abs(dx) < .12 ? 0 : dx;
  y = Math.abs(dy) < .12 ? 0 : -dy;
  if (!x && !y) pushedAt = 0;
  else if (!pushedAt) pushedAt = Date.now();
}

function dropStick() {
  pointer = null;
  x = y = pushedAt = 0;
  knob.style.transform = '';
}

// Finger lifted: the robot goes gently back to standing.
function releaseStick() {
  if (pointer === null) return;
  dropStick();
  send('r');
}

// The emergency, always on both ways: the WebSocket can have no free place, or look open when it is not any more. The
// number tells the robot that the web request is the same STOP, not a second one.
function stopRobot() {
  dropStick();
  const number = Date.now();
  send('s ' + number);
  fetch('/cmd?stop=' + number, { keepalive: true, cache: 'no-store' }).catch(() => {});
}

joystick.onpointerdown = event => {
  if (pointer !== null || event.button || !connected() || !stops) return;  // the right button opens a menu
  pointer = event.pointerId;
  touchedAt = Date.now();
  touchStops = stops;
  joystick.setPointerCapture(pointer);
  moveStick(event);
};
joystick.onpointermove = event => {
  if (event.pointerId === pointer) moveStick(event);
};
joystick.onpointerup = joystick.onpointercancel = joystick.onlostpointercapture = event => {
  if (event.pointerId === pointer) releaseStick();
};
setInterval(() => {
  if (pointer !== null) send(`g ${x.toFixed(2)} ${y.toFixed(2)} ${touchStops}`);
}, 120);
// No news for too long: close, and connect() starts again. In low power the news comes every 5 s, so the short limit
// counts from the touch.
setInterval(() => {
  const silent = Date.now() - (pointer !== null ? Math.max(lastNews, touchedAt) : lastNews);
  if (lastNews && silent > (pointer !== null ? 3000 : 13000)) {
    showDisconnected();
    lastNews = 0;
    socket.close();
  }
}, 500);

// ---- Buttons ----
const markChoice = (name, value) =>
  document.querySelectorAll(`[data-${name}]`).forEach(button => {
    button.className = button.dataset[name] == value ? 'on' : '';
  });
const setTheme = value => {
  markChoice('theme', value);
  document.documentElement.className = value == '1' ? 'boxer' : '';
};

// On the touch, not on the click: a second finger gives no click while the first one is on the stick. The click counts
// only from the keyboard (detail 0), or one touch would be two STOPs.
for (const id of ['stop', 'pinStop']) {
  $(id).onpointerdown = stopRobot;
  $(id).onclick = event => { if (!event.detail) stopRobot() };
}
// First letter of the message for each choice.
for (const [name, letter] of [['gait', 'm'], ['light', 'l'], ['theme', 't'], ['language', 'i']])
  document.querySelectorAll(`[data-${name}]`).forEach(button => button.onclick = () => {
    const value = button.dataset[name];
    send(letter + ' ' + value);
    name == 'theme' ? setTheme(value) : name == 'language' ? setLanguage(value) : markChoice(name, value);
  });
document.querySelectorAll('[data-command]').forEach(button => button.onclick = () => {
  const command = button.dataset.command;
  if (!'pz'.includes(command[0])) send(command);
  else if (stops) send(command + ' ' + stops);
});
// The page goes away under the finger: the lift would never arrive.
const leavePage = () => { if (pointer !== null) stopRobot() };
document.onvisibilitychange = () => { if (document.hidden) leavePage() };
window.onpagehide = window.onblur = leavePage;
document.addEventListener('gesturestart', event => event.preventDefault());

setLanguage(navigator.language.startsWith('it') ? 0 : 1);
$('statusText').textContent = tr('Mi collego...', 'Connecting...');
connect();
</script>
<script src="/map.js"></script>
</body>
</html>)HTML";

void startDrive() {
  startNumber = mapNumber = 1 + esp_random() % 1000000;
  // Original page: Wi-Fi, settings, motors one by one.
  server.on("/advanced", []() { sendPage(index_html); });
  server.on("/drive", handleRoot);
  theme = prefs.getInt("theme", 0);
  language = prefs.getInt("lang", 0);
  pin = prefs.getString("pin", "");
  setScreenLight(prefs.getInt("light", 2), false);
  startBody();
  whUsed = prefs.getFloat("wh", -1);
  batteryScale = prefs.getFloat("kbat", 0);
  setupBattery();
  compassScale = prefs.getFloat("compass", 1);
  // What the screen shows now, 128 x 64 dots.
  server.on("/screen",
            []() { server.send_P(200, "application/octet-stream", (const char *)display.getBuffer(), 1024); });
  server.on("/body", []() {
    char b[320];
    snprintf(b, sizeof b,
             "{\"sensor\":%s,\"heading\":%.1f,\"compass\":%.3f,\"deg_per_s\":%.1f,\"tilt\":%.1f,\"shake\":%.2f,"
             "\"volt\":%.2f,\"wh_used\":%.2f,\"low_power\":%s,\"mhz\":%d,\"motors_on\":%s,\"stops\":%u}",
             bodyOk ? "true" : "false", heading, compassScale, turnRate, tilt, shake, volts, whUsed,
             lowPower ? "true" : "false", (int)getCpuFrequencyMhz(), motorsOn() ? "true" : "false", stops);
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
  if ((hasFallen() || (sensorWasOk && !bodyOk && max(tilt, lastTilt) >= 55)) && !fallLock &&
      (currentCommand != "" || motorsOn())) {
    fallLock = true;
    stopRobot();
  }
  // Standing still for 5 minutes without orders: the motors go off where they are, without any movement.
  if (moveRunning)
    activeMs = millis();
  else if (motorsOn() && millis() - activeMs > 300000)
    detachMotors();
  readBattery();
  estimateBattery();
  checkLowPower();
  if (lowPower && currentCommand == "") delay(15);
  // Picked up or bumped: only the face reacts, never the motors.
  static unsigned long surprisedMs = 0;
  if (currentCommand == "" && !moveRunning && bodyOk && shake > 0.45f && !surprisedMs && (raccoonOn || eyeMode) &&
      eyeMode != EYES_TEXT && eyeMode != EYES_BOXER) {
    surprisedMs = millis();
    exitIdle();
    setEyes(EYES_SURPRISED);
  }
  if (surprisedMs && millis() - surprisedMs > 3000) {
    surprisedMs = 0;
    if (eyeMode == EYES_SURPRISED) enterIdle();
  }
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
               String(language) + "|" + String(pin.length() ? 1 : 0) + "|" + String(stops) + placeNews();
    ws.broadcastTXT(s);
  }
}
