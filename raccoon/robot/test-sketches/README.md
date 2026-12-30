# Test sketches

Small programs to check the board, the display and the motors while you wire the robot. They are for the pins of our
[build pictures](../../build-pictures/). Use the board settings of the [main page](../../README.md#put-the-program-on-the-robot)
and open the Serial Monitor at 115200, with a new line at the end of each command.

| Sketch | What it does | Needs | Moves the motors |
|---|---|---|---|
| `test-solder` | says which holes touch ground, 3.3 V or each other, then looks for the display. **Start with this one** | USB only | no |
| `test-screen` | writes HELLO on the display and blinks two eyes | USB only | no |
| `test-distance` | says if a distance sensor is a VL53L0X or a VL53L1X, and shows what it reads. Try it **before** you solder it in the robot. Needs the libraries VL53L0X and VL53L1X by Pololu | USB only, 4 wires | no |
| `test-battery` | checks the two resistors that let the robot read its battery, and gives the number to send it. On 3V3 first, then on 5V, **never on the battery**: the drawing is at the top of the file | USB only, 47k and 10k | no |
| `test-board` | commands `3,90`, `test,3`, `rest`, `stand`, `i2c`, `stop` | USB, and power for the motors | **yes**, on command |
| `test-motors` | `1` to `8` moves one motor, `9` all in turn, `0` stops | USB, and power for the motors | **yes**, on command |
| `test-signal` | measures the signal of each motor hole. Plug in **only one motor** | USB, and power for the motors | **yes, by itself** as soon as it starts, for 5 minutes |

**USB and battery.** The last three of the table need the USB cable for the messages and the battery for the motors. This is allowed **only
before you solder the diode** (picture 7): until then the USB cable feeds only the board, and the battery feeds only the
motors. After the diode is soldered never use them together: test the motors from the phone page, with the battery alone.

Keep the servo horns free and your hands away while the motors move. When you have finished, load the real program again.
