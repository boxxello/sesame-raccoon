# Copyright (c) 2026 boxxello, https://github.com/boxxello/sesame-raccoon
# SPDX-License-Identifier: MIT
"""Raccoon boxer in training for a 128x64 display: 16 drawings and one looping scene.

Only the face and the gloves. Original art drawn with Pillow, on top of the
raccoon face from drawing.py; no picture is loaded from anywhere.
Writes src/boxer.h, images/boxer.gif and images/boxer_sheet.png.

The "ROUND 1" drawing is text set in DejaVu Sans Bold, so that font must be
installed.

Usage: python3 generator/make_boxer.py
"""
import math

from PIL import Image, ImageDraw

from drawing import S, load_font, raccoon_face, reduce_to_display, smooth
from export import Scene, write_all


def canvas():
    return Image.new("L", (128*S, 64*S))


def scaled(points):
    return [(x*S, y*S) for x, y in points]


# The functions below draw on a large (128*S x 64*S) picture.

def headband(image, tail=0):
    """Headband, knotted on the right. tail moves the loose ends."""
    pen = ImageDraw.Draw(image)
    top = smooth([(26, 11), (40, 5.5), (64, 3), (88, 5.5), (102, 11)], False)
    bottom = smooth([(101, 18), (88, 12.5), (64, 10), (40, 12.5), (27, 18)], False)
    border = (smooth([(24, 8), (40, 2.5), (64, 0), (88, 2.5), (104, 8)], False)
              + smooth([(104, 21), (88, 15), (64, 12.6), (40, 15), (24, 21)], False))
    pen.polygon(scaled(border), fill=0)
    pen.polygon(scaled(top + bottom), fill=255)
    ends = (
        [(102, 12), (113, 8 - tail), (126, 11 + tail), (124, 16 + tail),
         (113, 13.5), (102, 16)],
        [(102, 14), (111, 17), (121, 25 - tail), (117, 28 - tail),
         (108, 21), (101, 18)],
    )
    for points in ends:
        pen.line(scaled(points + points[:1]), fill=0, width=3*S, joint="curve")
        pen.polygon(scaled(points), fill=255)


def determined_eyes(image):
    """Eyelids that slope down towards the nose."""
    pen = ImageDraw.Draw(image)
    for side in (-1, 1):
        def x(distance):
            return (64 + side*distance)*S
        pen.polygon([(x(14), 31*S), (x(37), 24*S), (x(37), 20*S), (x(14), 20*S)], fill=0)
        pen.line([(x(15), 31.5*S), (x(37), 24.5*S)], fill=255, width=3*S + 4)


def draw_glove(image, x, y, r, side=1, cuff=True):
    """Boxing glove seen from the front. side: which side the thumb is on."""
    pen = ImageDraw.Draw(image)

    def place(points):
        return [((x + side*u*r)*S, (y + v*r)*S) for u, v in points]

    fist = smooth([(-.95, .1), (-.8, -.65), (-.1, -.98), (.65, -.75),
                   (.95, -.05), (.75, .62), (0, .85), (-.75, .65)])
    thumb = smooth([(.55, -.35), (1.12, -.3), (1.25, .2), (.95, .62), (.5, .45)])
    wrist = [(-.6, .75), (.6, .75), (.7, 1.45), (-.7, 1.45)]

    for points in ([wrist] if cuff else []) + [fist, thumb]:  # dark outline
        pen.line(place(points + points[:2]), fill=0, width=round(4.4*S), joint="curve")
    if cuff:
        pen.polygon(place(wrist), fill=255)
        pen.line(place([(-.62, .86), (.62, .86)]), fill=0, width=2*S)
    pen.polygon(place(fist), fill=255)
    pen.line(place(thumb + thumb[:2]), fill=0, width=round(4*S), joint="curve")
    pen.polygon(place(thumb), fill=255)
    crease = smooth([(-.62, -.28), (-.1, -.5), (.38, -.36)], False)
    pen.line(place(crease), fill=0, width=round(max(2, r*.11)*S))


def draw_drop(image, x, y, r):
    """Drop of sweat."""
    pen = ImageDraw.Draw(image)
    outline = smooth([(x, y - r*1.9), (x + r, y + .1*r), (x, y + r), (x - r, y + .1*r)])
    pen.line(scaled(outline + outline[:1]), fill=0, width=3*S)
    pen.polygon(scaled(outline), fill=255)


def draw_rays(image, x, y, inner, outer, n=12, offset=0):
    """Impact lines around a punch."""
    pen = ImageDraw.Draw(image)
    for k in range(n):
        t = (k + offset)*2*math.pi/n
        pen.line([((x + inner*math.cos(t))*S, (y + inner*.8*math.sin(t))*S),
                  ((x + outer*math.cos(t))*S, (y + outer*.8*math.sin(t))*S)],
                 fill=255, width=round(2.6*S))


def draw_rope(image, middle):
    """Jump rope between the two fists. middle: row of the centre of the rope."""
    pen = ImageDraw.Draw(image)
    points = scaled(smooth([(9, 46), (22, middle + (46 - middle)*.28), (64, middle),
                            (106, middle + (46 - middle)*.28), (119, 46)], False))
    pen.line(points, fill=0, width=6*S, joint="curve")
    pen.line(points, fill=255, width=round(2.6*S), joint="curve")


