# Automatic guide

The PC's webcam looks at the floor, the PC works out the way and the robot only receives the joystick commands over Wi-Fi, as it does from the phone. Everything runs on the PC's processor, without a graphics card. The floor must have square tiles with visible joints: the unit of every distance is one tile.

## What it needs

- The robot on the same Wi-Fi as the PC. The address is `sesame-robot.local`, or the one in the `SESAME_IP` environment variable.
- A Linux PC with a webcam on `/dev/video0`, `ffmpeg`, `v4l2-ctl` and `systemd` (for `webcam.sh`).
- Python 3.10 or newer, and the packages listed in [`pyproject.toml`](../../pyproject.toml).
  - With [uv](https://docs.astral.sh/uv/) there is nothing to install: write `uv run` in place of `python3`, for example `uv run page.py`.
  - Without uv, once, from this folder:

    ```bash
    python3 -m venv ~/sesame-venv
    source ~/sesame-venv/bin/activate      # again in every new terminal
    pip install ../..
    ```

- **The size of your tiles.** Without it the programs take 40 cm, as on our floor, and with other tiles all the distances are wrong: the robot would pass too close to things. Measure from one joint to the next, in cm, and write it in every new terminal before starting a program:

  ```bash
  export SESAME_TILE_CM=30
  ```

  Tried on a real floor only with 40 cm, on drawn floors also with 30, 45 and 60 cm. The tiles must be square. On wood, carpet or a floor without joints this guide does not work; the joystick and the rest of the robot do.
- Only for "Come to me": a model that recognises people. It is the ONNX file of [onnx-community/yolov10n](https://huggingface.co/onnx-community/yolov10n), to save as `~/.cache/sesame-navigation/people.onnx`. It is not included here: the original YOLOv10 has the AGPL-3.0 licence. Without it the page says so and everything else works.
- The robot program and these programs must be of the same version: update both together.

Videos, pictures and the remembered direction of the robot go in `~/.cache/sesame-navigation/`.

## How to use it

1. `./webcam.sh start` turns the webcam on.
2. `python3 page.py` starts the page: http://127.0.0.1:8793, only from this PC.
3. Put the robot in the middle of the picture. **The yellow frame must be around the robot.** If there are more frames, it does not know which one is the robot: click on the robot, or take the other things away.
4. Keep your hands away: it stands up and walks as soon as you click. Click on the floor and the robot goes there, around the obstacles. **Come to me** sends it to a person. If it recognises nobody it asks for a click: it never walks towards something only because it moves.
5. **STOP**, the space bar or Esc turn the motors off at once: the robot can sag. Only a new click starts it again. If the page says "STOP NOT CONFIRMED", turn the robot off by hand.

What it does by itself:

- It walks only while it sees the robot: after 0.6 seconds without seeing it, no more walking commands. It never goes backwards to look for it.
- If the robot is cut by the edge of the picture when you click, it makes one slow step of 1 second at most. Then it must be all in the picture, otherwise it stops and asks you to put it in the middle.
- It stops when the robot falls, disconnects or does not move on, when its balance sensor or the webcam gives nothing new, when somebody stops it from the phone, and after 60 seconds (90 for "Come to me").
- It refuses a point on an obstacle, outside the picture or without a free way.
- If the PC goes silent, the robot stops within 0.7 seconds.
- It keeps the map on the robot's phone page right: its real place, and the things on the floor as obstacles.

These are programs, not a safety device: they see only what the webcam frames.

## Programs

Run them from this folder.

| File | What it does | Needs | Moves the robot |
|---|---|---|---|
| `page.py` | the page with the image, click to go | webcam, robot | **yes**, on click |
| `test_go.py X,Y ...` | walks to points given in tiles; without points it only plans a path | webcam, robot | **yes**, with points |
| `simulated_robot.py SEED PHOTO` | tries the navigator with a simulated robot on a photo of the floor. SEED is any number: it chooses start and goal. **Use it before every change** | a photo of the empty floor | no |
| `../tests/run.sh` | checks of the guide, of the other PC programs and of the robot program, about a minute. **Run it after every change** | see the top of the file | no |
| `test_map.py` | shows what it takes for objects | webcam | no |
| `test_floor.py` | shows the tile grid it found | webcam | no |
| `from_video.py CLIP.mp4` | prints where the robot is in a recorded clip | a clip | no |
| `one_photo.py PHOTO EMPTY` | prints the objects in a photo, compared with the empty floor | two photos | no |
| `crop_robot.py PHOTO EMPTY` | cuts the robot out of a photo and writes `robot.png` for the simulator | two photos | no |
| `people.py PHOTO ...` | finds people in photos | the YOLOv10n model | no |
| `webcam.sh start`, `stop`, `photo FILE.jpg`, `clip SECONDS NAME` | webcam on or off, a photo, a clip | webcam | no |
| `navigator.py` | used by the others: follows the robot, finds the path (A*), drives the joystick | | |
| `robot_map.py` | used by `navigator.py`: corrections and obstacles for the map on the phone page | | |
| `floor_map.py` | used by the others: splits the image into free floor and things | | |
| `floor.py` | used by the others: finds the tile joints and the perspective | | |

The photo for the simulator is a 1280x720 picture of the tiled floor with nothing on it, not even the robot, taken by the webcam from its usual place: `./webcam.sh photo floor.jpg`.

## Sensors: what they give and what they are for

| Sensor | Data | Where to read it | Use in the guide | Limit |
|---|---|---|---|---|
| Gyroscope (MPU-6050) | heading in degrees, degrees per second | `/body`: `heading`, `deg_per_s` | where the robot looks, 10 readings per second | counts some percent too few or too many degrees, each chip its own: **Compass** on the phone page corrects it, the webcam too |
| Accelerometer (MPU-6050) | tilt, shake | `/body`: `tilt`, `shake` | falls | does not measure the distance walked |
| Motors | on or off | `/body`: `motors_on` | none for now | the MG90S do not tell their real position |
| Wi-Fi, strength | RSSI in dBm | WebSocket messages, 2nd field | none for now | does not give the position: tried with 8 networks at 18 places in one square metre, it guesses no better than always saying "in the middle" |
| Wi-Fi, waves (CSI) | one measurement per packet | `/waves` | none: it only tells that something moves in the room | no walls and no map (tried) |
| Battery | estimate from the time used | `/body`: `wh_used` | none for now | real volts only with two added resistors |
| PC webcam | robot position, obstacles, people | `navigator.py` | the map itself | only what it frames; needs light |
| VL53L0X distance sensor | mm in front of the nose | **not mounted** | stop in front of an obstacle, even away from the webcam | needs the new cover |
