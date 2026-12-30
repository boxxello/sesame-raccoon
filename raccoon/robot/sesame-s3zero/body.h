#pragma once

// MPU-6050 (0x68) and battery. The mounting direction does not matter: gravity says where down is, and the rotation is
// measured around that axis.

bool motorsOn() {
  for (int i = 0; i < 8; i++)
    if (servos[i].attached()) return true;
  return false;
}

bool lowPower = false;     // sitting, motors detached, no command for a while
bool bodyStarted = false;  // the sensor has taken its settings
bool bodyOk = false;       // and since then it has given a real reading, not only zeros
// Degrees (left is positive), degrees/s, degrees, g.
float heading = 0, turnRate = 0, tilt = 0, shake = 0;
// Real degrees for each degree the gyroscope counts: every chip has its own, some percent away from 1 (message "d").
float compassScale = 1;
float stir = 0;  // degrees/s around any axis: is a hand moving it?
float lastTilt = 0;  // of the last reading alone: tilt is smoothed and gets there 0.3 s later
float upNow[3] = {0, 0, 1}, upStart[3] = {0, 0, 1}, gyroZero[3] = {0, 0, 0};
float upFast[3] = {0, 0, 1};  // the vertical for keeping level: it follows the gyroscope at once, gravity slowly
bool uprightKnown = false;  // an order to stand or walk has been accepted: upStart does not change any more

bool mpuWrite(uint8_t r, uint8_t v) {
  Wire.beginTransmission(0x68);
  Wire.write(r);
  Wire.write(v);
  return Wire.endTransmission() == 0;
}

// 10 Hz filter, or the shakes of the steps spoil the heading; 500 degrees/s, 4 g: valid only if every write succeeds.
void startBody() {
  bodyOk = false;
  bodyStarted = mpuWrite(0x6B, 1) && mpuWrite(0x1A, 5) && mpuWrite(0x1B, 0x08) && mpuWrite(0x1C, 0x08);
}

void readBody() {
  static unsigned long us = 0, lastGood = 0, lastRetry = 0;
  static int errors = 0;
  static bool first = true;
  static float stillTime = 0, learnedTime = 0;
  unsigned long now = micros();
  if (now - us < (lowPower ? 100000UL : 10000UL)) return;
  us = now;
  if (!bodyStarted) {
    // A wire that loses contact for a moment must not leave a robot that walks without the fall check for long.
    if (millis() - lastRetry > (motorsOn() ? 200 : 5000)) {
      lastRetry = millis();
      startBody();
      lastGood = now;
    }
    return;
  }
  Wire.setClock(400000);
  Wire.beginTransmission(0x68);
  Wire.write(0x3B);
  if (Wire.endTransmission(false) != 0 || Wire.requestFrom(0x68, 14) != 14) {
    if (++errors > 5) {
      bodyStarted = bodyOk = false;
      errors = 0;
    }
    return;
  }
  int16_t w[7];
  for (int i = 0; i < 7; i++) {
    w[i] = Wire.read() << 8;
    w[i] |= Wire.read();
  }
  // Time since the last GOOD reading: a lost reading does not lose degrees.
  float dt = first ? 0.01f : min(0.25f, (now - lastGood) / 1e6f);
  lastGood = now;
  float a[3], g[3], n = 0;
  for (int i = 0; i < 3; i++) {
    a[i] = w[i] / 8192.0f;
    g[i] = w[4 + i] / 65.5f;
    n += a[i] * a[i];
  }
  n = sqrtf(n);
  shake = fabsf(n - 1);
  // Not even gravity: it has lost its power for a moment and now it sleeps. startBody() wakes it up.
  if (n < 0.05f) {
    if (++errors > 30) {
      bodyStarted = bodyOk = false;
      errors = 0;
    }
    return;
  }
  errors = 0;
  float k = first ? 1 : min(1.0f, dt * 3), m = 0;
  for (int i = 0; i < 3; i++) {
    upNow[i] += (a[i] / n - upNow[i]) * k;
    m += upNow[i] * upNow[i];
  }
  m = sqrtf(m);
  if (m < 0.01f) return;  // halfway through being turned over: for one reading there is no "down"
  float turned[3], length = 0;
  for (int i = 0; i < 3; i++) {
    int j = (i + 1) % 3, l = (i + 2) % 3;
    turned[i] = (upFast[j] * (g[l] - gyroZero[l]) - upFast[l] * (g[j] - gyroZero[j])) / 57.29578f;
  }
  for (int i = 0; i < 3; i++) {
    upFast[i] = first ? a[i] / n : upFast[i] + turned[i] * dt + (a[i] / n - upFast[i]) * dt;
    length += upFast[i] * upFast[i];
  }
  for (int i = 0; i < 3 && length > 0.01f; i++) upFast[i] /= sqrtf(length);
  // Upright is how it rests before the first order to stand or walk: it may have been switched on in the hand. Single
  // motors do not count, they are tried with the robot on its back too; but while one is on nothing is learned, or
  // "upright" would follow a robot that rolls over slowly.
  if (first || (!uprightKnown && !motorsOn() && stillTime > 2))
    for (int i = 0; i < 3; i++) upStart[i] = upNow[i] / m;
  first = false;
  bodyOk = true;
  // At rest it learns the zero: fast after power-on (the factory zero can be off by 20 degrees/s), then slowly and only
  // if it is really still.
  //
  // If a hand was turning it while it learned, at rest the gyroscope now gives something steady that is not the zero:
  // it learns again. Otherwise Keep level would lean and the map would turn, until it is switched off.
  static float usual[3], calmTime = 0;
  bool calm = currentCommand == "" && !motorsOn() && shake < 0.06f;
  for (int i = 0; i < 3; i++) {
    usual[i] += (g[i] - usual[i]) * min(1.0f, dt * 2);
    if (fabsf(g[i] - usual[i]) > 1) calm = false;
  }
  calmTime = calm ? calmTime + dt : 0;
  if (calmTime > 3 && stillTime == 0) learnedTime = 0;
  float limit = learnedTime < 2 ? 25 : 3, tau = learnedTime < 2 ? 0.3f : 10;
  bool still = currentCommand == "" && shake < 0.06f;
  for (int i = 0; i < 3; i++)
    if (fabsf(g[i] - gyroZero[i]) > limit) still = false;
  stillTime = still ? stillTime + dt : 0;
  if (stillTime > 0.5f) {
    learnedTime += dt;
    for (int i = 0; i < 3; i++) gyroZero[i] += (g[i] - gyroZero[i]) * min(1.0f, dt / tau);
  }
  float v = 0, c = 0, last = 0;
  stir = 0;
  for (int i = 0; i < 3; i++) {
    stir = max(stir, fabsf(g[i] - gyroZero[i]));
    v += (g[i] - gyroZero[i]) * upNow[i] / m;
    c += upStart[i] * upNow[i] / m;
    last += upStart[i] * a[i] / n;
  }
  v *= compassScale;
  // Between two readings it has turned at a speed halfway between the two: while the legs step it changes all the time,
  // and the readings do not come at regular times.
  if (!still) heading += (turnRate + v) / 2 * dt;
  turnRate = v;
  tilt = acosf(constrain(c, -1.0f, 1.0f)) * 57.3f;
  lastTilt = acosf(constrain(last, -1.0f, 1.0f)) * 57.3f;
}

