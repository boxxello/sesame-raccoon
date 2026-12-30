#pragma once
// The camera on the roof (an action camera with its own battery) turns on a servo on GPIO3 (not 43: it talks at power-on). DRAFT, tried only on
// the PC.
//
// "v 30" = 30 degrees to the left of straight ahead, from -80 to 80. "v s" = looks around once. "v" = lets go. Limp at
// power-on, after a STOP and after a fall. It moves slowly: nothing holds the camera down but its cradle. When the legs
// are off it lets go 10 seconds after arriving, the friction of the cradle keeps it there.
extern const int PAN_PIN = 3;
uint8_t roofMode = 0;  // "o 1" = there is a camera up there: no running, and not the moves that would tip it over
const int PAN_SIGN = 1;       // -1 if on the real robot it turns the other way
const int PAN_ZERO = 0;       // us: straight ahead is 1500 + this, up to 100: the teeth of the shaft are 18 degrees apart
const float PAN_MOST = 80;    // degrees each side: with PAN_ZERO it stays inside the 500-2500 us of the servo
const float PAN_SPEED = 60;   // degrees/s
const unsigned long PAN_HOLD = 10000;
const int8_t PAN_LOOK[] = {80, -80, 0};
ServoPwm panServo;
float panAngle = 0, panGoal = 0;
bool panOn = false;
int panPulse = 0;
uint8_t panLook = 0;  // steps of PAN_LOOK still to do
unsigned long panMs = 0, panBusyMs = 0;

void panLimp() {
  panOn = false;
  panLook = 0;
  panPulse = 0;
  panServo.send(0);
}

void panTo(float degrees) {
  if (stopping || fallLock || !isfinite(degrees)) return;
  if (!panOn) {
    if (!panServo.begin(PAN_PIN)) return;
    panMs = millis();
  }
  panOn = true;
  panGoal = constrain(degrees, -PAN_MOST, PAN_MOST);
  panBusyMs = millis();
}

// Before getting up from a fall: sideways, the only way to turn it while the robot is lying. True when it is there.
bool panAside() {
  if (stopping || !panServo.begin(PAN_PIN)) return false;
  if (!panOn) panMs = millis();
  panOn = true;
  panLook = 0;
  panGoal = PAN_MOST;
  return panAngle == panGoal;
}

void panMessage(const char *m) {
  float degrees;
  if (gettingUp) return;  // it must stay sideways
  if (!m[1])
    panLimp();
  else if (!strcmp(m, "v s")) {
    panTo(PAN_LOOK[0]);
    if (panOn) panLook = sizeof PAN_LOOK - 1;
  } else if (sscanf(m + 1, "%f", &degrees) == 1) {
    panLook = 0;
    panTo(degrees);
  }
}

void checkPan() {
  if (!panOn) return;
  if (fallLock && !gettingUp) {
    panLimp();
    return;
  }
  unsigned long now = millis();
  float step = PAN_SPEED * min(0.05f, (now - panMs) / 1000.0f);  // after a pause of the program it does not jump
  panMs = now;
  if (panAngle != panGoal) panBusyMs = now;
  panAngle += constrain(panGoal - panAngle, -step, step);
  if (panAngle == panGoal && panLook) panGoal = PAN_LOOK[sizeof PAN_LOOK - panLook--];
  panPulse = constrain(1500 + PAN_ZERO + PAN_SIGN * (int)lroundf(panAngle * 1000 / 90), 500, 2500);
  panServo.send(panPulse);
  if (!motorsOn() && now - panBusyMs > PAN_HOLD) panLimp();
}
