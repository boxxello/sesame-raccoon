# What this version adds

Sesame is a small four-legged robot with a face, **created by [Dorian Todd](https://www.doriantodd.com/)** and the
contributors of the original [Sesame robot](https://github.com/dorianborian/sesame-robot). This folder holds our additions to it: raccoon faces, a phone page with a joystick, smoother walking,
and pictures that show how to wire it by hand with a Waveshare ESP32-S3-Zero. Everything outside this folder
is the original project: if you like the robot, give them the star.

<p align="center">
  <img src="faces/images/raccoon.gif" width="49%" alt="Raccoon face that blinks and looks around">
  <img src="faces/images/boxer.gif" width="49%" alt="Boxing raccoon that trains">
</p>

| Folder | What is inside |
|---|---|
| [`build-pictures/`](build-pictures/) | 9 pictures for the wiring and the assembly, in building order |
| [`robot/sesame-s3zero/`](robot/sesame-s3zero/) | The program that runs on the robot |
| [`robot/test-sketches/`](robot/test-sketches/) | Small programs to test the board, the display and the motors during the wiring |
| [`robot/tools/`](robot/tools/) | PC programs: home Wi-Fi, update without a cable, remote commands, checks |
| [`robot/navigation/`](robot/navigation/) | PC program that guides the robot to a point, using a webcam |
| [`robot/tests/`](robot/tests/) | Checks that run on a PC, without the robot: [`run.sh`](robot/tests/run.sh) starts all of them |
| [`faces/`](faces/) | Raccoon, boxing raccoon and 9 eye moods for the 128x64 display |
| [`gripper/`](gripper/) | **Draft, never printed:** two fingers under the nose, moved by one MG90S |

## This branch: sideways like a crab, a faster run, and parts that are still drafts

**Tried on a real robot** on 30 December 2026, and measured with a webcam on a tiled floor:

| | Before | Now |
|---|---|---|
| **Sideways**, always looking ahead | it could not | 10 cm a second walking, 14 to 19 running |
| Run, ahead and back (four times each, in turn) | 19.9 and 17.8 cm a second | 21.6 and 19.7 |
| **Spin** | 5.3 seconds | 3.3 |

- **Sideways:** touch the button with two arrows next to the stick. Left and right on the stick now walk to the side instead of
  turning; ahead and back stay the same. **Crab**, among the moves, runs to both sides by itself. The two diagonal pairs of
  legs push opposite ways: what goes ahead and back cancels out. Our robot turned 22 to 33 degrees every time, because the
  front goes faster than the rear: now it learns by how much, with the balance sensor, and turns 7 at most, the first time after power-on, then less than 5.
- **The moves of the original project glide** to their poses: before, the legs snapped there.
- **Longer thighs:** if you mount thighs 15 mm longer, choose **Settings > Thighs > Long**. Never tried on a real robot.

> **The parts below have never been on a real robot.** The program with them runs on ours, but the parts are not mounted.

| New | Where it is connected | Without the part |
|---|---|---|
| **Stops in front of things**, 30 cm away. Turning and going back always work | VL53L0X or VL53L1X distance sensor, it finds out which one, on the wires of the display and of the balance sensor (I2C) | nothing changes |
| **Tail** that helps it get up after a fall | servo, signal on pin 1 | leave it off, as it is at the start |
| **Camera that turns**, from -80 to 80 degrees | servo, signal on pin 3 | leave it off |
| **Gripper** that picks things up from the floor ([draft](gripper/)) | servo, signal on pin 44 | leave it off, as it is at the start |
| **Life of its own:** small moves by itself, from the phone page | | |

The first time, with the legs off the ground and the tail and the camera not mounted: check that the servos turn the right
way. If not, change `TAIL_SIGN` in `tail.h`, `PAN_SIGN` in `pan.h` or `GRIP_SIGN` in `grip.h`. If the middle is askew, `TAIL_ZERO`, `PAN_ZERO` and `GRIP_ZERO`.

## Safety first

- **Never connect the battery and the USB cable together.** The diode does not protect the computer. Before you plug in the
  USB cable, switch off and unplug the battery.
- **Hands away.** The legs move as soon as a command arrives. Give commands only when nobody is touching the robot.
- **Use it on the floor, never on a table.** It walks, and after STOP its motors are off, so it can sink down.
- **The power switch is the only sure stop.** The STOP button travels over Wi-Fi: with a bad connection it can arrive late.
- The USB port does not charge the battery. Unplug the battery and use a charger made for it.

## What you need

- The parts of the original robot: see the [parts list](../hardware/bom/README.md) and the
  [printing guide](../hardware/printing/README.md).
- For our wiring: a Waveshare ESP32-S3-Zero, a perfboard, a 5 V UBEC, a capacitor, a diode and a switch. The exact list is in
  [`build-pictures`](build-pictures/README.md#parts-used-in-these-pictures).
- An MPU-6050 balance sensor. The robot walks without it, but then it cannot keep a straight line and **cannot notice a fall**.
- A PC with the Arduino IDE and a USB-C data cable.

Build it with the [official guide](../docs/build-guide/README.md) and our [pictures](build-pictures/) side by side.

[![The 9 building pictures](build-pictures/overview.png)](build-pictures/)

## Put the program on the robot

The first time you need the USB cable. **Battery unplugged.** With USB alone the display works and the motors do not.

### With the Arduino IDE

1. In **File > Preferences**, under *Additional boards manager URLs*, add
   `https://espressif.github.io/arduino-esp32/package_esp32_index.json`.
2. In the Boards Manager install **esp32 by Espressif Systems**, version 4.0.0.
3. In the Library Manager install: Adafruit GFX Library 2.0.1, Adafruit SSD1306 2.5.18, ESP32Servo 3.0.9, WebSockets 2.7.2
   (by Markus Sattler), FluxGarage RoboEyes 1.1.1, VL53L0X 1.3.1 and VL53L1X 1.3.1 (both by Pololu). Other versions may work: we did not try them.
4. [Download this repository](https://github.com/boxxello/sesame-raccoon) (**Code > Download ZIP**), unpack it and open
   `raccoon/robot/sesame-s3zero/sesame-s3zero.ino`.
5. In the **Tools** menu choose:

   | Setting | Value |
   |---|---|
   | Board | ESP32S3 Dev Module |
   | USB CDC On Boot | Enabled |
   | Flash Size | 4MB (32Mb) |
   | **Partition Scheme** | **Minimal SPIFFS (1.9MB APP with OTA/128KB SPIFFS)** |
   | PSRAM | QSPI PSRAM |

6. Connect the USB cable, choose the port and press **Upload**. No port? Unplug the cable, hold the **BOOT** button of the
   board, plug the cable in, then let go.

**Why that partition scheme.** The program is more than 1.33 million bytes. The default scheme has room for 1.31 million, so
the upload stops with *text section exceeds available space in board*. "Minimal SPIFFS" has room for 1.97 million, twice: the
second place is needed to update without a cable. Only an upload by USB writes the partition scheme. If your board was loaded
with another scheme, load it once more by USB before you try an update over Wi-Fi.

### With Arduino CLI

```
cd raccoon/robot/sesame-s3zero
arduino-cli compile --profile s3zero --output-dir build
arduino-cli upload --profile s3zero -p /dev/ttyACM0 --input-dir build
```

The first time it downloads the exact core and libraries, written in [`sketch.yaml`](robot/sesame-s3zero/sketch.yaml), without
touching the ones you already have.

`/dev/ttyACM0` is the usual port on Linux; `arduino-cli board list` shows yours. *Permission denied*? Run
`sudo usermod -aG dialout $USER` once, then log out and in again.

The pins are already the ones of our pictures: servos 4, 5, 6, 7, 10, 11, 12, 13; display and sensor SDA 8, SCL 9.

## Drive it with the phone

1. Unplug the USB cable. Put the robot on the floor **with its legs flat**, plug in the battery and switch it on. It does not
   move by itself. The program cannot feel where the legs are: with the first command a leg that you have bent jumps back to
   where it was. So do not bend the legs by hand, not even after a STOP. If you switched it off while it was standing, lay it
   down with its legs flat before you switch it on again.
2. Connect the phone to the Wi-Fi network **Sesame-Controller**, password `12345678`. If the phone says there is no Internet,
   stay connected.
3. The page usually opens by itself. If not, open `http://192.168.4.1`.
4. The page starts in Italian. Under **Opzioni** press **English**: the robot remembers it.
5. Press **Stand up**, then push the yellow stick.

<img src="images/phone-page.png" width="300" alt="The phone page: map, four tabs, stick, three speeds and the red STOP button">

Stick, speeds and **STOP** are always there, under your thumbs. The small button with two arrows next to the stick makes left
and right walk sideways instead of turning. Above them there are four pages: **Map**, **Moves**, **Faces**
and **Settings**; swipe or touch their names. While you drive they make room for the floor. The first line says what the robot
is doing and how long is left. Under **Settings** you can put the stick on the right.

The **map** shows the floor in squares, the robot, where it has been and the start (green flag). Turn it with a finger. The
squares are 40 cm wide, like the tiles of our floor: choose the size of yours under **Settings > Tiles**. It changes only
the drawing: the robot walks on any floor. **Back to the start** makes the robot walk back by itself; STOP, the stick or a fall end it. **The start is
here** puts the start where the robot is now: press it after you have carried the robot, because it does not notice. The
place is an estimate, from the steps and the balance sensor. Measured with a webcam on a tiled floor, walks with curves:
back at the start it was off by 6 cm (14 at worst) after walks of 0.3 to 1.6 metres, and by 9 cm (20 at worst) after 1.8
to 3.2 metres. The longer the walk, the bigger the error. With the webcam of the PC the [automatic
guide](robot/navigation/README.md) corrects place and direction, and adds the obstacles.

**Do the compass once**, or the way back will be off by more: each sensor counts some percent too few or too many degrees.
Under **Settings**, **Compass**: put the robot along a line of the floor, press **Turn 5 times**, straighten it with the stick if it
ends askew, then press **It is straight**. The robot remembers it.

**Keep level** holds the body flat while the floor under it tilts, for example on a board: it stands still and bends its
knees. The first time after power-on it nods, to learn where its nose is, so leave it on the floor for those 3 seconds. Flat
is how it was resting before its first order: **switch it on and press Stand up on a flat floor**, then put it on the board.
It makes up for about 8 degrees; on a steeper floor it does what it can. It stops by itself after 5 minutes.

**Settings** has two themes, language, PIN and the brightness of its screen. **Low power** makes
it sit down and save energy; it also does this by itself after 60 seconds sitting still. The battery percentage with a `~` is
only an estimate from the time of use: press **Battery charged** after every charge. **Advanced settings and Wi-Fi** opens the
page of the original project, in English only. There **Manual Motor Control** moves one leg at a time: make the robot sit down
first, while it stands the sliders are refused.

### What makes it stop

| What happens | What the robot does |
|---|---|
| You press **STOP** | All 8 motors off at once. It does not go back to standing first. If another phone, or the PC, is driving at that moment, it must let go and start again |
| You leave the page, or lock the phone, with your finger on the stick | The same as STOP |
| You lift your finger from the stick | Back to standing in 0.2 seconds, and it stays standing |
| The phone goes silent while you drive, also with an arrow of the advanced page | After 0.7 seconds, back to standing |
| The gamepad on the advanced page is switched off or unplugged while it drives | Back to standing |
| The phone that started a move closes the page or loses the Wi-Fi | The move ends and it goes back to standing. Noticing a lost phone can take 6 seconds |
| It falls over (only with the balance sensor) | After 0.6 seconds motors off, and HELP! on the display. Put it upright, then give a new command. If the fall pulls off the wire of the sensor, motors off too |
| The balance sensor stops answering during **Square** | Back to standing, and SENSOR? on the display. The other moves and the joystick go on **without the fall check** |
| The first command after it is switched on finds it leaning by more than 40 degrees | It does not move, and shows HELP!. Put it on the floor and wait 3 seconds. If it still shows HELP! while it is upright, switch it off and on |
| It stands for 5 minutes without a command | Motors off, without any movement |
| It restarts by itself while it stands, for example because the voltage drops: the display shows *Setting up WiFi...* | Motors off, no movement. But the next command would pull all the legs flat in one jump: first lay it down with its legs flat, hands away |

With the motors off our robot stayed up on its own legs, because the gears hold. Do not count on it.

**Dance** starts after a countdown and repeats until you press STOP or close the page.

The big red STOP is the one to trust. It leaves the phone in two ways at once, and on the advanced page it is also at the top of
the two panels, **Settings** and **Manual Motor Control**. A move that you pressed before a STOP does not start after it, even if
the Wi-Fi delivers it late: press it again. If a button seems to do nothing, press **STOP** before you go near the robot: on a
bad Wi-Fi the move can start some seconds later.

### Who can drive it: PIN and main password

- Anyone near the robot can join its own network, because the password `12345678` is public. **Change it on the phone page:
  Settings > The robot's own Wi-Fi > New password.** The robot makes one and writes it on its screen: it counts from the next
  power-on, and the screen shows it again when the robot is not on your home Wi-Fi.
- **PIN:** 4 digits, chosen on the phone page. Off until you set it. The robot then asks every phone, except those that come
  through your saved home Wi-Fi: use a home network you trust.
- **Main password:** the update password that you save with the cable (next section). It always works in place of the PIN, for
  example if you forget it. It does not travel: the phone sends only a proof that it knows it, good for one time.
- After 5 wrong tries the robot refuses every PIN for one minute. The main password still opens.
- Forgot the PIN and never saved a main password? Load the program again by USB, with **Tools > Erase All Flash Before Sketch
  Upload > Enabled**. This erases all the settings of the robot.
- **STOP always works**, also without the PIN and during that minute.
- A website open in your browser cannot move the robot: it obeys only its own pages, and programs such as Python or curl.

## Connect it to your home Wi-Fi

Then the phone keeps its Internet connection and you can update the robot without a cable. The program we use for this needs
Linux with NetworkManager. You do it once, with the USB cable and the **battery unplugged**.

1. In the folder `raccoon`, copy `.env.example` to `.env` and fill in the two values:
   - `SESAME_OTA_PASSWORD`: a new password of at least 12 characters. This is the main password. Keep it safe.
   - `SESAME_WIFI_PROFILE`: the name of your Wi-Fi as `nmcli connection show` lists it.
2. Run `python3 robot/tools/setup_wifi.py`. It must answer `home saved`.
3. Unplug the USB cable, plug in the battery and switch on. The display shows the new address. From a phone or PC on the same
   Wi-Fi open `http://sesame-robot.local`; if it does not open, use the address on the display.

The Wi-Fi password and the main password are stored in the board, not in the program. `.env` stays on your PC: never share it.

After one minute at home the robot switches its own network off, unless somebody is using it. If it loses the home Wi-Fi, it
switches it on again.

Without Linux: open **Advanced settings and Wi-Fi** on the phone page and choose your Wi-Fi there. This lasts only until you
switch the robot off, and updates without a cable do not work.

## Update it without a cable

The robot must be on the home Wi-Fi and the main password must be saved (section above). In `raccoon/robot`, compile as shown
above, then:

```
python3 tools/update.py
```

**The robot sits down first**, because it refuses an update while the motors are on. `python3 tools/update.py now` does not
move it: use it when the robot is already sitting. If the update breaks off halfway, the old program stays.

**Leave it on for a minute after the update.** The new program is on trial: the robot keeps it after a minute without a restart
and with somebody able to reach it. If it breaks down before, or you switch the robot off, the old one comes back by itself.

After an update **close the robot's pages on every phone and open them again**: a page left open is still the old one. If you use
the webcam guide, start it again too: the program and the PC programs must be of the same version.

## The taller cover

Our robot wears a top cover 20 mm taller than the official one, because the hand-made wiring needs more room. Its files are
not in this repository: if you would like them, open an issue and ask. The program does not depend on the cover.

## What was tested

**On one real robot**, with earlier versions of this program: the 8 motors, joystick, walking and turning, most moves, faces
and both themes, straight walking with the balance sensor, low power, home Wi-Fi, update without a cable. It stopped with
STOP, when the phone went silent and when the phone disconnected; with this version, also while it walks sideways: motors off
within a tenth of a second after STOP, still within 0.7 seconds when the phone goes silent. With all motors switched off while standing, it stayed up.

**Only on a PC**, with this same program running on simulated parts: the newest safety changes (STOP that switches the motors
off, also against another phone that keeps driving, the fall check during every move and at the first command, the motors that
come on one at a time, the motors off after 5 minutes), the arrows, gamepad and sliders of the advanced page, the PIN, the
language button, the check that rejects other websites, and the current version of the webcam guide.

**Never tested:** a real fall, the robot's own network coming back when the home Wi-Fi is lost, an update that breaks off
halfway, how long the battery lasts, our taller cover v4. We do not know that our printed cover closes with all the wires and screws in place.

If you try it, keep the switch within reach the first time.

## If you change something

```
cd raccoon
uv run --group dev ruff check .            # style
uv run --group dev ruff format .
cd robot/tests && uv run --group dev ./run.sh   # all the checks, without a robot
```

Work on a branch and open a pull request: GitHub runs the same checks and compiles the robot program. Every pull request
becomes **one commit** on `main`, with its title as the text.

**A new release:** change `version` in [`pyproject.toml`](pyproject.toml) with a pull request, then put the tag on `main`
(`git tag v0.1.0 && git push origin v0.1.0`). GitHub compiles the program and prepares a draft of the release, to read and
publish by hand.

## Licences

Unofficial version, not made or checked by the Sesame project.

| Part | Licence |
|---|---|
| Robot program, test sketches, PC programs, build pictures and gripper | Apache-2.0, like the original project: [LICENSE](../LICENSE) |
| Our drawings and their player: [`faces/`](faces/) and the copies `raccoon.h`, `boxer.h` and `FaceStep.h` in the robot program | MIT: [faces/LICENSE](faces/LICENSE) |
| `faces/examples/EyeMoods`, `faces/tools/render_eyes` and the pictures in `faces/images/eyes` | GPL-3.0-or-later: [text](faces/LICENSES/GPL-3.0.txt) |
| **The compiled robot program** (the `.bin` file) | GPL-3.0-or-later as a whole, because it contains the RoboEyes library |

In practice: you can use the robot as you like. If you give somebody the compiled program, or a robot with the program inside,
you must also give them its source code under the GPL. Sharing the source files, as here, follows the table.

- From the [original project](https://github.com/dorianborian/sesame-robot) by Dorian Todd and its contributors, Apache-2.0 (list in [NOTICE](NOTICE)): `sesame-s3zero.ino`, `movement-sequences.h`, `captive-portal.h` and
  `test-board.ino`, all changed by us, with a note at the top; `face-bitmaps.h`, not changed; and the cover that ours starts
  from. Version used: `fe4a1aa`.
- [FluxGarage RoboEyes](https://github.com/FluxGarage/RoboEyes) by Dennis Hoelscher, GPL-3.0-or-later, draws the eye moods.
- Other libraries in the compiled program: ESP32Servo and WebSockets (LGPL-2.1), Adafruit GFX and SSD1306 (BSD), Adafruit
  BusIO (MIT), Pololu VL53L0X and VL53L1X (MIT, with parts by STMicroelectronics under BSD).
- The webcam guide can use the [YOLOv10n model](https://huggingface.co/onnx-community/yolov10n) to find people. It is not
  included here and is under AGPL-3.0.
