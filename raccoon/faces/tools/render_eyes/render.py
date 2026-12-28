#!/usr/bin/env python3
# Builds render_eyes, runs it for each mood and writes images/eyes/*.gif and sheet.png.
# Copyright (C) 2026 boxxello, https://github.com/boxxello/sesame-raccoon
# SPDX-License-Identifier: GPL-3.0-or-later
"""Make the pictures of the EyeMoods sketch from the sketch itself.

Needs g++, Python 3 and Pillow 10.1 or newer, plus the FluxGarage RoboEyes and
Adafruit GFX libraries.

  python3 render.py --libraries <your Arduino libraries folder>

The folder can also come from the ARDUINO_LIBRARIES environment variable. If the
two libraries are not side by side, use --roboeyes and --gfx (or ROBOEYES_DIR
and GFX_DIR).

Each mood runs for a long virtual time. The script then looks for a stretch of
3 to 5 seconds that ends on the same frames it started with, so the GIF repeats
without a jump. No frame is edited, only scaled up three times.
"""
import argparse
import os
import struct
import subprocess
import sys
import tempfile
from collections import Counter
from pathlib import Path

from PIL import Image, ImageDraw, ImageFont

HERE = Path(__file__).resolve().parent
REPO = HERE.parent.parent
SKETCH = REPO / "examples" / "EyeMoods"
FRAME = struct.Struct("<I1024s")
SCALE = 3
WHAT_IT_DOES = {
    "happy": "bounces when it laughs",
    "love": "two beating hearts",
    "surprised": "tall, wide open eyes",
    "sad": "drooping, looks down",
    "angry": "frowns and trembles",
    "sleepy": "half closed, blinks a lot",
    "curious": "looks around, outer eye grows",
    "wink": "closes one eye",
    "confused": "shakes left and right",
}


def arguments():
    env = os.environ.get
    p = argparse.ArgumentParser(description="Render the EyeMoods sketch to GIF files.")
    p.add_argument("--libraries", default=env("ARDUINO_LIBRARIES"), help="Arduino libraries folder")
    p.add_argument("--roboeyes", default=env("ROBOEYES_DIR"), help="FluxGarage_RoboEyes folder")
    p.add_argument("--gfx", default=env("GFX_DIR"), help="Adafruit_GFX_Library folder")
    p.add_argument("--out", type=Path, default=REPO / "images" / "eyes")
    p.add_argument("--seed", type=int, default=1, help="seed of random(), same seed = same GIFs")
    p.add_argument("--seconds", type=int, default=3600, help="virtual time to search for a loop")
    p.add_argument("--display-ms", type=int, default=24,
                   help="time one frame takes over I2C (24 = calculated for 400 kHz)")
    a = p.parse_args()
    if a.libraries:
        a.roboeyes = a.roboeyes or Path(a.libraries) / "FluxGarage_RoboEyes"
        a.gfx = a.gfx or Path(a.libraries) / "Adafruit_GFX_Library"
    if not a.roboeyes or not a.gfx:
        p.error("say where the libraries are: --libraries, or --roboeyes and --gfx")
    return a


def find(folder, name):
    """Some library versions keep the code in src, others at the top."""
    for place in (Path(folder) / "src", Path(folder)):
        if (place / name).is_file():
            return place
    sys.exit(f"{name} not found in {folder}")


def build(a, folder):
    gfx = find(a.gfx, "Adafruit_GFX.cpp")
    program = Path(folder) / "render_eyes"
    # Library folders are "system" ones, so that only our own warnings are shown. RoboEyes reads
    # one of its fields before setting it: harmless in a global object, which starts as zeros.
    subprocess.run(
        ["g++", "-std=c++17", "-O2", "-Wall", "-Wno-uninitialized", "-DARDUINO=10819", "-I", HERE / "stub", "-I", SKETCH,
         "-isystem", gfx, "-isystem", find(a.roboeyes, "FluxGarage_RoboEyes.h"),
         HERE / "render_eyes.cpp", gfx / "Adafruit_GFX.cpp", "-o", program], check=True)
    return program


def picture(bits):
    return Image.frombytes("1", (128, 64), bits)


def lit(bits, box=(0, 0, 128, 64)):
    return picture(bits).crop(box).convert("L").histogram()[255]


