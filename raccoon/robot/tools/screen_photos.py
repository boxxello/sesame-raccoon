#!/usr/bin/env python3
"""Photographs the robot's screen: screen_photos.py OUT.png NAME:DELAY ...

NAME is a face (WebSocket message "f NAME"), "race" (the move "p race", the robot RUNS) or "+" (send
nothing). The motors stay still with the faces.
"""

import sys
import urllib.request

import link
import numpy as np
from PIL import Image, ImageDraw, ImageFont

FONT = ImageFont.truetype("/usr/share/fonts/truetype/dejavu/DejaVuSans-Bold.ttf", 18)
photos = []


def photo():
    raw = urllib.request.urlopen(f"http://{link.IP}/screen", timeout=3).read()
    b = np.frombuffer(raw, np.uint8).reshape(8, 128)
    return ((b[:, None, :] >> np.arange(8)[None, :, None]) & 1).reshape(64, 128)


with link.Robot() as robot:
    for v in sys.argv[2:]:
        name, delay = v.split(":")
        if name != "+":
            robot.send(("p " if name == "race" else "f ") + name)
        robot.wait(float(delay))
        a = photo()
        photos.append((name, a, a.mean() * 100))
    if link.command() == "race":
        robot.stop()
columns = 4
sheet = Image.new("RGB", (columns * 400, ((len(photos) + columns - 1) // columns) * 240), "#222")
d = ImageDraw.Draw(sheet)
for i, (name, a, percent) in enumerate(photos):
    x, y = i % columns * 400 + 8, i // columns * 240 + 30
    sheet.paste(
        Image.fromarray((a * 255).astype(np.uint8)).resize((384, 192), Image.NEAREST), (x, y)
    )
    d.text((x, y - 24), f"{name}  {percent:.0f}% lit", font=FONT, fill="#fff")
sheet.save(sys.argv[1])
