A modified version of the [Sesame robot](https://github.com/dorianborian/sesame-robot) by Dorian Todd and its contributors, for the Waveshare ESP32-S3-Zero. Unofficial.

| File | What it is for |
|---|---|
| `...-usb.bin` | the first time, by USB with the battery unplugged: `esptool --chip esp32s3 write-flash 0x0 FILE`. It erases the settings saved in the robot |
| `...-update.bin` | the next times, over Wi-Fi: see [Update it without a cable](https://github.com/boxxello/sesame-raccoon/blob/main/raccoon/README.md#update-it-without-a-cable) |
| `gripper-draft-...zip` | the gripper: a draft, never printed |
| `SHA256SUMS` | to check the downloads |

The pins are the ones of our [pictures](https://github.com/boxxello/sesame-raccoon/tree/main/raccoon/build-pictures): do not load it on another wiring. The compiled program is under GPL-3.0-or-later; its source is the "Source code" of this page.
