#!/usr/bin/env python3
"""Theme and boxing: right drawings at the right time, STOP halfway, theme saved.

Usage: test_theme.py OUT.png
"""

import sys
import time
import urllib.request

import link
import numpy as np
from PIL import Image


def photo():
    raw = urllib.request.urlopen(f"http://{link.IP}/screen", timeout=3).read()
    b = np.frombuffer(raw, np.uint8).reshape(8, 128)
    dots = ((b[:, None, :] >> np.arange(8)[None, :, None]) & 1).reshape(64, 128)
    return Image.fromarray((dots * 255).astype(np.uint8)).resize((384, 192), 0)


with link.Robot() as robot:
    sheet = Image.new("L", (5 * 394, 192), 90)
    robot.send("t 1")
    robot.send("p box")
    t = time.monotonic()
    for k, q in enumerate((0.6, 1.68, 4.18)):
        robot.wait(max(0, t + q - time.monotonic()))
        sheet.paste(photo(), (k * 394, 0))
    if link.command() != "box":
        sys.exit("it is not boxing: nothing to check")
    robot.send("s")
    print("STOP halfway through boxing:", robot.time_to_end(), "s")
    robot.wait(0.7)
    robot.send("t 0")
    robot.wait(0.6)
    sheet.paste(photo(), (3 * 394, 0))
    robot.send("t 1")
    robot.wait(0.5)
    sheet.paste(photo(), (4 * 394, 0))
    sheet.save(sys.argv[1])
    robot.send("p down")
    robot.wait(2.8)  # longer than the time between two lines: the last one is new
    print("state:", robot.news)
