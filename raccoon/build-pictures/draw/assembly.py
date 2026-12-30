"""Plates 02, 08, 09 and the contact sheet. Run: python3 assembly.py, or with names, for example: python3 assembly.py 08 overview.

Needs only PIL. The outlines in SECTION are cuts (in mm) through our taller top cover, which is derived from the official
Sesame cover, and through the official frame and battery lid. All three designs are Apache-2.0.
x = distance from the rear, y = distance from the inside of the left wall, h = height above the frame.
"""

import math
import os
import sys

from PIL import Image
from style import (
    BAD,
    CHIP,
    COPPER,
    DARK,
    GND,
    GREY,
    INK,
    LINE,
    OK,
    OUT,
    PALE,
    PANEL_BAD,
    PCB,
    SIG,
    SOLDER,
    V5,
    K,
    Plate,
    W,
)

SLEEVE, SENSOR, COVER, FRAME, LID, UBEC, BATT, SWITCH = (
    "#2b2b2b",
    "#5b2d82",
    "#c9ccd1",
    "#83888f",
    "#a9adb3",
    "#dde7f5",
    "#dfeedd",
    "#e2e2e2",
)
TIE, FOAM = "#4a5560", "#f3b7c6"

SECTION = {
    ("side", "cover"): [
        [(79.2, 0), (78, 0), (78, 12), (79.2, 12)],
        [(1.3, 39.8), (1.2, 6), (0, 6), (0, 41.4), (1.1, 42.5), (2.5, 41.1)],
        [(76.1, 34.8), (79.2, 26.2), (79.2, 18), (78, 18), (78, 26), (78.2, 26.1), (75.1, 34.4)],
        [
            (69.6, 52.5),
            (71.7, 46.7),
            (70.8, 46.3),
            (68.8, 51.8),
            (64.2, 50.1),
            (64, 50.6),
            (58, 50.6),
            (58, 52.8),
            (52.7, 52.8),
            (52.7, 50.6),
            (52, 50.6),
            (51.7, 50.9),
            (51.5, 52.4),
            (13.9, 52.4),
            (11.8, 50.2),
            (10.3, 51.7),
            (12.3, 53.6),
            (67.9, 53.6),
        ],
    ],
    ("side", "frame"): [
        [
            (12.3, -3.6),
            (12.3, -15.7),
            (10.4, -15.7),
            (9.7, -14.9),
            (9.7, -9),
            (8.2, -9),
            (8.2, -14.9),
            (7.5, -15.7),
            (0, -15.7),
            (0, 0),
            (79.2, 0),
            (79.2, -3),
            (77, -3),
            (77, -15.7),
            (70.5, -15.7),
            (69.8, -14.9),
            (69.8, -9),
            (68.3, -9),
            (68.3, -14.9),
            (67.6, -15.7),
            (66, -15.7),
            (66, -3.6),
        ]
    ],
    ("side", "lid"): [
        [
            (66, -15.7),
            (67.9, -15.7),
            (67.9, -17),
            (67.2, -17),
            (66.2, -18.1),
            (66.2, -21.9),
            (65.1, -23),
            (12.9, -23),
            (11.9, -21.9),
            (11.9, -18.1),
            (10.8, -17),
            (10.1, -17),
            (10.1, -15.7),
            (14.8, -15.7),
            (14.8, -20.6),
            (66, -20.6),
        ],
        [
            (70.9, -17),
            (70.2, -17),
            (70.2, -15.7),
            (77, -15.7),
            (77, -20.4),
            (74.5, -23),
            (73.1, -23),
            (72, -21.9),
            (72, -18.1),
        ],
        [
            (7.1, -17),
            (6, -18.1),
            (6, -21.9),
            (5, -22.9),
            (0.7, -21.2),
            (0, -20.4),
            (0, -15.7),
            (7.8, -15.7),
            (7.8, -17),
        ],
    ],
    ("rear", "cover"): [
        [
            (-2, 0),
            (-2, 35.9),
            (-1.6, 37.4),
            (-1.3, 37.3),
            (-0.7, 39.8),
            (-0.9, 39.9),
            (0.6, 45.2),
            (2.5, 44.6),
            (0, 35.7),
            (0, 0),
        ],
        [
            (1.6, 48.6),
            (2.6, 52.4),
            (4.2, 53.6),
            (29.1, 53.6),
            (30.8, 52.4),
            (31.8, 48.6),
            (29.9, 48.1),
            (29, 51.2),
            (27.4, 52.4),
            (6, 52.4),
            (4.4, 51.2),
            (3.5, 48.1),
        ],
        [
            (35.4, 35.9),
            (35.4, 0),
            (33.4, 0),
            (33.4, 6),
            (29.4, 10),
            (33.4, 10),
            (33.4, 35.7),
            (30.8, 44.6),
            (32.8, 45.2),
            (34.3, 39.9),
            (34, 39.8),
            (34.7, 37.3),
            (35, 37.4),
        ],
    ],
    ("rear", "frame"): [
        [
            (30.6, -15.5),
            (30.5, -15.2),
            (31, -13.4),
            (31.1, -12.1),
            (30.9, -10),
            (30.6, -9.1),
            (29.8, -7.5),
            (29.1, -6.4),
            (26.9, -4.7),
            (24.8, -3.8),
            (23.5, -3.6),
            (10.7, -3.6),
            (8.6, -3.8),
            (6.7, -4.5),
            (5, -5.7),
            (3.8, -7),
            (2.8, -9),
            (2.3, -11),
            (2.3, -13.1),
            (2.9, -15.2),
            (2.6, -15.7),
            (1.4, -15.7),
            (1.4, -9.2),
            (-1.5, -9.2),
            (-1.5, -15.7),
            (-2.6, -15.7),
            (-2.6, 0),
            (36, 0),
            (36, -15.7),
            (34.9, -15.7),
            (34.9, -9.2),
            (32, -9.2),
            (32, -15.7),
            (30.9, -15.7),
        ]
    ],
    ("rear", "lid"): [
        [
            (1.6, -15.7),
            (2.8, -16.1),
            (4.7, -18.2),
            (6.2, -19.4),
            (7.9, -20.2),
            (9.7, -20.6),
            (22.8, -20.6),
            (24.6, -20.4),
            (27.2, -19.4),
            (28.7, -18.2),
            (30.6, -16.1),
            (32, -15.7),
            (36, -15.7),
            (36, -19),
            (40.2, -19),
            (34.1, -23),
            (-0.7, -23),
            (-6.8, -19),
            (-2.6, -19),
            (-2.6, -15.7),
        ]
    ],
    ("top", "cover"): [
        [
            (32.3, -2),
            (1.3, -2),
            (0, -0.7),
            (0.1, 1.3),
            (0, 12.3),
            (1.2, 12.3),
            (1.3, 1.7),
            (5.9, 1.7),
            (7.3, 0),
            (32.3, 0),
        ],
        [
            (76, -2),
            (47.7, -2),
            (47.7, 0),
            (69.1, 0),
            (72.3, 2.8),
            (78, 2.8),
            (78, 30.6),
            (72.3, 30.6),
            (69.1, 33.4),
            (47.7, 33.4),
            (47.7, 35.4),
            (76, 35.4),
            (79.2, 32.2),
            (79.2, 1.2),
        ],
        [
            (1.3, 31.7),
            (1.2, 20.3),
            (0, 20.3),
            (0, 34.1),
            (1.3, 35.4),
            (32.3, 35.4),
            (32.3, 33.4),
            (7.3, 33.4),
            (5.9, 31.7),
        ],
    ],
}


