# Copyright (c) 2026 boxxello, https://github.com/boxxello/sesame-raccoon
# SPDX-License-Identifier: MIT
"""Drawing functions shared by make_raccoon.py and make_boxer.py.

Everything is drawn SCALE times larger than the 128x64 display and reduced at
the end, so curves come out clean. White (255) is a lit pixel, black is off.
Only the light parts of the raccoon are lit (brows, cheeks, muzzle, eye rings);
the mask and the dark fur are simply pixels that stay off.
"""
import math
import sys

from PIL import Image, ImageDraw, ImageFont

WIDTH, HEIGHT = 128, 64
SCALE = 8
S = SCALE


def load_font(file_name, size):
    """Load a DejaVu font from the system, or stop with a clear message."""
    for candidate in (file_name, "/usr/share/fonts/truetype/dejavu/" + file_name):
        try:
            return ImageFont.truetype(candidate, size)
        except OSError:
            pass
    sys.exit(
        f"Font {file_name} not found. Install the DejaVu fonts "
        "(Debian/Ubuntu: sudo apt install fonts-dejavu-core) "
        "or copy the file into the folder you run this script from."
    )


def smooth(points, closed=True, n=12):
    """Return a smooth (Catmull-Rom) line through the given points."""
    count = len(points)

    def at(k):
        if closed:
            return points[k % count]
        return points[max(0, min(count - 1, k))]

    result = []
    for i in range(count if closed else count - 1):
        a, b, c, d = at(i - 1), at(i), at(i + 1), at(i + 2)
        for j in range(n):
            t = j / n
            result.append(tuple(
                .5 * (2*b[k] + (c[k]-a[k])*t
                      + (2*a[k]-5*b[k]+4*c[k]-d[k])*t*t
                      + (3*b[k]-a[k]-3*c[k]+d[k])*t**3)
                for k in (0, 1)
            ))
    return result if closed else result + [points[-1]]


class HalfFace:
    """Half a face. x is the distance from the centre line, y is the row.

    `image` holds the drawing, `mask` its outline (everything touched, lit or
    not). The other half of the face is the mirror image.
    """

    def __init__(self):
        self.image = Image.new("L", (64*S, 64*S))
        self.mask = Image.new("L", (64*S, 64*S))
        self.pens = (ImageDraw.Draw(self.image), ImageDraw.Draw(self.mask))

    def polygon(self, points, color=255):
        scaled = [(x*S, y*S) for x, y in points]
        self.pens[0].polygon(scaled, fill=color)
        self.pens[1].polygon(scaled, fill=255)

    def blob(self, points, color=255):
        self.polygon(smooth(points), color)

    def ellipse(self, x, y, rx, ry, color=255, degrees=0):
        c = math.cos(math.radians(degrees))
        s = math.sin(math.radians(degrees))
        angles = [k*math.pi/36 for k in range(72)]
        self.polygon([
            (x + rx*math.cos(t)*c - ry*math.sin(t)*s,
             y + rx*math.cos(t)*s + ry*math.sin(t)*c)
            for t in angles
        ], color)

    def line(self, points, width, color=255):
        if len(points) > 2:
            points = smooth(points, False)
        scaled = [(x*S, y*S) for x, y in points]
        for pen, value in zip(self.pens, (color, 255)):
            pen.line(scaled, fill=value, width=round(width*S), joint="curve")
        for x, y in (points[0], points[-1]):  # round ends
            self.ellipse(x, y, width/2, width/2, color)


def join_halves(left, right, layer):
    """Join two halves into a full-width picture. layer is 'image' or 'mask'."""
    full = Image.new("L", (128*S, 64*S))
    full.paste(getattr(right, layer), (64*S, 0))
    full.paste(getattr(left, layer).transpose(Image.FLIP_LEFT_RIGHT), (0, 0))
    return full


