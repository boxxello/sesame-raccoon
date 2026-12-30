# PC tools

Small programs to update, drive and check the robot from a PC. They need Python 3 on Linux and the packages in [`pyproject.toml`](../../pyproject.toml): [`../navigation/README.md`](../navigation/README.md) shows how to install them. `update.py`, `setup_wifi.py`, `command.py`, `turn_motors.py` and `network_moves.py` need no packages.

- Over Wi-Fi they use `sesame-robot.local`, or the address in the `SESAME_IP` environment variable.
- On USB, "no permission": run `sudo usermod -aG dialout $USER` once, then log out and in again.
- Over USB they look for the only Espressif board connected. With more than one, write the port in `SESAME_TTY` (example: `SESAME_TTY=/dev/ttyACM0`).
- `update.py` and `setup_wifi.py` read the passwords from `raccoon/.env`: copy `raccoon/.env.example` and fill it in.
- The programs marked "webcam" read the image saved by `../navigation/webcam.sh start`.

**Before you run a program that moves the robot, put it on the floor and keep your hands away.**

- **To stop it: Ctrl+C**, or `network_moves.py stop` from another terminal. The motors go off at once and the robot can sag. If you read "STOP NOT CONFIRMED", turn it off by hand.
- `network_moves.py` ends before the robot does: with `dance`, Ctrl+C is not enough, use `network_moves.py stop`. For the `test-board` sketch use `command.py stop`.
- `walk_tour.py` and `test_drive.py` send the walking command again every tenth of a second, and only while they see the robot. If the PC or the Wi-Fi stops, the robot stops within 0.7 seconds. If somebody presses STOP on a phone, they end.
- In both, the first walk must be forward or backward: if what they follow does not move, it is not the robot and they end. Take shoes and boxes out of the picture.
- The checks end with an error (exit code other than 0) if the robot does not do its part.

| File | What it does | Needs | Moves the robot |
|---|---|---|---|
| `update.py [address] [now]` | uploads the program without a cable, from `../sesame-s3zero/build` | `curl`, `.env` | **yes**, sits down first; no with `now` |
| `setup_wifi.py [profile]` | writes the home Wi-Fi and the update password to the board, once | USB cable, NetworkManager, `.env` | no |
| `command.py COMMAND ...` | talks to the `test-board` sketch | USB cable | **yes**, except `i2c` and `stop` |
| `turn_motors.py [minutes] [names]` | turns the motors one at a time and leaves them in the middle; on Ctrl+C they go off where they are. **Only before you solder the diode**: see [USB and battery](../test-sketches/README.md). Afterwards try the motors from the phone page | USB cable and battery | **yes** |
| `network_moves.py up, down, dance, stop, status` | slow moves over Wi-Fi; the dance repeats for 2 minutes | | **yes**, except `status` |
| `walk_tour.py "up forward:3 left:2 down"` | a walk watched by the webcam; without arguments it only looks for the robot | webcam | **yes**, with a tour |
| `test_drive.py "p up; m 1; g 0 1 3; p down 3"` | the joystick from the PC, watched by the webcam | webcam | **yes** |
| `test_safety.py` | the robot must stop when the phone goes silent or disconnects, and on STOP | | **yes**, it walks and runs |
| `test_safety_more.py` | same from sitting, plus wrong commands | | **yes** |
| `test_theme.py OUT.png` | photos of the screen while it boxes, and theme change | | **yes** |
| `test_low_power.py` | falls asleep, still answers, wakes up | | **yes**, sits down |
| `screen_photos.py OUT.png NAME:DELAY ...` | photos of the robot's screen with the chosen faces | | only with the name `race` |
| `measure_step.py SECONDS` | speed of the robot from the last seconds of video; the tile corners in the file fit one webcam position | webcam, `ffmpeg` | no |
| `wifi_waves.py record SECONDS FILE.npz` | records the Wi-Fi waves heard by the robot | `ping` | no |
| `wifi_waves_wall.py FILE.npz` | does it feel a person walking behind a wall? | `ping` | no |
| `wifi_waves_live.py [seconds] [FILE.npz]` | live window with webcam and Wi-Fi waves | webcam, `ping`, `ffplay` | no |
| `link.py`, `usb.py` | used by the others: Wi-Fi and STOP, USB cable | | |
| `../tests/run.sh` | **run it after every change**: checks the robot program, the phone page and these programs on the PC, about a minute | `g++`; for the page Chrome and `playwright` | no |
| `test_dance.cpp`, `test_wave.cpp`, `test_directions.cpp` | check angles, speeds and walking directions on the PC, without the robot | `g++` | no |