def poly(p, pts, fill, edge=INK, lw=2):
    q = [(x * K, y * K) for x, y in pts]
    p.d.polygon(q, fill=fill)
    if edge:
        p.d.line(q + q[:2], fill=edge, width=int(lw * K), joint="curve")


def step(p, x, y, w, h, n, title, size=28):
    """White card with a green number and a title."""
    p.rect(x, y, x + w, y + h, "white", LINE, 3, 14)
    p.dot(x + 42, y + 42, 27, OK, OK)
    p.text(x + 42, y + 42, str(n), 30, "white", True, "mm")
    p.text(x + 84, y + 42, title, size, INK, True, "lm")


def leader(p, p0, p1, color=GREY):
    p.d.line([p0[0] * K, p0[1] * K, p1[0] * K, p1[1] * K], fill=color, width=3 * K)
    p.dot(p1[0], p1[1], 5, color, color)


def twist(p, x0, x1, y, amp, turns, w=9, solder=False):
    """Two bare strands wound around each other."""
    if solder:
        top = [
            (x, y - amp - 3 - 2 * math.sin((x - x0) / 9)) for x in range(int(x0), int(x1) + 1, 3)
        ]
        bot = [
            (x, y + amp + 3 + 2 * math.sin((x - x0) / 9)) for x in range(int(x0), int(x1) + 1, 3)
        ]
        poly(p, top + bot[::-1], SOLDER, "#6d747b", 2)
        return
    n = 160

    def f(i, s):
        return (x0 + (x1 - x0) * i / n, y + s * amp * math.sin(2 * math.pi * turns * i / n))

    for k in range(int(turns * 2)):
        a, b = round(n * k / (turns * 2)), round(n * (k + 1) / (turns * 2))
        for s in (1, -1) if k % 2 else (-1, 1):  # the strand drawn last lies on top
            pts = [f(i, s) for i in range(a, b + 1)]
            p.wire(pts, "#6b4517", w + 4)
            p.wire(pts, COPPER if s > 0 else "#e2ad62", w)


