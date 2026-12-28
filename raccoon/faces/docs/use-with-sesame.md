# Use the raccoon as the idle face of a Sesame robot

These steps change the stock [Sesame firmware](https://github.com/dorianborian/sesame-robot/tree/main/firmware)
so that the raccoon is on the display whenever the robot is at rest or idle.
All the other faces (walk, wave, dance, happy, sad and so on) stay as they are,
and nothing that moves the motors is changed.

Written for upstream commit `fe4a1aa` (22 December 2026). If your copy is
older or newer, search for the quoted lines instead of trusting their position.

## Before you start

Get the stock firmware working on your robot first, with the pins of your board
set as the Sesame README explains. Keep a copy of that folder.

## 1. Copy four files

Copy these from the folder `raccoon/faces/src` of this repository into the
firmware folder, next to `sesame-firmware-main.ino`:

- `RaccoonFaces.h`
- `FaceStep.h`
- `raccoon.h`
- `boxer.h`

You do not need to install `raccoon/faces` as a library for this.

These four files are under the MIT licence. Keep the copyright and licence lines
at the top of each one, and if you share your changed firmware, add a copy of
the file [raccoon/faces/LICENSE](../LICENSE) to it.

## 2. Edit `sesame-firmware-main.ino`

There are six small edits, all in this file, listed from top to bottom.

**Edit 1.** Find this line near the top:

```cpp
#include "captive-portal.h"
```

and add this one below it:

```cpp
#include "RaccoonFaces.h"
```

**Edit 2.** Find this line:

```cpp
Adafruit_SSD1306 display(SCREEN_WIDTH, SCREEN_HEIGHT, &Wire, OLED_RESET);
```

and add this one below it:

```cpp
RaccoonFaces raccoon(display);
```

**Edit 3.** Find this function:

```cpp
void updateFaceBitmap(const unsigned char* bitmap) {
  display.clearDisplay();
```

and replace those two lines with:

```cpp
bool raccoonIsOn() {
  return currentFaceName.equalsIgnoreCase("rest") ||
         currentFaceName.equalsIgnoreCase("idle") ||
         currentFaceName.equalsIgnoreCase("idle_blink");
}

void updateFaceBitmap(const unsigned char* bitmap) {
  if (raccoonIsOn()) { raccoon.draw(); return; }
  display.clearDisplay();
```

**Edit 4.** Find the start of this function (not the line near the top of the
file that ends with `;`):

```cpp
void updateAnimatedFace() {
```

and add these lines below it:

```cpp
  if (raccoonIsOn()) {
    if (showingWifiInfo) raccoon.advance();  // the Wi-Fi text draws the face itself
    else raccoon.update();
    return;
  }
```

**Edit 5.** In `updateIdleBlink()`, find this line:

```cpp
  if (!idleActive) return;
```

and add these lines below it, because the raccoon blinks on its own:

```cpp
  if (raccoonIsOn()) {
    idleBlinkActive = false;
    scheduleNextIdleBlink(3000, 7000);  // also: how long another face stays on when idle
    return;
  }
```

**Edit 6.** In `updateWifiInfoScroll()`, find these lines:

```cpp
    // Draw the face bitmap in the background
    if (currentFaceFrames != nullptr && currentFaceFrameCount > 0) {
```

and replace them with:

```cpp
    // Draw the face bitmap in the background
    if (raccoonIsOn()) {
      raccoon.drawToBuffer();
    } else if (currentFaceFrames != nullptr && currentFaceFrameCount > 0) {
```

## 3. Compile and upload

Compile and upload as you did for the stock firmware, with the same board
settings.

## What you should see

- The raccoon appears when the start-up is finished, because the firmware begins
  with the `rest` face. It comes back at the end of every movement except
  `dead`, which keeps its own face.
- After a command the scene goes on from where it had stopped, not from the
  beginning.
- If nobody sends a command for 30 seconds after power-on, the stock firmware
  scrolls its Wi-Fi text over the top 10 rows of the display. The raccoon keeps
  moving below it, but its ears are partly covered until the first command.
- In the Serial Monitor, `face idle` shows the raccoon and `face happy` shows a
  stock face. If the robot was idle (after `run stand`, for example), the
  raccoon comes back by itself after 3 to 7 seconds. Faces sent through the web
  API do the same.

To keep the stock `rest` face and use the raccoon only when the robot is idle,
delete the `"rest"` line in edit 3, and start the next one with `return`.

## What was tested

**These steps have not been run on a robot.** They were applied exactly as
written to a clean copy of the stock firmware, and that copy was compiled with
the ESP32 board package 4.0.0, ESP32Servo 3.0.9, Adafruit SSD1306 2.5.18 and
Adafruit GFX Library 2.0.1:

| Board | Pins | Stock firmware | With the raccoon |
|---|---|---|---|
| ESP32S3 Dev Module | Distro Board V3.2 | 1,204,630 bytes | 1,218,018 bytes |
| LOLIN S2 Mini | as in the stock file | 1,202,922 bytes | 1,216,342 bytes |

That is about 13 KB more flash and 32 bytes more RAM. It fills 92% of the
default program space (1,310,720 bytes), against 91% for the stock firmware.
The variant with the stock `rest` face was compiled for the ESP32S3 only.

The changed face functions were also run on a PC with a simulated clock and a
stand-in for the display. This checked which face is drawn at start-up, while
the Wi-Fi text scrolls, and when the face changes to `idle`, `rest`, `wave` and
`happy`. It says nothing about how the display and the motors behave together
on real hardware, so keep an eye on the robot the first time.

## Licence

This guide is under the MIT licence, except the lines quoted from the Sesame
firmware, which remain under its
[Apache-2.0 licence](https://github.com/dorianborian/sesame-robot/blob/main/LICENSE).
