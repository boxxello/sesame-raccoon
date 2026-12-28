# render_eyes

Makes the pictures in `images/eyes` by running the EyeMoods sketch on a computer.

`EyeMoods.ino`, the FluxGarage RoboEyes header and `Adafruit_GFX.cpp` are compiled
with g++ exactly as they are. Only the board is replaced: the `stub` folder supplies
a clock moved by hand, a `random()` with a fixed seed and a 128x64 pixel buffer.
So the GIFs show what the code draws, not a redrawing of it.

You need g++, Python 3, Pillow 10.1 or newer, and the two libraries installed for Arduino.

    python3 render.py --libraries <your Arduino libraries folder>

You can also set `ARDUINO_LIBRARIES`, or give the two folders separately with
`--roboeyes` and `--gfx`. The same seed and the same library versions give the same files.
The published images were made with RoboEyes 1.1.1 and Adafruit GFX 2.0.1.

About speed: the sketch asks for at most 20 frames per second, but it also has to wait
while each frame travels to the display. The renderer counts 24 ms for that, a value
calculated for I2C at 400 kHz and not measured on a board, which gives one frame every
74 ms. Change it with `--display-ms`.

Licence: GPL-3.0-or-later, see `LICENSE`. FluxGarage RoboEyes is
Copyright (C) 2024-2025 Dennis Hoelscher, https://github.com/FluxGarage/RoboEyes