def p02():
    p = Plate(
        1820,
        "2. Join two wires",
        "Used for the battery plug, the switch, the UBEC and the diode. One joint for each wire.",
    )
    p.rect(40, 140, 1760, 212, PANEL_BAD, BAD, 3, 14)
    p.text(
        900, 176, "Battery and USB unplugged. Never solder on a live robot.", 29, BAD, True, "mm"
    )
    xs, cw, ch = (40, 910), 850, 300

    def top(r):
        return 235 + r * (ch + 20)

    def ends(x, y, bare=True):
        p.wire([(x + 40, y), (x + 290, y)], V5, 22)
        p.wire([(x + 560, y), (x + 810, y)], V5, 22)

    def sleeve(x0, x1, y, h=22):
        p.rect(x0, y - h, x1, y + h, SLEEVE, INK, 2, 8)

    # 1 sleeve first
    x, y = xs[0], top(0)
    step(p, x, y, cw, ch, 1, "FIRST slide the sleeve on one wire")
    ends(x, y + 145)
    p.wire([(x + 290, y + 145), (x + 365, y + 145)], COPPER, 9)
    p.wire([(x + 485, y + 145), (x + 560, y + 145)], COPPER, 9)
    sleeve(x + 610, x + 770, y + 145)
    p.text(x + 690, y + 145, "sleeve", 24, "white", True, "mm")
    p.text(x + 425, y + 95, "bare copper", 24, GREY, False, "mm")
    p.text(
        x + 28,
        y + 186,
        "After soldering it cannot go on any more. Keep it far from\nthe joint: heat shrinks it. Choose a sleeve at least twice\nas wide as the wire.",
        25,
    )
    # 2 cross
    x, y = xs[1], top(0)
    step(p, x, y, cw, ch, 2, "Cross the bare ends like an X")
    ends(x, y + 145)
    sleeve(x + 660, x + 780, y + 145)
    p.wire([(x + 290, y + 145), (x + 350, y + 150), (x + 505, y + 95)], "#6b4517", 14)
    p.wire([(x + 290, y + 145), (x + 350, y + 150), (x + 505, y + 95)], COPPER, 10)
    p.wire([(x + 560, y + 145), (x + 500, y + 150), (x + 345, y + 95)], "#6b4517", 14)
    p.wire([(x + 560, y + 145), (x + 500, y + 150), (x + 345, y + 95)], "#e2ad62", 10)
    p.text(
        x + 28,
        y + 212,
        "They cross in the middle of the bare parts.\nBoth bare parts have the same length.",
        25,
    )
    # 3 twist
    x, y = xs[0], top(1)
    step(p, x, y, cw, ch, 3, "Wind each end around the other wire")
    ends(x, y + 145)
    sleeve(x + 660, x + 780, y + 145)
    twist(p, x + 290, x + 560, y + 145, 17, 2.5)
    p.text(
        x + 28,
        y + 212,
        "2 or 3 turns on each side. Then smooth the tips down:\nthin and straight, no sharp ends sticking out.",
        25,
    )
    # 4 solder
    x, y = xs[1], top(1)
    step(p, x, y, cw, ch, 4, "Solder the copper")
    ends(x, y + 145)
    sleeve(x + 660, x + 780, y + 145)
    twist(p, x + 290, x + 560, y + 145, 14, 2.5, solder=True)
    p.text(x + 425, y + 145, "solder", 24, INK, True, "mm")
    p.text(
        x + 28,
        y + 212,
        "Heat the copper for about 2 seconds, then touch the solder\nto the copper, not to the iron. Hold still until it is hard.",
        25,
    )
    # 5 cover
    x, y = xs[0], top(2)
    step(p, x, y, cw, ch, 5, "When it is cold, slide the sleeve over it")
    ends(x, y + 145)
    sleeve(x + 250, x + 600, y + 145, 25)
    p.text(x + 425, y + 145, "sleeve over the joint", 24, "white", True, "mm")
    p.arrow((x + 790, y + 100), (x + 640, y + 100), OK, 6, 22)
    p.text(
        x + 28,
        y + 212,
        "It must cover all the metal and a bit of the coating on\nboth sides. Then warm it until it is tight.",
        25,
    )
    # 6 check
    x, y = xs[1], top(2)
    step(p, x, y, cw, ch, 6, "Pull gently, then check with the meter")
    for k, (t, c, r) in enumerate(
        (
            ("One end of the joined wire to the other end", OK, "beep"),
            ("+ wire to − wire, battery unplugged", INK, "no steady beep"),
        )
    ):
        yy = y + 108 + k * 58
        p.text(x + 28, yy, t, 24, INK, False, "lm", True)
        p.tag(x + cw - 24, yy, r, c, 24, "rm")
    p.text(
        x + 28,
        y + 212,
        "The joint must not move when you pull.\nSwitch off and nothing plugged in while you measure.",
        25,
    )
    # wrong / right
    y = top(3) + 5
    p.heading(40, y, "Not like this", 32, BAD)
    y += 58
    w = 560
    for k, (t, s) in enumerate(
        (
            ("Bare metal shows", "It can touch the next wire: short circuit."),
            ("A sharp tip sticks out", "It can cut through the sleeve."),
            ("Two wires in one sleeve", "Each joint needs its own sleeve."),
        )
    ):
        x = 40 + k * (w + 20)
        p.rect(x, y, x + w, y + 235, PANEL_BAD, BAD, 3, 14)
        yy = y + 85
        if k < 2:
            p.wire([(x + 40, yy), (x + 190, yy)], V5, 20)
            p.wire([(x + 370, yy), (x + 520, yy)], V5, 20)
            twist(p, x + 190, x + 370, yy, 12, 2, solder=True)
        if k == 0:
            p.rect(x + 285, yy - 23, x + 430, yy + 23, SLEEVE, INK, 2, 8)
        if k == 1:
            p.wire([(x + 285, yy - 10), (x + 330, yy - 48)], COPPER, 8)
        if k == 2:
            p.wire([(x + 40, yy - 15), (x + 520, yy - 15)], V5, 18)
            p.wire([(x + 40, yy + 15), (x + 520, yy + 15)], GND, 18)
            p.rect(x + 180, yy - 36, x + 380, yy + 36, SLEEVE, INK, 2, 8)
            p.text(x + 60, yy - 44, "+", 28, V5, True, "mm")
            p.text(x + 60, yy + 44, "−", 28, GND, True, "mm")
        p.cross(x + w - 34, y + 34, 15)
        p.text(x + 24, y + 150, t, 26, BAD, True)
        p.text(x + 24, y + 190, s, 23, INK, narrow=True)
    y += 255
    p.panel(
        40,
        y,
        1760,
        y + 122,
        "",
        [
            "Sleeve too narrow for the joint? Use two tight turns of electrical tape on each joint.",
            "Join + to + and − to −. Plug colours can be swapped: check them with a meter first (picture 3).",
        ],
        "note",
        27,
        56,
    )
    p.usb_rule(y + 144)
    p.footer(y + 247)
    p.save("02-join-two-wires.png")