def bandage(image):
    """Stick-on bandage on the brow."""
    picture = Image.new("L", (26*S, 26*S))
    mask = picture.copy()
    pen = ImageDraw.Draw(picture)
    ImageDraw.Draw(mask).rounded_rectangle([2*S, 7*S, 24*S, 19*S], 5*S, fill=255)
    pen.rounded_rectangle([4*S, 9*S, 22*S, 17*S], 4*S, fill=255)
    pen.rectangle([10*S, 9*S, 11.4*S, 17*S], fill=0)
    pen.rectangle([14.6*S, 9*S, 16*S, 17*S], fill=0)
    picture = picture.rotate(28, resample=Image.BICUBIC)
    mask = mask.rotate(28, resample=Image.BICUBIC)
    image.paste(picture, (9*S, 11*S), mask)


# The functions below build a drawing out of the pieces above.

def text(message, size):
    image = canvas()
    font = load_font("DejaVuSans-Bold.ttf", size*S)
    ImageDraw.Draw(image).text((64*S, 32*S), message, font=font, fill=255, anchor="mm")
    return reduce_to_display(image)


def head(down=0, across=0, determined=True, tail=0, **face):
    """Raccoon face with the headband, shifted by (across, down) pixels."""
    image = raccoon_face(**face).resize((128*S, 64*S), Image.NEAREST)
    if determined:
        determined_eyes(image)
    headband(image, tail)
    result = canvas()
    result.paste(image, (round(across*S), round(down*S)))
    return result


def compose(base, *pieces):
    """Draw the pieces over the base, in order, and reduce to 128x64."""
    for piece in pieces:
        piece(base)
    return reduce_to_display(base)


def glove(x, y, r, side=1, cuff=True):
    return lambda image: draw_glove(image, x, y, r, side, cuff)


def drop(x, y, r):
    return lambda image: draw_drop(image, x, y, r)


def rays(x, y, inner, outer, offset=0):
    return lambda image: draw_rays(image, x, y, inner, outer, offset=offset)


def rope(middle):
    return lambda image: draw_rope(image, middle)


HAPPY = dict(determined=False, left="happy", right="happy", tongue=1, smile=1)

# Left and right are as you look at the display.
DRAWINGS = [
    ("round 1", text("ROUND 1", 22)),
    ("guard", compose(head(), glove(19, 47, 12), glove(109, 47, 12, -1))),
    ("guard, low", compose(head(3, tail=2), glove(20, 45, 12), glove(108, 45, 12, -1))),
    ("left punch, start", compose(head(0, -2), glove(38, 42, 17), glove(109, 48, 12, -1))),
    ("left punch", compose(canvas(), rays(62, 32, 37, 60), glove(60, 33, 29, 1, False))),
    ("right punch, start", compose(head(0, 2), glove(19, 48, 12), glove(90, 42, 17, -1))),
    ("right punch", compose(canvas(), rays(66, 32, 37, 60, offset=.5),
                            glove(68, 33, 29, -1, False))),
    ("rope above", compose(head(4), rope(1), glove(9, 50, 8), glove(119, 50, 8, -1))),
    ("rope in front", compose(head(2, tail=2), rope(34),
                              glove(9, 48, 8), glove(119, 48, 8, -1))),
    ("rope below", compose(head(-3, tail=3), rope(62), glove(9, 47, 8), glove(119, 47, 8, -1))),
    ("out of breath 1", compose(head(2, determined=False, left="half", right="half", tongue=1),
                                drop(9, 38, 4), drop(119, 50, 4))),
    ("out of breath 2", compose(head(4, determined=False, left="closed", right="closed", tongue=1),
                                drop(9, 50, 4), drop(119, 38, 4))),
    ("victory 1", compose(head(3, **HAPPY), glove(14, 15, 13), glove(114, 15, 13, -1))),
    ("victory 2", compose(head(1, **HAPPY), glove(14, 22, 13), glove(114, 22, 13, -1))),
    ("bandage", compose(head(determined=False, smile=1), bandage)),
    ("bandage, wink", compose(head(determined=False, right="happy", smile=1), bandage)),
]

scene = Scene(DRAWINGS)
show = scene.show


def bounce(times):
    for _ in range(times):
        show("guard", 190)
        show("guard, low", 190)


def punch(side):
    show(f"{side} punch, start", 90)
    show(f"{side} punch", 230)
    show(f"{side} punch, start", 90)
    show("guard", 130)


show("round 1", 1100)
bounce(3)
punch("left")
bounce(1)
punch("left")
punch("right")
bounce(2)
punch("left")
punch("left")
punch("right")
bounce(1)

for _ in range(7):  # jump rope
    show("rope above", 130)
    show("rope in front", 100)
    show("rope below", 150)

for _ in range(4):
    show("out of breath 1", 420)
    show("out of breath 2", 420)

for y in (48, 40, 32, 24, 16, 8):  # climbing stairs, one step at a time
    show("guard", 230, 0, y)
    show("guard, low", 130, 0, y - 4)
show("guard", 500)

for _ in range(6):
    show("victory 1", 260)
    show("victory 2", 200)

show("bandage", 1500)
show("bandage, wink", 900)
show("bandage", 700)

if __name__ == "__main__":
    write_all(scene, "boxer", "make_boxer.py")
