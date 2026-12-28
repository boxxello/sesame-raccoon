# Copyright (c) 2026 boxxello, https://github.com/boxxello/sesame-raccoon
# SPDX-License-Identifier: MIT
"""Raccoon face for a 128x64 display: 12 drawings and one looping scene.

Original art drawn with Pillow; no picture is loaded from anywhere.
Writes src/raccoon.h, images/raccoon.gif and images/raccoon_sheet.png.

Usage: python3 generator/make_raccoon.py
"""
from drawing import raccoon_face
from export import Scene, write_all

# Left and right are as you look at the display.
DRAWINGS = [
    ("neutral", raccoon_face()),
    ("eyes half closed", raccoon_face("half", "half", look_y=1)),
    ("eyes closed", raccoon_face("closed", "closed")),
    ("looking left", raccoon_face(look_x=-2, turn=-1)),
    ("looking right", raccoon_face(look_x=2, turn=1)),
    ("nose up", raccoon_face(nose=-2, whiskers=2)),
    ("right ear twitch", raccoon_face(ears=(0, 1))),
    ("left ear twitch", raccoon_face(ears=(1, 0))),
    ("wink", raccoon_face(right="happy", smile=1)),
    ("tongue out", raccoon_face(tongue=1, smile=1)),
    ("happy", raccoon_face("happy", "happy", smile=1)),
    ("happy, tongue out", raccoon_face("happy", "happy", tongue=1, smile=1)),
]

scene = Scene(DRAWINGS)
show = scene.show


def rest(ms):
    """Stay neutral and breathe: one pixel down and up again."""
    while ms > 0:
        show("neutral", min(ms, 1500))
        ms -= 1500
        if ms > 0:
            show("neutral", min(ms, 1300), y=1)
        ms -= 1300


def blink():
    show("eyes half closed", 125)
    show("eyes closed", 125)
    show("eyes half closed", 125)


def look(label, x, ms):
    show(label, 140, x)
    show(label, ms, 2*x)
    show(label, 140, x)


rest(4300)
blink()
rest(2800)

look("looking left", -1, 1100)
show("neutral", 140)
look("looking right", 1, 1100)
show("neutral", 700)
blink()
rest(2800)

for _ in range(3):  # sniffing
    show("nose up", 150)
    show("neutral", 150)
rest(2800)

for _ in range(2):
    show("right ear twitch", 140)
    show("neutral", 140)
rest(2800)
blink()
show("neutral", 200)
blink()
rest(1500)

show("wink", 900)
rest(4300)
blink()
show("neutral", 600)

show("tongue out", 700)
show("happy, tongue out", 1100)
show("happy", 700)
rest(2800)

show("left ear twitch", 140)
show("neutral", 140)
show("left ear twitch", 140)
rest(1500)

show("eyes half closed", 900)  # dozing off
show("eyes closed", 1500, y=1)
show("eyes half closed", 500)
show("eyes closed", 1800, y=1)
show("eyes half closed", 200)
rest(1500)

if __name__ == "__main__":
    # The GIF starts at the wink, because the scene itself starts quietly.
    write_all(scene, "raccoon", "make_raccoon.py", gif_first="wink")