def cable(p, pts, gap=11, w=9):
    """One servo cable: orange, red and brown side by side. pts must be horizontal and vertical runs."""
    for off, c in ((-gap, SIG), (0, V5), (gap, "#6b3f1d")):
        q = []
        for i, (x, y) in enumerate(pts):
            a = pts[i - 1] if i else None
            b = pts[i + 1] if i + 1 < len(pts) else None
            dx = dy = 0
            for s, e in ((a, (x, y)), ((x, y), b)):
                if s is None or e is None:
                    continue
                n = math.hypot(e[0] - s[0], e[1] - s[1])
                nx, ny = -(e[1] - s[1]) / n, (e[0] - s[0]) / n
                dx, dy = dx or nx * off, dy or ny * off
            q.append((x + dx, y + dy))
        p.wire(q, c, w)


def p08():
    p = Plate(
        1960,
        "8. Fold and tie the spare servo wire",
        "Two flat bundles: 4 cables on the right, 4 on the left. Steps 1 and 5 show one cable only.",
    )
    xs, cw, ch = (40, 910), 850, 400
    y1, y2 = 140, 560
    # 1 fold
    x, y = xs[0], y1
    step(p, x, y, cw, ch, 1, "Fold the spare wire in a zigzag")
    cable(
        p,
        [
            (x + 40, y + 145),
            (x + 610, y + 145),
            (x + 610, y + 205),
            (x + 250, y + 205),
            (x + 250, y + 265),
            (x + 810, y + 265),
        ],
    )
    p.text(x + 40, y + 98, "to the perfboard", 24, GREY, True)
    p.text(x + 810, y + 215, "to the leg", 24, GREY, True, "ra")
    p.d.line([(x + 235) * K, (y + 305) * K, (x + 625) * K, (y + 305) * K], fill=INK, width=4 * K)
    for a in (235, 625):
        p.d.line([(x + a) * K, (y + 293) * K, (x + a) * K, (y + 317) * K], fill=INK, width=4 * K)
    p.text(x + 430, y + 332, "4 to 5 cm long", 25, INK, True, "mm")
    p.text(x + 425, y + 372, "Wide soft bends. Do not pull on the plugs.", 25, INK, False, "mm")

    def bundle(cx, cy, l=330):
        for k in range(6):
            p.wire(
                [(cx - l / 2, cy - 30 + k * 12), (cx + l / 2, cy - 30 + k * 12)],
                (SIG, V5, "#6b3f1d")[k % 3],
                11,
            )

    def ring(cx, cy, a, b, s=0, e=360, w=13):
        p.d.arc(
            [(cx - a) * K, (cy - b) * K, (cx + a) * K, (cy + b) * K], s, e, fill=TIE, width=w * K
        )

    # 2 around
    x, y = xs[1], y1
    step(p, x, y, cw, ch, 2, "Pass the tie under the bundle")
    cx, cy = x + 235, y + 255
    bundle(cx, cy)
    ring(cx, cy, 58, 92, -55, 235)
    for a in range(-46, 232, 13):
        r = math.radians(a)
        p.d.line(
            [
                (cx + 45 * math.cos(r)) * K,
                (cy + 79 * math.sin(r)) * K,
                (cx + 36 * math.cos(r)) * K,
                (cy + 68 * math.sin(r)) * K,
            ],
            fill=INK,
            width=3 * K,
        )
    p.rect(cx - 62, cy - 128, cx - 14, cy - 76, TIE, INK, 2, 4)
    p.wire([(cx + 34, cy - 78), (cx + 70, cy - 140)], TIE, 13)
    p.text(cx - 76, cy - 102, "head", 24, GREY, True, "rm")
    p.text(cx + 88, cy - 130, "tail", 24, GREY, True, "lm")
    p.text(x + 440, y + 150, "A tie has two sides:", 26, INK, True)
    p.text(x + 440, y + 200, "side with small teeth:\nINSIDE, on the wires", 26, OK, True)
    p.text(x + 440, y + 290, "smooth side: outside", 26)
    # 3 pull
    x, y = xs[0], y2
    step(p, x, y, cw, ch, 3, "Tail through the hole in the head, pull")
    cx, cy = x + 235, y + 285
    p.wire([(cx, cy - 60), (cx, cy - 180)], TIE, 13)
    bundle(cx, cy)
    ring(cx, cy, 50, 56)
    p.rect(cx - 29, cy - 102, cx + 29, cy - 50, TIE, INK, 2, 4)
    p.arrow((cx + 52, cy - 110), (cx + 52, cy - 190), OK, 8, 26)
    p.text(cx + 78, cy - 150, "PULL", 28, OK, True, "lm")
    p.text(x + 440, y + 150, "You must hear it click.", 27, OK, True)
    p.text(
        x + 440,
        y + 215,
        "It slides back out?\nIt is the wrong way round.\nTake it off and turn it over.",
        26,
        BAD,
        True,
    )
    # 4 cut
    x, y = xs[1], y2
    step(p, x, y, cw, ch, 4, "Do not over-tighten. Cut the tail")
    cx, cy = x + 235, y + 285
    p.wire([(cx, cy - 95), (cx, cy - 112)], TIE, 13)
    p.wire([(cx + 10, cy - 158), (cx + 26, cy - 192)], "#a9b0b7", 13)
    bundle(cx, cy)
    ring(cx, cy, 47, 52)
    p.rect(cx - 28, cy - 98, cx + 28, cy - 46, TIE, INK, 2, 4)
    p.d.line([(cx - 80) * K, (cy - 128) * K, (cx + 80) * K, (cy - 128) * K], fill=BAD, width=5 * K)
    p.text(cx + 92, cy - 128, "cut here", 25, BAD, True, "lm")
    p.text(
        x + 440,
        y + 185,
        "Right: the bundle holds,\nbut your fingers can still\nmove the wires.",
        26,
        OK,
        True,
    )
    p.text(x + 440, y + 310, "Too tight: the wires are\nsquashed.", 26, BAD, True)
    # 5 leg wires
    y = 980
    p.rect(40, y, 1760, y + 530, "white", LINE, 3, 14)
    p.dot(82, y + 42, 27, OK, OK)
    p.text(82, y + 42, "5", 30, "white", True, "mm")
    p.text(124, y + 42, "Keep the wires to the legs loose", 28, INK, True, "lm")
    b = y + 100
    p.rect(120, b, 560, b + 170, "#dfe1e5", INK, 3, 10)
    p.text(150, b + 20, "BODY", 26, INK, True)
    p.rect(552, b + 80, 568, b + 132, "white", INK, 2, 3)
    cable(p, [(150, b + 106), (640, b + 106)])  # straight part, through the slot
    for off, c in ((-11, SIG), (0, V5), (11, "#6b3f1d")):  # loose loop, same three wires
        pts = [(640, b + 106 + off)]
        for i in range(1, 41):
            t = i / 40
            1 - t
            P = (
                (640, b + 106),
                (720, b + 106),
                (650, b + 350),
                (770, b + 330),
                (890, b + 310),
                (790, b + 180),
                (880, b + 180),
            )
            # two joined cubic curves
            if t <= 0.5:
                q, s = P[0:4], t * 2
            else:
                q, s = P[3:7], t * 2 - 1
            r = 1 - s
            px, py = (
                r**3 * q[0][n] + 3 * r * r * s * q[1][n] + 3 * r * s * s * q[2][n] + s**3 * q[3][n]
                for n in (0, 1)
            )
            tx, ty = (
                3 * r * r * (q[1][n] - q[0][n])
                + 6 * r * s * (q[2][n] - q[1][n])
                + 3 * s * s * (q[3][n] - q[2][n])
                for n in (0, 1)
            )
            n = math.hypot(tx, ty) or 1
            pts.append((px - ty / n * off, py + tx / n * off))
        p.wire(pts, c, 9)
    p.rect(880, b + 90, 1060, b + 270, "#33373d", INK, 3, 10)
    p.text(970, b + 180, "LEG\nSERVO", 26, "white", True, "mm")
    p.rect(484, b + 72, 508, b + 140, TIE, INK, 2, 4)
    p.text(300, b + 215, "tie INSIDE the body,\njust behind the slot", 25, OK, True, "ma")
    leader(p, (420, b + 212), (496, b + 144), OK)
    p.text(610, b + 45, "slot in the frame", 24, GREY, True)
    leader(p, (640, b + 78), (570, b + 100), GREY)
    p.text(745, b + 368, "loose loop: about 6 cm of free wire", 26, OK, True, "ma")
    p.panel(
        1110,
        y + 80,
        1735,
        y + 505,
        "Why",
        [
            "The leg turns. A tight wire pulls on\nthe plug and can break.",
            "Never tie wires to a leg.",
            "Watch each leg through its whole\nmovement: no wire may go tight.",
            "The 6 cm and the tie by the slot come\nfrom the 3D model. Not tried yet.",
        ],
        "note",
        26,
        44,
    )
    p.panel(
        40,
        1535,
        1760,
        1695,
        "",
        [
            "Before you tie: press the servo wires into the channels under the frame. Less wire is left on top.",
            "Mistake? Cut the tie, not the wires, and use a new one. Work with the battery and USB unplugged.",
            "Servo cable: orange = signal, red = +5 V, brown = ground.",
        ],
        "plain",
        27,
        45,
    )
    p.usb_rule(1720)
    p.footer(1825)
    p.h = 1880
    p.im = p.im.crop((0, 0, W * K, p.h * K))
    p.save("08-zip-tie.png")