def best_loop(mood, times, frames):
    """Returns (start, end): frames start, start+1, start+2 are equal to end, end+1, end+2."""
    points = [0]
    for before, after in zip(frames, frames[1:]):
        points.append(points[-1] + (before != after))
    if mood == "wink":
        # Ordinary blinks go on during this mood. Prefer a stretch with clear winks and few blinks.
        halves = {f: (lit(f, (0, 0, 64, 64)), lit(f, (64, 0, 128, 64))) for f in set(frames)}
        full = max(right for _, right in halves.values())
        points = [0]
        for left, right in map(halves.get, frames):
            points.append(points[-1] + (-2 if right < full else left < right))
    best, best_score = None, float("-inf")
    first = next(i for i, t in enumerate(times) if t > 3000)  # skip the opening of the eyes
    for i in range(first, len(frames) - 3):
        for j in range(i + 1, len(frames) - 3):
            length = times[j] - times[i]
            if length > 5000:
                break
            if length < 3000 or frames[i:i + 3] != frames[j:j + 3]:
                continue
            score = (points[j] - points[i]) / length ** 0.5  # lively, but not long for nothing
            if score > best_score:
                best, best_score = (i, j), score
    if not best:
        sys.exit(f"{mood}: no loop found, try more --seconds or another --seed")
    return best


def key_frame(mood, frames):
    """Index of the frame that says most about the mood: used on the sheet and to start the GIF."""
    def off_centre(f):
        left, _, right, _ = picture(f).getbbox()
        return abs(left + right - 128)

    if mood == "love":
        return max(range(len(frames)), key=lambda i: lit(frames[i]))
    if mood == "wink":
        return min(range(len(frames)), key=lambda i: lit(frames[i], (0, 0, 64, 64)))
    if mood in ("curious", "confused"):
        return max(range(len(frames)), key=lambda i: off_centre(frames[i]))
    return frames.index(Counter(frames).most_common(1)[0][0])


def save_gif(path, frames, durations):
    """Joins equal frames, and rounds to the 1/100 s of the GIF format without drifting."""
    images, delays, exact, written = [], [], 0, 0
    for i, (f, ms) in enumerate(zip(frames, durations)):
        exact += ms
        step = round(exact / 10) * 10 - written
        written += step
        if i and f == frames[i - 1]:
            delays[-1] += step
        else:
            images.append(picture(f).resize((128 * SCALE, 64 * SCALE), Image.NEAREST).convert("P"))
            delays.append(step)
    images[0].save(path, save_all=True, append_images=images[1:], duration=delays, loop=0)
    return len(images), written


def save_sheet(path, keys):
    big, small = ImageFont.load_default(26), ImageFont.load_default(18)
    w, h, gap, label = 128 * SCALE, 64 * SCALE, 20, 64
    rows = (len(keys) + 2) // 3
    sheet = Image.new("RGB", (3 * w + 4 * gap, rows * (h + label) + gap), (38, 38, 42))
    draw = ImageDraw.Draw(sheet)
    for n, (mood, bits) in enumerate(keys.items()):
        x, y = gap + n % 3 * (w + gap), n // 3 * (h + label)
        draw.text((x, y + label - 12), mood, font=big, fill="white", anchor="ls")
        draw.text((x + w, y + label - 12), WHAT_IT_DOES.get(mood, ""), font=small, fill=(190, 190, 198), anchor="rs")
        sheet.paste(picture(bits).resize((w, h), Image.NEAREST).convert("RGB"), (x, y + label))
    sheet.save(path, optimize=True)


def main():
    a = arguments()
    a.out.mkdir(parents=True, exist_ok=True)
    keys = {}
    with tempfile.TemporaryDirectory() as folder:
        program = build(a, folder)
        moods = subprocess.run([program, "--list"], check=True, capture_output=True, text=True).stdout.split()
        for mood in moods:
            raw = subprocess.run([program, mood, str(a.seconds), str(a.seed), str(a.display_ms)],
                                 check=True, capture_output=True).stdout
            times, frames = zip(*FRAME.iter_unpack(raw))
            i, j = best_loop(mood, times, frames)
            durations = [times[k + 1] - times[k] for k in range(i, j)]
            frames = list(frames[i:j])
            k = key_frame(mood, frames)
            keys[mood] = frames[k]
            count, ms = save_gif(a.out / f"{mood}.gif", frames[k:] + frames[:k], durations[k:] + durations[:k])
            print(f"{mood:10} {ms / 1000:.2f} s, {len(frames)} frames drawn, {count} images in the file, "
                  f"one every {sum(durations) / len(durations):.0f} ms")
    save_sheet(a.out / "sheet.png", keys)


if __name__ == "__main__":
    main()
