# Sesame Raccoon Faces

Animated raccoon faces for the 128x64 OLED display of the
[Sesame robot](https://github.com/dorianborian/sesame-robot), or of any ESP32
project with the same display.

<p align="center">
  <img src="images/raccoon.gif" width="768" alt="Raccoon face in white pixels on black: it breathes, blinks, looks left and right, sniffs, twitches its ears, winks, sticks its tongue out and dozes off">
</p>

This is an unofficial community add-on. It is not made or endorsed by the
Sesame project.

## Boxing training

The same raccoon with a headband and gloves: a few punches, the jump rope, a
pause to catch its breath, a climb into view one step at a time and a little
victory.

<p align="center">
  <img src="images/boxer.gif" width="512" alt="The raccoon boxing: the words ROUND 1, punches towards the viewer, jump rope, out of breath, rising into view from the bottom edge, arms up in victory, a bandage on the brow">
</p>

## Nine eye moods

A separate example, for when you want just the eyes. Eight of the moods are
drawn by the [FluxGarage RoboEyes](https://github.com/FluxGarage/RoboEyes)
library, with our settings; the hearts are ours.

<table>
  <tr>
    <td align="center"><img src="images/eyes/happy.gif" width="256" alt="Happy eyes, curved upwards, bouncing"><br>happy</td>
    <td align="center"><img src="images/eyes/love.gif" width="256" alt="Two beating hearts"><br>love</td>
    <td align="center"><img src="images/eyes/surprised.gif" width="256" alt="Tall, wide open eyes"><br>surprised</td>
  </tr>
  <tr>
    <td align="center"><img src="images/eyes/sad.gif" width="256" alt="Drooping eyes, low on the display"><br>sad</td>
    <td align="center"><img src="images/eyes/angry.gif" width="256" alt="Frowning eyes that tremble"><br>angry</td>
    <td align="center"><img src="images/eyes/sleepy.gif" width="256" alt="Half closed eyes that blink often"><br>sleepy</td>
  </tr>
  <tr>
    <td align="center"><img src="images/eyes/curious.gif" width="256" alt="Eyes that look around, the outer one growing"><br>curious</td>
    <td align="center"><img src="images/eyes/wink.gif" width="256" alt="One eye closing"><br>wink</td>
    <td align="center"><img src="images/eyes/confused.gif" width="256" alt="Eyes shaking left and right"><br>confused</td>
  </tr>
</table>

## Every drawing

The raccoon scene is made of 12 drawings and lasts about 44 seconds:

![The 12 raccoon drawings, numbered from 0 to 11](images/raccoon_sheet.png)

The boxing scene is made of 16 drawings and lasts about 22 seconds:

![The 16 boxer drawings, numbered from 0 to 15](images/boxer_sheet.png)

The numbers are the ones to use in the code. Left and right are as you look at
the display. There is also [a sheet of the eye moods](images/eyes/sheet.png).

## Use it in your own sketch

You need an ESP32 board and a 128x64 SSD1306 display connected over I2C.

1. Download this repository as a ZIP (**Code > Download ZIP** on its first page)
   and unpack it.
2. Copy its folder `raccoon/faces` into the folder `libraries` of your Arduino
   sketches (usually `Documents/Arduino/libraries`, on Linux
   `~/Arduino/libraries`), then close and open the Arduino IDE again. Do not use
   **Add .ZIP Library...** with the whole ZIP: the library is only this folder.
3. In the Library Manager, install **Adafruit SSD1306** and **Adafruit GFX
   Library**.
4. Open **File > Examples > Sesame Raccoon Faces > RaccoonDemo** and upload it.
   It shows the two scenes in turn.

With Arduino CLI you do not need step 2. In the folder `raccoon/faces`, run:

```
arduino-cli compile -b esp32:esp32:esp32s3 --library . examples/RaccoonDemo
```

The demo uses the usual I2C pins of the board you select (8 and 9 on the
Waveshare ESP32-S3-Zero, like our robot) and the display address 0x3C. If yours
are different, change them at the top of the sketch.

The shortest sketch looks like this:

```cpp
#include <Wire.h>
#include <RaccoonFaces.h>

Adafruit_SSD1306 display(128, 64, &Wire, -1);
RaccoonFaces face(display);

void setup() {
  Wire.begin(8, 9);  // SDA and SCL: the pins your display is wired to
  display.begin(SSD1306_SWITCHCAPVCC, 0x3C);
  face.play(RaccoonFaces::RACCOON);  // or RaccoonFaces::BOXER
}

void loop() {
  face.update();  // never waits, so your own code can go here too
}
```

To hold a single drawing, use its number from the sheets:
`face.show(RaccoonFaces::RACCOON, 8)` is the wink. The other functions are
explained in [src/RaccoonFaces.h](src/RaccoonFaces.h).

For the eye moods, also install **FluxGarage RoboEyes** and open the
**EyeMoods** example. Set the two pin numbers at the top of that sketch before
you upload it: they are 8 and 9, which suits many ESP32-S3 boards but not the
classic ESP32 (usually 21 and 22).

## Use it on a Sesame robot

[Our own robot program](../robot/sesame-s3zero) already has all these faces.

If you prefer the stock Sesame firmware,
[docs/use-with-sesame.md](docs/use-with-sesame.md) explains how to make the
raccoon its resting face: copy four files and make six small edits. The other faces and the code that moves the motors stay as
they are.

## Change it or draw your own

The drawings are not edited by hand. Two Python scripts draw them and write the
headers in `src` and the pictures in `images`. On Linux, run these commands in
this folder, `raccoon/faces`:

```
python3 -m venv .venv
. .venv/bin/activate
pip install -r generator/requirements.txt
python3 generator/make_raccoon.py
python3 generator/make_boxer.py
```

They need the DejaVu fonts and Python's venv module (on Debian and Ubuntu:
`sudo apt install fonts-dejavu-core python3-venv`). `requirements.txt` asks for
the exact Pillow version used here, because other versions can change a few edge
pixels of the boxer. If pip cannot install that version, as happens with Python
3.14, use `pip install Pillow` instead.

A good first change is a new expression. In `generator/make_raccoon.py`, add a
line to the `DRAWINGS` list:

```python
    ("suspicious", raccoon_face("half", "half", look_x=2)),
```

then show it somewhere in the scene, for 1200 milliseconds:

```python
show("suspicious", 1200)
```

Run the script and look at `images/raccoon.gif` before you upload anything. The
options of `raccoon_face()` and the shapes themselves are in
`generator/drawing.py`. Each drawing takes 1 KB of flash.

The eye GIFs are made by running the real example on a computer:
see [tools/render_eyes](tools/render_eyes/README.md).

## What was tested and what was not

**On a real robot.** The raccoon scene, the boxing scene and the eye moods ran
on a Sesame with an ESP32-S3-Zero and a 128x64 SSD1306 display, inside
[our own modified firmware](../robot/sesame-s3zero). The drawings and the timing
in `src` are identical to the ones that ran there. The EyeMoods example has
three small corrections made afterwards: the eyes are better centred, a laugh or
a shake stops when the mood changes, and the hearts no longer have a small notch
on their sides.

**Compiled, but not yet run on hardware.**

- RaccoonDemo, for ESP32, ESP32-S3 and the Waveshare ESP32-S3-Zero
- the short sketch above, for ESP32-S3
- EyeMoods, for ESP32-S3 only
- the stock Sesame firmware with the edits described in `docs`, for ESP32-S3
  and LOLIN S2 Mini

This was done with the ESP32 board package 4.0.0, Adafruit SSD1306 2.5.18,
Adafruit GFX Library 2.0.1 and FluxGarage RoboEyes 1.1.1. For ESP32-S3,
RaccoonDemo takes 375,857 bytes of flash, 28% of the default program space.

**On a PC only.** The player in `RaccoonFaces.h` was run with a simulated clock
and a stand-in for the display, to check that every step has the right drawing,
position and duration.

**Not tested.** Boards other than ESP32, and displays other than the SSD1306.

The raccoon and boxer GIFs keep the timing of the code; the raccoon GIF starts
partway through the scene, at the wink. The speed of the eye GIFs is an
estimate, because it depends on how fast the display receives each frame.

If you try it on your own board, an issue saying what worked and what did not is
welcome.

## Credits

- [Sesame robot](https://github.com/dorianborian/sesame-robot), created by
  Dorian Todd, Apache-2.0. The faces were drawn for it. None of its artwork is
  included here; the guide in `docs` quotes a few lines of its firmware.
- [FluxGarage RoboEyes](https://github.com/FluxGarage/RoboEyes) by Dennis
  Hoelscher, GPL-3.0-or-later. It draws and animates the eye moods, except the
  hearts. You install it separately.
- [Adafruit SSD1306](https://github.com/adafruit/Adafruit_SSD1306) and
  [Adafruit GFX Library](https://github.com/adafruit/Adafruit-GFX-Library) by
  Adafruit Industries, BSD licence. They drive the display. You install them
  separately.
- The words "ROUND 1" are set in DejaVu Sans Bold, from the
  [DejaVu fonts](https://dejavu-fonts.github.io/).

The raccoon and the boxer are original drawings, made for this project with the
scripts in `generator`.

## Licences

| Part | Licence | Full text |
|---|---|---|
| `src`, `generator`, `docs`, `examples/RaccoonDemo`, the raccoon and boxer pictures, and everything not listed below | MIT | [LICENSE](LICENSE) |
| `examples/EyeMoods`, `tools/render_eyes` and the pictures they make in `images/eyes` | GPL-3.0-or-later | [LICENSES/GPL-3.0.txt](LICENSES/GPL-3.0.txt) |

The lines quoted from the Sesame firmware in `docs/use-with-sesame.md` remain
under its Apache-2.0 licence.

The eye moods have a different licence because they are built on RoboEyes, which
is under the GPL. Nothing in `src` uses RoboEyes, so you can use the raccoon
faces under MIT alone. If you share a program that includes the eye moods, that
whole program has to follow the GPL.