def p09():
    p = Plate(
        2700,
        "9. What goes where inside the taller cover",
        "Cover v2 of this project: 20 mm taller than the official one, same screw holes, same USB hole. Drawn about to scale.",
    )
    S = 10.5
    # ---------------- side
    X, Y = 70, 235

    def A(x, h):
        return (X + x * S, Y + (54 - h) * S)

    def shapes(view, f):
        for part, c in (("lid", LID), ("frame", FRAME), ("cover", COVER)):
            for q in SECTION.get((view, part), []):
                poly(p, [f(*v) for v in q], c, "#555", 2)

    def bx(f, x0, h0, x1, h1, fill, s="", size=24, ink=INK, r=5, narrow=True):
        (a, b), (c, d) = f(x0, h1), f(x1, h0)
        p.box(a, b, c, d, s, fill, ink, size, r=r, lw=2, narrow=narrow)

    def dash_box(x0, y0, x1, y1, c):
        for a, b in (
            ((x0, y0), (x1, y0)),
            ((x1, y0), (x1, y1)),
            ((x1, y1), (x0, y1)),
            ((x0, y1), (x0, y0)),
        ):
            p.dashed(a, b, c, 4, 11)

    p.heading(40, 135, "A. From the side, cut open", 30, OK)
    p.text(X, 190, "REAR", 26, GREY, True)
    p.text(X + 79 * S, 190, "FRONT", 26, GREY, True, "ra")
    shapes("side", A)
    bx(A, 16, -20, 65, -4.4, BATT, "BATTERY, below the frame", 25, narrow=False)
    for t in ((1.5, 0, 23.5, 1), (28.5, 0, 69.5, 2), (32, 50.2, 46, 52.4)):
        bx(A, *t, FOAM, r=1)
    bx(A, 0.8, 1, 24.3, 3, CHIP)
    bx(A, -0.8, 1.6, 6, 4.9, "#c9c9c9")
    p.text(*A(7.5, 7), "ESP32", 25, CHIP, True, "lm")
    bx(A, 27.5, 2, 70.5, 3.6, "#8dbb78")
    bx(A, 34, 3.6, 55, 17.5, SLEEVE)
    bx(A, 56.6, 3.6, 66.6, 13.6, DARK)
    p.text(*A(44.5, 6.9), "SERVO PLUGS", 26, "white", True, "mm", True)
    p.text(*A(61.6, 6.8), "CAPA-\nCITOR", 22, "white", True, "mm", True, 2)
    bx(A, 25, 19.5, 66, 33, "#ffd9b3", r=40)
    p.text(*A(45.5, 30), "SERVO WIRES, 2 flat bundles", 24, "#8a4300", True, "mm", True)
    (a, b), (c, d) = A(19.6, 27), A(62.6, 10)
    dash_box(a, b, c, d, CHIP)
    p.text(*A(9.8, 21), "UBEC\non the\nright wall", 24, CHIP, True, "mm", True)
    leader(p, A(15.3, 21), A(19.6, 21), CHIP)
    bx(A, 31, 48.7, 47, 50.2, SENSOR)
    bx(A, 47, 46.2, 49.2, 48.7, SLEEVE, r=2)
    p.wire([A(49.4, 47.4), A(53, 47.4)], "#b98f1d", 5)
    p.text(*A(39, 44), "BALANCE SENSOR", 24, SENSOR, True, "mm", True)
    # display: parallel to the sloping front window, a little behind it
    ux, uh, nx, nh = 0.351, -0.936, -0.936, -0.351
    cx, ch = 73.2 + nx * 2.7, 40.6 + nh * 2.7

    def corner(s, t):
        return A(cx + ux * s + nx * t, ch + uh * s + nh * t)

    poly(p, [corner(-13, 0), corner(13, 0), corner(13, 1.6), corner(-13, 1.6)], DARK)
    poly(p, [corner(-7, -1.6), corner(9, -1.6), corner(9, 0), corner(-7, 0)], "#7fa3d8")
    p.text(*A(67, 39.5), "DISPLAY", 25, DARK, True, "rm", True)
    # switch: pressed into the sloping rear opening
    r2 = 0.7071

    def sw(s, t):
        return A(6.8 + r2 * s + r2 * t, 46.7 + r2 * s - r2 * t)

    poly(p, [sw(-6.2, 0), sw(6.2, 0), sw(6.2, 11), sw(-6.2, 11)], SWITCH)
    poly(p, [sw(-7.6, -1.8), sw(7.6, -1.8), sw(7.6, 0), sw(-7.6, 0)], "#3a3a3a")
    p.text(*sw(0, 5.5), "SWITCH", 22, INK, True, "mm", True)
    p.text(X + 81 * S, A(0, 9.5)[1], "PERFBOARD\ncut at P", 24, OK, True, "lm", True)
    leader(p, (X + 80.6 * S, A(0, 7)[1]), A(70, 2.8), OK)
    p.text(X + 81 * S, A(0, 15.8)[1], "spare opening", 22, GREY, False, "lm", True)
    p.text(X + 81 * S, A(0, -7)[1], "FRAME", 24, GREY, True, "lm", True)
    leader(p, (X + 80.6 * S, A(0, -7)[1]), A(75, -7), GREY)
    p.text(X + 81 * S, A(0, 30)[1], "COVER", 24, GREY, True, "lm", True)
    leader(p, (X + 80.6 * S, A(0, 30)[1]), A(78, 29), GREY)
    # ---------------- rear
    X2 = 1275

    def B(y, h):
        return (X2 + y * S, Y + (54 - h) * S)

    p.heading(1130, 135, "B. Cut across, seen from the rear", 30, OK)
    p.text(X2 - 2 * S, 190, "LEFT", 26, GREY, True)
    p.text(X2 + 35.4 * S, 190, "RIGHT", 26, GREY, True, "ra")
    shapes("rear", B)
    bx(B, 5.6, -19.8, 27.8, -4.6, BATT, "BATTERY", 25, narrow=False, r=60)
    bx(B, 3, 0, 30.5, 2, FOAM, r=1)
    bx(B, 7.5, 50.2, 26, 52.4, FOAM, r=1)
    bx(B, 1.8, 2, 31.5, 3.6, "#8dbb78")
    bx(B, 11, 3.6, 27, 13.6, DARK, "CAPACITOR", 23, "white")
    bx(B, 3.4, 3.6, 10.9, 17.5, SLEEVE, "SER-\nVO\nPLUGS", 22, "white")
    bx(B, 1, 18.5, 12, 32, "#ffd9b3", "WIRES\nLEFT", 24, "#8a4300", r=30)
    bx(B, 13, 14.6, 24.5, 32, "#ffd9b3", "WIRES\nRIGHT", 24, "#8a4300", r=30)
    bx(B, 25.5, 10, 33.1, 27, UBEC, "UBEC", 24)
    bx(B, 6.2, 48.7, 27.2, 50.2, SENSOR)
    p.text(*B(16.7, 45), "BALANCE SENSOR", 24, SENSOR, True, "mm", True)
    p.text(*B(37, 8), "shelf", 24, GREY, True, "lm", True)
    leader(p, B(36.8, 8), B(32, 8.8), GREY)
    # ---------------- top
    X3, Y3 = 70, 1170

    def C(x, y):
        return (X3 + x * S, Y3 + y * S)

    def T(x0, y0, x1, y1, *a, **k):
        return bx(lambda x, y: C(x, y), x0, y1, x1, y0, *a, **k)

    p.heading(40, 1060, "C. From above", 30, OK)
    p.text(290, 1067, "(servo wires and switch not drawn)", 24, GREY)
    poly(p, [C(0, -2.6), C(79.2, -2.6), C(79.2, 36), C(0, 36)], "#eceef1", None)
    shapes("top", C)
    p.rect(*C(11.7, -2.6), *C(20.1, 3.3), "white", GREY, 2, 5)
    p.wire([C(14.7, -1.6), C(14.7, 4.6)], V5, 8)
    p.wire([C(16.8, -1.6), C(16.8, 4.6)], GND, 8)
    p.text(C(0, 0)[0], 1112, "battery cable comes up", 23, INK, True, narrow=True)
    leader(p, (X3 + 16 * S, 1141), C(15.8, 0), INK)
    T(0.8, 7.5, 24.3, 25.5, CHIP, "ESP32", 27, "white", narrow=False)
    T(-1, 12, 5, 21, "#c9c9c9", "USB", 22)
    T(27.5, 1.6, 70.5, 31.6, PCB)
    T(34, 3.4, 55, 10.9, SLEEVE)
    p.text(*C(44.5, 4.85), "SERVO PLUGS", 22, "white", True, "mm", True)
    T(56.6, 11, 66.6, 27, DARK, "CAPA-\nCITOR", 23, "white")
    (a, b), (c, d) = C(31, 6.2), C(47, 27.2)
    dash_box(a, b, c, d, "#a36bd0")
    p.text(*C(39, 18), "BALANCE\nSENSOR,\non ceiling", 23, SENSOR, True, "mm", True)
    p.text(*C(51.8, 18), "PERF-\nBOARD", 23, OK, True, "mm", True)
    p.text(*C(29.3, 22), "A", 24, OK, True, "mm")
    p.text(*C(68.5, 6), "P", 24, OK, True, "mm")
    T(19.6, 26, 62.6, 33.1, UBEC, "UBEC, high on the right wall", 24)
    # diode in its sleeve, beside the ESP32, stripe toward the USB end; short wire to the 5V corner pad
    p.wire([C(8.6, 29), C(2.8, 29), C(2.8, 24.4)], V5, 7)
    p.dot(*C(2.8, 24.4), 7, V5, "white")
    T(8.4, 26.2, 18.4, 31.6, "#151515", "", r=4)
    T(9.8, 26.4, 11.4, 31.4, "#ededed", "", r=0)
    p.text(*C(15, 28.9), "diode", 22, "white", True, "mm", True)
    T(21.9, 7.8, 24.1, 25.2, "#f2c94c", "", r=2)
    p.text(X3 + 345, 1112, "antenna end: keep clear", 23, INK, True, narrow=True)
    leader(p, (X3 + 400, 1141), C(23, 9.5), INK)
    T(71.8, 3.4, 77.4, 30, DARK)
    p.text(X3 + 79 * S, 1112, "display", 23, DARK, True, "ra", True)
    leader(p, (X3 + 75 * S, 1141), C(74.6, 5), DARK)
    for v in ((3.6, 0), (3.6, 33.5), (73.3, 0.8), (73.3, 32.6)):
        p.dot(*C(*v), 9, "white", INK, 3)
    p.text(
        X3 + 79 * S,
        C(0, 39)[1],
        "RIGHT side, with an opening in the middle",
        23,
        GREY,
        True,
        "rm",
        True,
    )
    p.dot(X3 + 9, C(0, 39)[1], 9, "white", INK, 3)
    p.text(X3 + 28, C(0, 39)[1], "4 cover screws", 23, INK, False, "lm", True)
    p.rect(X3, 1650, X3 + 830, 1760, PANEL_BAD, BAD, 3, 12)
    p.text(
        X3 + 20,
        1705,
        "Tight spot: in this drawing the UBEC and the capacitor overlap by\nabout 1 mm (capacitor size estimated). Fit both dry first.",
        24,
        INK,
        False,
        "lm",
        True,
    )
    # ---------------- parts
    x, y = 945, 1060
    p.rect(x, y, 1760, y + 750, PALE, "#888", 3, 14)
    p.text(x + 22, y + 16, "How each part is held", 29, INK, True)
    rows = (
        (
            "ESP32",
            CHIP,
            "flat on the frame, USB in the rear hole. Foam tape.\nThe antenna is on the end opposite the USB plug:\nkeep metal away, lead the wires around it.",
        ),
        ("Diode", "#151515", "in its sleeve, flat beside the ESP32, on the 5V side."),
        (
            "Perfboard",
            "#8dbb78",
            "plugs up, side A next to the ESP32. Thick foam\ntape, no screws: the battery is just below.",
        ),
        (
            "UBEC",
            UBEC,
            "bare pads wrapped in tape. Rests on two small\nshelves of the right wall. Foam tape.",
        ),
        (
            "Balance sensor",
            SENSOR,
            "flat on the ceiling, hot glue or foam tape. Pins\ntoward the display, solder joints covered.",
        ),
        (
            "Display",
            DARK,
            "behind the front window. 2 small M2 screws BESIDE\nthe board hold its edge. Foam tape under the edge.\nDo not force, never push on the glass: one cracked.",
        ),
        (
            "Switch",
            SWITCH,
            "pressed into the rear hole from outside, BEFORE\nits wires are soldered (picture 3).",
        ),
        ("Battery", BATT, "below the frame, under its own lid."),
        ("Foam tape", FOAM, "pink in the drawings: thick, double-sided."),
    )
    yy = y + 68
    for name, c, t in rows:
        p.rect(x + 22, yy + 2, x + 50, yy + 30, c, INK, 2, 5)
        p.text(x + 64, yy, name, 24, INK, True, narrow=True)
        p.text(x + 262, yy, t, 23, INK, narrow=True, gap=6)
        yy += 48 + 29 * t.count("\n")
    assert yy < y + 750, ("parts list taller than its box", yy)
    y = 1832
    p.panel(
        40,
        y,
        890,
        y + 560,
        "Close it",
        [
            "1. Switch off, battery and USB unplugged.",
            "2. Press the servo wires into the channels under\n    the frame. Tie what is left (picture 8).",
            "3. Cover still open: battery on, test display and\n    servos. Then switch off and unplug.",
            "4. Battery in its place below, cable up through the\n    notch. Lead both plugs to the opening in the\n    right side. Do not join them yet.",
            "5. Lower the cover. No wire under the edge.\n    It resists? STOP, open and look.",
            "6. 4 screws from below, then the battery lid with\n    2 screws.",
            "7. Switch still off: join the plugs. Switch on.",
        ],
        "ok",
        26,
        36,
    )
    p.panel(
        910,
        y,
        1760,
        y + 560,
        "Not confirmed yet",
        [
            "The places come from the 3D model of the cover.\nDisplay and sensor work, but the closed cover with\nall its screws is not confirmed. The order of steps\n4 to 7 was not tried either.",
            "We have not checked that the battery cable reaches\nthe side opening. If it does not, stop at step 4.\nYou also need that opening for charging.",
            "Screws: self-threading, M2 x 6. The official guide\nuses M2 x 5. Stop when the head touches.",
            "Put everything in dry first. Glue and tape last.",
        ],
        "note",
        26,
        39,
    )
    y += 165
    p.usb_rule(y + 420)
    p.text(
        900,
        y + 537,
        "The cover is derived from the official Sesame top cover (Apache-2.0).",
        25,
        INK,
        True,
        "mm",
    )
    p.footer(y + 585)
    p.h = y + 640
    p.im = p.im.crop((0, 0, W * K, p.h * K))
    p.save("09-what-goes-where.png")