bool fallLock = false;  // fallen: motors detached until someone puts it upright and gives a new order

bool hasFallen() {
  static bool tilted = false;
  static unsigned long since = 0;
  if (!bodyOk || tilt < 55) {
    tilted = false;
    return false;
  }
  if (!tilted) {
    tilted = true;
    since = millis();
  }
  return millis() - since > 600;
}

// Battery on pin 2: off while batteryScale = 0. From the PC: message "b 5.70" (volts at the plug / volts on the thin
// wire), "b 0" turns it off.
float batteryScale = 0, volts = 0;

// A reading first: the channel can be configured only once it exists.
void setupBattery() {
  if (batteryScale > 0) {
    analogReadMilliVolts(2);
    analogSetAttenuation(ADC_6db);
  }
}

int batteryPercent() {
  static const float V[] = {6.54, 7.38, 7.46, 7.54, 7.60, 7.68, 7.74, 7.90, 8.04, 8.22, 8.40};
  if (volts <= V[0]) return 0;
  for (int i = 1; i < 11; i++)
    if (volts < V[i]) return (int)(10 * (i - 1 + (volts - V[i - 1]) / (V[i] - V[i - 1])));
  return 100;
}

void readBattery() {
  static unsigned long t = 0;
  if (batteryScale <= 0 || millis() - t < 1000) return;
  t = millis();
  uint32_t s = 0;
  for (int i = 0; i < 32; i++) s += analogReadMilliVolts(2);
  float v = s / 32.0f * batteryScale / 1000;
  // The voltage drops while walking: give it little weight.
  if (volts < 3 || v < 3)
    volts = v;
  else
    volts += (v - volts) * (currentCommand == "" ? 0.3f : 0.03f);
}

// Without the resistors: an ESTIMATE from the time spent resting, standing and moving. The UBEC always gives 5 V, so
// the charge cannot be seen from there. The watts are assumed, to be corrected with a full discharge.
//
// Low power, sitting, standing, moving; 2 cells, size 14500, 800 mAh.
const float WATTS[4] = {0.35f, 0.6f, 1.6f, 4.0f}, BATTERY_WH = 5.9f;
float whUsed = -1;  // -1 = "Battery charged" never pressed

void estimateBattery() {
  static unsigned long t = 0, lastSave = 0;
  unsigned long now = millis();
  if (now - t < 1000) return;
  float s = (now - t) / 1000.0f;
  t = now;
  if (whUsed < 0 || whUsed >= BATTERY_WH) return;
  whUsed += WATTS[currentCommand != "" ? 3 : motorsOn() ? 2 : lowPower ? 0 : 1] * s / 3600;
  whUsed = min(whUsed, BATTERY_WH);
  if (now - lastSave > 60000 || whUsed == BATTERY_WH) {
    lastSave = now;
    prefs.putFloat("wh", whUsed);
  }
}
