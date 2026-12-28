# Copyright (c) 2026 boxxello, https://github.com/boxxello/sesame-raccoon
# SPDX-License-Identifier: MIT
"""Scene table and output files shared by make_raccoon.py and make_boxer.py."""
from pathlib import Path

import PIL
from PIL import Image, ImageDraw

from drawing import HEIGHT, WIDTH, load_font

# Pillow version the published headers were made with (see requirements.txt).
PUBLISHED_WITH = "11.1.0"

ROOT = Path(__file__).resolve().parent.parent
SRC = ROOT / "src"
IMAGES = ROOT / "images"


class Scene:
    """A list of steps: (drawing number, x shift, y shift, milliseconds)."""

    def __init__(self, drawings):
        self.drawings = drawings  # list of (label, 128x64 image)
        self.number = {label: k for k, (label, _) in enumerate(drawings)}
        self.steps = []

    def show(self, label, ms, x=0, y=0):
        assert -128 <= x <= 127 and -128 <= y <= 127 and 0 < ms <= 65535
        self.steps.append((self.number[label], x, y, ms))

    def total_ms(self):
        return sum(ms for _, _, _, ms in self.steps)


def write_header(scene, name, script):
    """Write src/<name>.h: 1 bit per pixel, 16 bytes per row, leftmost pixel = top bit."""
    prefix = name.upper()
    lines = [
        "// Copyright (c) 2026 boxxello, https://github.com/boxxello/sesame-raccoon",
        "// SPDX-License-Identifier: MIT",
        f"// Made by generator/{script}: change the script, not this file.",
        "// 128x64, 1 bit per pixel, the format Adafruit_GFX drawBitmap() expects.",
        "// Each line of numbers below is one row of the display.",
        "#pragma once",
        "#include <Arduino.h>",
        '#include "FaceStep.h"',
        "",
        f"const uint8_t {prefix}_FRAMES[][1024] PROGMEM = {{",
    ]
    for number, (label, image) in enumerate(scene.drawings):
        data = image.convert("1").tobytes()
        lines.append(f"  {{ // {number}: {label}")
        for row in range(0, len(data), 16):
            lines.append("    " + ",".join(f"0x{b:02x}" for b in data[row:row + 16]) + ",")
        lines.append("  },")
    lines += ["};", "", "// {drawing, x, y, milliseconds}",
              f"const FaceStep {prefix}_SCENE[] = {{"]
    for start in range(0, len(scene.steps), 6):
        row = scene.steps[start:start + 6]
        lines.append("  " + " ".join("{%d,%d,%d,%d}," % step for step in row))
    lines += ["};", f"const int {prefix}_STEPS = {len(scene.steps)};"]
    (SRC / f"{name}.h").write_text("\n".join(lines) + "\n")


def write_gif(scene, name, first=None):
    """Write images/<name>.gif, 4x size, with the timing of the scene.

    The GIF starts where the drawing called first is shown for the first time,
    or at the beginning of the scene. The loop is the same either way.

    GIF counts time in 10 ms units, so each step ends at the nearest 10 ms:
    the rounding never adds up.
    """
    start = 0
    if first:
        start = [step[0] for step in scene.steps].index(scene.number[first])
    frames, durations = [], []
    elapsed = shown = 0
    for number, x, y, ms in scene.steps[start:] + scene.steps[:start]:
        screen = Image.new("L", (WIDTH, HEIGHT))
        screen.paste(scene.drawings[number][1], (x, y))
        frame = screen.point(lambda v: 1 if v else 0)
        frame.putpalette([0, 0, 0, 255, 255, 255])
        frames.append(frame.resize((WIDTH*4, HEIGHT*4), Image.NEAREST))
        elapsed += ms
        end = (elapsed + 5) // 10 * 10
        durations.append(end - shown)
        shown = end
    frames[0].save(IMAGES / f"{name}.gif", save_all=True, append_images=frames[1:],
                   duration=durations, loop=0)


def write_sheet(scene, name, columns=4):
    """Write images/<name>_sheet.png: every drawing at 3x size with its label."""
    font = load_font("DejaVuSans.ttf", 20)
    width, height, gap, text = WIDTH*3, HEIGHT*3, 16, 32
    rows = -(-len(scene.drawings) // columns)
    sheet = Image.new("L", (columns*(width + gap) + gap, rows*(height + text + gap) + gap), 70)
    pen = ImageDraw.Draw(sheet)
    for number, (label, image) in enumerate(scene.drawings):
        x = gap + number % columns * (width + gap)
        y = gap + number // columns * (height + text + gap)
        sheet.paste(image.resize((width, height), Image.NEAREST), (x, y))
        pen.text((x, y + height + 4), f"{number}  {label}", fill=255, font=font)
    sheet.save(IMAGES / f"{name}_sheet.png")


def write_all(scene, name, script, gif_first=None):
    SRC.mkdir(exist_ok=True)
    IMAGES.mkdir(exist_ok=True)
    write_header(scene, name, script)
    write_gif(scene, name, gif_first)
    write_sheet(scene, name)
    print(f"{name}: {len(scene.drawings)} drawings, {len(scene.steps)} steps, "
          f"{scene.total_ms() / 1000:.1f} s")
    if PIL.__version__ != PUBLISHED_WITH:
        print(f"Note: made with Pillow {PIL.__version__}. The published files were made with "
              f"{PUBLISHED_WITH}, so a few edge pixels may differ.")
