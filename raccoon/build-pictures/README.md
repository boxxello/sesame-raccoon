# Sesame build pictures: ESP32-S3-Zero and a perfboard

These are unofficial helper pictures for building the open-source [Sesame robot](https://github.com/dorianborian/sesame-robot)
with a Waveshare ESP32-S3-Zero and a hand-soldered perfboard, instead of the official board. They are made for beginners.
They do not replace the [official build guide](../../docs/build-guide/README.md): use them next to it.

The Sesame project did not make or check these pictures.

![Overview of the 9 pictures](overview.png)

## The pictures, in building order

| Picture | What it shows |
|---|---|
| [01-wiring-overview.png](01-wiring-overview.png) | The whole circuit. Look at it first, keep it open. |
| [02-join-two-wires.png](02-join-two-wires.png) | How to join two wires, with the sleeve put on before soldering. |
| [03-battery-switch-ubec.png](03-battery-switch-ubec.png) | How to find + and − with a meter, and how to check the UBEC output. The perfboard joint and the switch come later: the picture says when. |
| [04-perfboard-map.png](04-perfboard-map.png) | Which hole of the perfboard does what, the order of soldering, two tests, and where to cut the board. |
| [05-signal-wires.png](05-signal-wires.png) | The 8 signal wires, from the servo plugs to the ESP32, and the pins in the program. |
| [06-display-and-balance-sensor.png](06-display-and-balance-sensor.png) | Display and balance sensor on the same 4 wires. |
| [03-battery-switch-ubec.png](03-battery-switch-ubec.png) again | Now the switch: press it into the cover first, then solder its wires. |
| [07-diode.png](07-diode.png) | The diode between the +5 V rail and the ESP32. Fit it last, after the other joints are checked. |
| [08-zip-tie.png](08-zip-tie.png) | How to fold and tie the spare servo wire, and why the leg wires stay loose. |
| [09-what-goes-where.png](09-what-goes-where.png) | Where each part goes inside our taller top cover ([`cover/v2`](../cover/v2)), and how to close it. |

## Parts used in these pictures

For the servos, the printed parts and the rest, see the [parts list of the Sesame project](../../hardware/bom/README.md).

- Waveshare ESP32-S3-Zero
- Perfboard 3 x 7 cm, 10 x 24 holes, with letters and numbers printed on it
- 3 strips of 9 header pins
- 2S battery, 7.4 V, with a plug cable that fits it, and a charger made for it
- UBEC, 5 V 3 A output, input made for a 2S battery
- Rocker switch that fits the rear hole of the cover
- Capacitor 1000 uF, 16 V
- Diode 1N5822
- OLED display, 128 x 64, SSD1306, I2C address 0x3C
- MPU-6050 balance sensor (optional)
- Wire: 22 AWG red and black for power, 30 AWG for the signals
- Heat-shrink sleeve, insulating tape, thick double-sided foam tape, small zip ties
- Self-threading screws M2 x 6 (the official guide uses M2 x 5)
- Multimeter and soldering iron

## The program

**Ready to use:** our program in [`robot/sesame-s3zero`](../robot/sesame-s3zero) already has the pins of these pictures. How to
load it is in [the main page of this folder](../README.md#put-the-program-on-the-robot).

**Alternative:** the official firmware, [`sesame-firmware-main.ino`](../../firmware/sesame-firmware-main.ino). It comes set for
another board, the Lolin S2 Mini. With those pins this wiring does not work: the display stays dark and servo signals go to the
wrong pins. Before you load it, use the lines marked **Distro Board V3.2**:

```cpp
#define I2C_SDA 8
#define I2C_SCL 9
const int servoPins[8] = {4, 5, 6, 7, 10, 11, 12, 13};
```

Put `//` in front of the S2 Mini lines (`I2C_SDA 33`, `I2C_SCL 35` and `servoPins[8] = {1, 2, 4, 6, 8, 10, 13, 14}`).
We read this in version `fe4a1aa` of the official project.

Load the program over USB with the battery unplugged.

## Safety

**Never connect USB while the battery is on, not even with the diode fitted.** The diode does not protect the computer:
5 V from the battery side can still reach the USB port. To use USB, switch off, unplug the battery, then plug in the cable.

- Unplug the battery and USB before you solder or cut.
- Trust the meter, not the wire colours. Battery plugs with red and black swapped exist: the one used here was like that.
- Never connect the battery straight to the perfboard. It must go through the UBEC.
- The display and the balance sensor use 3.3 V, never 5 V.
- The USB port does not charge the battery. Use a charger made for your battery.
- Wrong wiring can burn parts or start a fire. Check every step yourself. You use these pictures at your own risk.

## What was checked on one real robot

- Each of the 8 servos moves on its own plug, with the pins shown in the pictures.
- The robot starts from the battery alone, with the diode fitted. It stands and walks.
- The UBEC gave 5.3 V with nothing connected to it.
- Display and balance sensor answer on the same 4 wires (addresses 0x3C and 0x68), and the display shows a picture.
- No contact between rows 8, 9 and 10 of the perfboard.
- The taller cover printed without errors.

This is one robot only. Your parts may be different.

## What was not checked

- **Switch.** Pictures 1 and 3 show it in the + wire. On the real robot it is in the − wire. Both break the circuit, but the
  drawn version is not the one that was tested.
- **UBEC wires on the perfboard.** Soldering them to J9 (+5 V) and J10 (ground) is our proposal. J9 and J10 are on the right
  rails, but we have no record of how this joint was made on the real robot.
- **Cutting the perfboard at column P.** The length comes from the 3D model. The finished cut is not confirmed.
- **The closed cover.** The places in picture 9 come from the 3D model. Closing it with all the parts and screws is not
  confirmed. The order of steps 4 to 7 in picture 9 was not tried either.
- **UBEC next to the capacitor.** In picture 9 they overlap by about 1 mm. The capacitor size is an estimate. Fit both dry.
- **Battery plug through the side opening.** We did not check that the cable is long enough.
- **About 6 cm of free wire at each leg.** Calculated on the 3D model, not tried.
- **5 V reaching the USB port through the diode.** Calculated, not measured. Follow the USB rule anyway.

The balance sensor is optional: the robot stands and walks without it. With our program it keeps the robot straight and stops the
motors after a fall. The official firmware does not read it.

## Draw the pictures again

You need Python 3, Pillow and the DejaVu fonts, normal and condensed, in `/usr/share/fonts/truetype/dejavu/`.
On Debian or Ubuntu: `sudo apt install python3-pil fonts-dejavu-core fonts-dejavu-extra`.

```bash
cd draw
python3 electrical.py    # pictures 01 and 03 to 07
python3 assembly.py      # pictures 02, 08 and 09, then overview.png
```

## Credits and licence

- The robot, its frame, its cover and its guides come from the
  [Sesame robot project](https://github.com/dorianborian/sesame-robot), licensed under Apache-2.0.
- The taller cover in picture 9 is a changed version of the official top cover: 20 mm taller, with side vents, a front
  opening and two small shelves for the UBEC. Its files are in [`cover/v2`](../cover/v2). The outlines of the frame and the
  battery lid are cuts through the official parts.
- All pictures are drawn by the code in `draw/`. They contain no photos and no official figures.

The pictures and the code in `draw/` are under the same Apache-2.0 licence as the Sesame project: see [LICENSE](LICENSE).
