// Sesame screen test: a text and blinking eyes. ESP32-S3-Zero, SDA 8, SCL 9, SSD1306 128x64 at 0x3C.
// It does not touch the motors.
#include <Wire.h>
#include <Adafruit_GFX.h>
#include <Adafruit_SSD1306.h>

Adafruit_SSD1306 screen(128, 64, &Wire, -1);
bool ok = false;

void drawEyes(int h) {
  screen.clearDisplay();
  screen.fillRoundRect(26, 32 - h / 2, 22, h, h > 10 ? 8 : 1, SSD1306_WHITE);
  screen.fillRoundRect(80, 32 - h / 2, 22, h, h > 10 ? 8 : 1, SSD1306_WHITE);
  screen.display();
}

void setup() {
  Serial.begin(115200);
  Serial.setTxTimeoutMs(50);
  Wire.begin(8, 9);
  ok = screen.begin(SSD1306_SWITCHCAPVCC, 0x3C);
}

void loop() {
  Serial.println(ok ? "screen on" : "screen did not start");
  rgbLedWrite(21, 0, ok ? 20 : 0, ok ? 0 : 20);
  if (!ok) {
    delay(1000);
    return;
  }
  screen.clearDisplay();
  screen.setTextColor(SSD1306_WHITE);
  screen.setTextSize(3);
  screen.setCursor(19, 8);
  screen.print("HELLO");
  screen.setTextSize(1);
  screen.setCursor(28, 46);
  screen.print("I am Sesame");
  screen.display();
  delay(3000);
  for (int i = 0; i < 4; i++) {
    drawEyes(40);
    delay(1200);
    drawEyes(16);
    delay(50);
    drawEyes(4);
    delay(110);
    drawEyes(16);
    delay(50);
  }
}