PLATES = (
    ("01-wiring-overview", "1. The whole circuit"),
    ("02-join-two-wires", "2. Join two wires"),
    ("03-battery-switch-ubec", "3. Battery, switch, UBEC"),
    ("04-perfboard-map", "4. Perfboard map"),
    ("05-signal-wires", "5. The 8 signal wires"),
    ("06-display-and-balance-sensor", "6. Display and balance sensor"),
    ("07-diode", "7. The diode"),
    ("08-zip-tie", "8. Fold and tie the wires"),
    ("09-what-goes-where", "9. What goes where"),
)


def overview():
    ims = [Image.open(os.path.join(OUT, n + ".png")).convert("RGB") for n, _ in PLATES]
    cw, gap, y = 560, 20, 150
    rows = [ims[i : i + 3] for i in range(0, 9, 3)]
    hs = [max(round(i.height * (cw - 20) / i.width) for i in r) for r in rows]
    p = Plate(
        y + sum(h + 90 for h in hs) + 190,
        "Sesame with an ESP32-S3-Zero and a perfboard",
        "9 pictures, in building order. Open each one at full size before you work: this page is only an overview.",
    )
    for r, (row, h) in enumerate(zip(rows, hs)):
        for c, im in enumerate(row):
            x = 40 + c * (cw + gap)
            p.rect(x, y, x + cw, y + h + 72, PALE, LINE, 3, 12)
            p.text(x + 14, y + 32, PLATES[r * 3 + c][1], 29, INK, True, "lm", True)
            t = im.resize(
                ((cw - 20) * K, round(im.height * (cw - 20) / im.width) * K), Image.LANCZOS
            )
            p.im.paste(t, ((x + 10) * K, (y + 62) * K))
        y += h + 90
    p.usb_rule(y + 10)
    p.footer(y + 115)
    p.save("overview.png")


if __name__ == "__main__":
    for n in sys.argv[1:] or ["02", "08", "09", "overview"]:
        globals()["p" + n if n.isdigit() else n]()
