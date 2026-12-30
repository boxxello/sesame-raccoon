#pragma once
// The distance sensor in the nose, a VL53L0X on the same two wires as the screen: it stops the robot before it bumps
// into something. DRAFT, tried only on the PC. It sees walls and what is right in front; NOT stairs, edges, things
// lower than 5 cm walking or 8 cm running, glass from the side, chair legs that are not straight ahead.
//
// Message "D 0" = off, "D 1" = on, as from the factory. Without the sensor nothing changes. The reading never waits: the
// sensor measures by itself every 33 ms and here one only asks whether there is a new number.
const int FRONT_STOP = 300, FRONT_FREE = 340;  // mm. The cone looks 8 degrees up: at 300 mm it does not see the floor
VL53L0X frontSensor;
bool frontThere = false, frontClose = false;
uint8_t frontMode = 1;
int frontMm = -1;  // -1 = no sensor or no reading, 8190 and more = nothing in sight
unsigned long frontMs = 0;

void frontBegin() {
  frontSensor.setBus(&Wire);
  frontSensor.setTimeout(100);
  frontThere = frontSensor.init();
  Wire.setClock(400000);
  if (frontThere) frontSensor.startContinuous(33);
}

void checkFront() {
  static unsigned long asked = 0;
  static uint8_t inRow = 0;
  unsigned long now = millis();
  if (!frontThere || now - asked < 15) return;
  asked = now;
  if (now - frontMs > 500) {  // silent: better to walk blind than to stay still for ever. The page says so
    frontMm = -1;
    frontClose = false;
  }
  uint8_t ready = frontSensor.readReg(VL53L0X::RESULT_INTERRUPT_STATUS);
  if (frontSensor.last_status || !(ready & 7)) return;
  int mm = frontSensor.readReg16Bit(VL53L0X::RESULT_RANGE_STATUS + 10);
  if (frontSensor.last_status) return;
  frontSensor.writeReg(VL53L0X::SYSTEM_INTERRUPT_CLEAR, 1);
  frontMs = now;
  frontMm = mm;
  bool other = frontClose ? mm > FRONT_FREE : mm > 0 && mm < FRONT_STOP;
  inRow = other ? inRow + 1 : 0;
  if (inRow < 2) return;  // two readings in a row, one alone can be wrong
  inRow = 0;
  frontClose = !frontClose;
}

// Something is ahead and the robot wants to go there.
bool frontBlocks(float forward) { return frontMode && frontClose && forward > 0.1f; }

int frontState() { return !frontThere || frontMm < 0 ? -1 : !frontMode ? 0 : frontClose ? 2 : 1; }  // for the page
