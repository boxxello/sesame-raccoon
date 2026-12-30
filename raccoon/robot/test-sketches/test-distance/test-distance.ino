// Bench test of a distance sensor, before it goes into the robot: VL53L0X or VL53L1X, it says which one it is.
// ESP32-S3-Zero: VIN to 3V3, GND to GND, SDA to 8, SCL to 9. USB only. It does not touch the motors.
// The light of the board: blue = no sensor found, green = the way is free, red = something nearer than 30 cm, where the
// robot stops. The number is on the Serial Monitor (115200) and on the display, if it is connected.
#include <Adafruit_GFX.h>
#include <Adafruit_SSD1306.h>
#include <VL53L0X.h>
#include <VL53L1X.h>
#include <Wire.h>

const int STOP_MM = 300, NOTHING = 8190;
Adafruit_SSD1306 screen(128, 64, &Wire, -1);
VL53L0X l0x;
VL53L1X l1x;
const char *model = "";
bool screenOn = false;

bool answers(uint8_t address) {
  Wire.beginTransmission(address);
  return Wire.endTransmission() == 0;
}

void findSensor() {
  model = "";
  l0x.setBus(&Wire);
  l0x.setTimeout(200);
  l1x.setBus(&Wire);
  l1x.setTimeout(200);
  if (l0x.init()) {  // always the L0X first: the question for the L1X would write into it
    model = "VL53L0X";
    l0x.startContinuous(50);
  } else if (l1x.init()) {
    model = "VL53L1X";
    l1x.setDistanceMode(VL53L1X::Short);
    l1x.setMeasurementTimingBudget(33000);
    l1x.startContinuous(50);
  }
}

int readMm() {  // -1 = it does not answer any more
  if (model[5] == '0') {
    int mm = l0x.readRangeContinuousMillimeters();
    return l0x.timeoutOccurred() || l0x.last_status ? -1 : mm;
  }
  int mm = l1x.read();
  if (l1x.timeoutOccurred() || l1x.last_status) return -1;
  auto status = l1x.ranging_data.range_status;
  bool seen = status == VL53L1X::RangeValid || status == VL53L1X::RangeValidNoWrapCheckFail || status == VL53L1X::SigmaFail;
  bool touching = status == VL53L1X::RangeValidMinRangeClipped || status == VL53L1X::MinRangeFail;
  return touching ? 1 : seen ? mm : NOTHING;
}

void show(const char *big, const char *small) {
  Serial.printf("%s  %s\n", small, big);
  if (!screenOn) return;
  screen.clearDisplay();
  screen.setTextColor(SSD1306_WHITE);
  screen.setTextSize(3);
  screen.setCursor(4, 8);
  screen.print(big);
  screen.setTextSize(1);
  screen.setCursor(4, 48);
  screen.print(small);
  screen.display();
}

void setup() {
  Serial.begin(115200);
  Serial.setTxTimeoutMs(50);
  Wire.begin(8, 9);
  screenOn = answers(0x3C) && screen.begin(SSD1306_SWITCHCAPVCC, 0x3C);
  findSensor();
}

void loop() {
  int mm = model[0] ? readMm() : -1;
  if (mm < 0) {
    rgbLedWrite(21, 0, 0, 30);
    // Another chip at the same address, or a sensor that answers but is not one of the two.
    show("none", answers(0x29) ? "0x29: unknown model" : "check the 4 wires");
    delay(700);
    findSensor();
    return;
  }
  char big[12];
  if (mm >= 2000)
    strcpy(big, "free");
  else
    snprintf(big, sizeof big, "%d mm", mm);
  bool close = mm > 0 && mm < STOP_MM;
  rgbLedWrite(21, close ? 30 : 0, close ? 0 : 20, 0);
  show(big, model);
  delay(100);
}
