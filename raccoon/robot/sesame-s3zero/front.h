#pragma once
// The distance sensor in the nose, a VL53L0X or a VL53L1X on the same two wires as the screen: it stops the robot before
// it bumps into something. The two look the same and are sold under both names: the program finds out which one it is.
// DRAFT, tried only on the PC. It sees walls and what is right in front; NOT stairs, edges, things
// lower than 5 cm walking or 8 cm running, glass from the side, chair legs that are not straight ahead.
//
// Message "D 0" = off, "D 1" = on, as from the factory. Without the sensor nothing changes. The reading never waits: the
// sensor measures by itself every 33 ms and here one only asks whether there is a new number.
const int FRONT_STOP = 300, FRONT_FREE = 340;  // mm. The cone looks 8 degrees up: at 300 mm it does not see the floor
VL53L0X frontL0X;
VL53L1X frontL1X;
enum FrontModel : uint8_t { NO_SENSOR, MODEL_L0X, MODEL_L1X } frontModel = NO_SENSOR;
bool frontClose = false;
uint8_t frontMode = 1;
int frontMm = -1;  // -1 = no sensor or no reading, FRONT_NOTHING and more = nothing in sight
unsigned long frontMs = 0;
const int FRONT_NOTHING = 8190;  // what the L0X itself says

// The L0X is asked first: it takes one byte as the number of the register. The question for the L1X has two, and an L0X
// would take the second one for something to write.
void frontBegin() {
  frontModel = NO_SENSOR;
  frontL0X.setBus(&Wire);
  frontL0X.setTimeout(100);
  if (frontL0X.init()) {
    frontModel = MODEL_L0X;
  } else {
    frontL1X.setBus(&Wire);
    frontL1X.setTimeout(100);
    if (frontL1X.init()) frontModel = MODEL_L1X;
  }
  Wire.setClock(400000);
  if (frontModel == MODEL_L0X) frontL0X.startContinuous(33);
  if (frontModel == MODEL_L1X) {
    frontL1X.setDistanceMode(VL53L1X::Short);  // up to 1.3 m, the least disturbed by the sun
    frontL1X.setMeasurementTimingBudget(30000);
    frontL1X.startContinuous(33);
  }
}

const char *frontName() { return frontModel == MODEL_L0X ? "VL53L0X" : frontModel == MODEL_L1X ? "VL53L1X" : ""; }

// The new reading in mm, or -1 if there is none yet.
int frontRead() {
  if (frontModel == MODEL_L0X) {
    uint8_t ready = frontL0X.readReg(VL53L0X::RESULT_INTERRUPT_STATUS);
    if (frontL0X.last_status || !(ready & 7)) return -1;
    int mm = frontL0X.readReg16Bit(VL53L0X::RESULT_RANGE_STATUS + 10);
    if (frontL0X.last_status) return -1;
    frontL0X.writeReg(VL53L0X::SYSTEM_INTERRUPT_CLEAR, 1);
    return mm;
  }
  bool ready = frontL1X.dataReady();
  if (frontL1X.last_status || !ready) return -1;
  int mm = frontL1X.read(false);
  if (frontL1X.last_status) return -1;
  // With nothing in sight the L1X gives a number all the same, and says apart that it is not to be trusted.
  switch (frontL1X.ranging_data.range_status) {
    case VL53L1X::RangeValid:
    case VL53L1X::RangeValidNoWrapCheckFail:
    case VL53L1X::SigmaFail:  // seen badly, but seen: better to stop
      return max(mm, 1);
    case VL53L1X::RangeValidMinRangeClipped:
    case VL53L1X::MinRangeFail:  // too near to measure
      return 1;
    default:
      return FRONT_NOTHING;
  }
}

void checkFront() {
  static unsigned long asked = 0;
  static uint8_t inRow = 0;
  unsigned long now = millis();
  if (!frontModel || now - asked < 15) return;
  asked = now;
  if (now - frontMs > 500) {  // silent: better to walk blind than to stay still for ever. The page says so
    frontMm = -1;
    frontClose = false;
  }
  int mm = frontRead();
  if (mm < 0) return;
  frontMs = now;
  frontMm = mm;
  bool other = frontClose ? mm > FRONT_FREE : mm > 0 && mm < FRONT_STOP;
  inRow = other ? inRow + 1 : 0;
  if (inRow < 2) return;  // two readings in a row, one alone can be wrong
  inRow = 0;
  frontClose = !frontClose;
}

extern uint8_t gripMode;  // grip.h
// Something is ahead and the robot wants to go there.
// With the gripper mounted its servo is right in front of this sensor: it would see it for ever.
bool frontBlocks(float forward) { return frontMode && !gripMode && frontClose && forward > 0.1f; }

int frontState() { return !frontModel || gripMode || frontMm < 0 ? -1 : !frontMode ? 0 : frontClose ? 2 : 1; }  // for the page