def draw_side(side, eye, look_x, look_y, ear, whiskers, glint):
    """Ear, brow, cheek, whiskers and eye. side: -1 left, 1 right (as you look at it)."""
    half = HalfFace()

    # Ear. ear goes from 0 (up) to 1 (twitched).
    half.ellipse(45.5 + ear*2.5, 13 + ear*2, 11.3 - ear, 12.3 - ear*1.5, 255, 20 + ear*22)
    half.ellipse(46 + ear*2.7, 14 + ear*2.2, 8 - ear, 9 - ear*1.5, 0, 20 + ear*22)

    # Head: dark, it only cuts the bottom of the ear.
    half.blob([(0, 8), (20, 6), (34, 8.5), (46, 17), (56, 27), (62, 36),
               (50, 60), (0, 70), (-20, 30)], 0)

    # Brow, two pixels higher when happy.
    lift = -2 if eye == "happy" else 0
    brow = ((5, 30.5), (5.6, 21), (11, 14.2), (22, 11.2), (34, 13), (46, 20.6),
            (55.5, 32), (54.5, 33.6), (46, 25.8), (35, 18.2), (23, 15.9),
            (14, 18.4), (9.9, 24.5), (8.6, 31))
    half.blob([(x, y + lift) for x, y in brow])

    # Cheek with its tufts of fur.
    cheek_top = smooth([(12, 44.5), (22, 47.2), (33, 47.2), (43, 44.8),
                        (51, 40.5), (56, 35)], False)
    half.polygon(cheek_top + [(62, 42.4), (55.5, 44.2), (59, 50), (49.5, 49.6),
                              (45.5, 54), (37, 51), (24, 51), (12, 52)])

    # Whiskers.
    for (x0, y0), (x1, y1) in (((21, 55), (40, 57)), ((20, 59), (35, 62))):
        half.line([(x0, y0), (x1, y1 - whiskers)], 2)

    # Eye.
    x, y = 26, 32
    if eye in ("closed", "happy"):
        bend = -1 if eye == "happy" else 1
        half.line([(x - 8, y + 1 - bend*2), (x - 4, y + 1 + bend*1.6),
                   (x, y + 1 + bend*2.7), (x + 4, y + 1 + bend*1.6),
                   (x + 8, y + 1 - bend*2)], 2.8)
        return half

    half.ellipse(x, y, 9.3, 9.3)
    pupil = 5.3 if look_x else 6.3
    half.ellipse(x + side*look_x, y + look_y, pupil, pupil, 0)
    if glint:
        shift = 1 if look_x else 2
        half.ellipse(x + side*look_x + side*shift, y + look_y - 2, 1.9, 1.9)
    if eye == "half":
        lid = [(x - 9, y + 1.5), (x - 5, y), (x, y - .6), (x + 5, y), (x + 9, y + 1.5)]
        half.polygon([(x - 11, y - 11), (x + 11, y - 11), (x + 11, y + 1.5)]
                     + smooth(lid[::-1], False) + [(x - 11, y + 1.5)], 0)
        half.line(lid, 2.6)
    return half


def draw_muzzle(tongue, smile):
    """Muzzle, nose and mouth: they move together."""
    half = HalfFace()
    half.blob([(0, 37.6), (7, 39), (14.5, 46), (16.5, 53), (11, 60.3), (0, 62.3), (-8, 50)])
    half.blob([(0, 40), (5.4, 40.4), (7.6, 43.1), (4.8, 47.4), (0, 49.5), (-6, 44)], 0)
    half.line([(0, 48), (0, 53)], 2.2, 0)
    half.line([(0, 53), (5, 55.6), (10 + smile, 52.6 - smile)], 2.2, 0)
    if tongue:
        half.polygon([(0, 52), (7.6, 53.5), (7.6, 59), (6, 62), (3, 64), (0, 64)], 0)
        half.polygon([(0, 55), (5.6, 55.6), (5.6, 59), (4, 62), (2, 63.1), (0, 63.1)])
        half.line([(0, 55), (0, 58)], 2, 0)
    return half


def reduce_to_display(image):
    """Shrink a large drawing to 128x64 and make every pixel fully on or off."""
    small = image.resize((WIDTH, HEIGHT), Image.BOX)
    return small.point(lambda v: 255 if v > 127 else 0)


def raccoon_face(left="open", right="open", look_x=0, look_y=0, nose=0, turn=0,
                 whiskers=0, ears=(0, 0), tongue=0, smile=0, glint=True):
    """Draw a 128x64 raccoon face.

    left, right: eyes, one of 'open', 'half', 'closed', 'happy'
    look_x, look_y: where the pupils look; turn, nose: shift of the muzzle
    """
    face = join_halves(
        draw_side(-1, left, look_x, look_y, ears[0], whiskers, glint),
        draw_side(1, right, look_x, look_y, ears[1], whiskers, glint),
        "image",
    )
    muzzle = draw_muzzle(tongue, smile)
    face.paste(join_halves(muzzle, muzzle, "image"), (turn*S, round(nose*S)),
               join_halves(muzzle, muzzle, "mask"))
    return reduce_to_display(face)
