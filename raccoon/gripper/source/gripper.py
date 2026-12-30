# /// script
# requires-python = ">=3.10,<3.14"
# dependencies = ["cadquery>=2.5"]
# ///
"""Gripper for the chin of Sesame: two parallel fingers, one MG90S. CadQuery, millimetres.

DRAFT 2: drawn and simulated, never printed. What is still open: ../README.md.
Axes: u forward from the front edge of the bottom cover, y to the robot's left, z up from the belly.
The servo stands upright, shaft down, and turns the left crank. Two gears turn the right one the other way. Behind each
crank a second arm of the same length keeps the finger straight: that is why they stay parallel.
Parts: frame, crank_left (seat for the servo horn), crank_right, arm (print two), jaw_left, jaw_right, washer.
The file to print, chin_with_gripper.stl, is the official bottom cover v121 joined to the frame.
"""

import math
import os

import cadquery as cq

OUT = os.path.join(os.path.dirname(os.path.abspath(__file__)), "out")
os.makedirs(OUT, exist_ok=True)

XB, P, L = 25.0, 11.5, 28.0  # pivots of the cranks: u, +-y. Length of the cranks
EA, EL = math.radians(109), 11.5  # from the crank to the arm behind it: direction, distance
EU, EY = EL * math.cos(EA), EL * math.sin(EA)
CLOSED, OPEN = (
    -15.5,
    62.0,
)  # degrees of the crank from straight ahead: the fingers touch, all open (64 mm)
A0, A1 = 2.5, 7.1  # layer of cranks, arms and gears. 2.5 mm to pass over the joints of the tiles
HORN = 12.9  # from the ears of the servo to the far face of its horn: 12.4 to 13.3 on ours
SEAT = A0 + 2.4  # floor of the seat of the horn
ZS = SEAT + HORN  # shelf under the ears
SH = 4.2  # its thickness
SY = P - 5.4  # middle of the servo: the shaft is 5.4 mm off
J, T = 4.0, 3.0  # inner face of a finger from its pin, thickness
JL, Z1 = 50.0, 23.5  # finger: length from the pin, top
JU = 4.4  # where it begins: past the end of the crank
LZ0, LZ1 = A1 + 0.3, A1 + 4.8  # plate that carries the finger, over crank and arm


def box(u0, u1, y0, y1, z0, z1):
    return cq.Workplane("XY").box(u1 - u0, y1 - y0, z1 - z0, centered=False).translate((u0, y0, z0))


def cyl(r, z0, z1, u=0.0, y=0.0):
    return cq.Workplane("XY").circle(r).extrude(z1 - z0).translate((u, y, z0))


def poly(pts, z0, z1):
    return cq.Workplane("XY").polyline(pts).close().extrude(z1 - z0).translate((0, 0, z0))


def bar(u0, y0, r0, u1, y1, r1, z0, z1):
    """two discs and what is between them"""
    a = math.atan2(y1 - y0, u1 - u0)
    s, c = math.sin(a), math.cos(a)
    side = [
        (u0 - s * r0, y0 + c * r0),
        (u1 - s * r1, y1 + c * r1),
        (u1 + s * r1, y1 - c * r1),
        (u0 + s * r0, y0 - c * r0),
    ]
    return poly(side, z0, z1).union(cyl(r0, z0, z1, u0, y0)).union(cyl(r1, z0, z1, u1, y1))


# ---- gears: 15 teeth, 25 degrees, 0.25 backlash
Z, AP = 15, math.radians(25)
M = 2 * P / Z
RB, RO, RR = P * math.cos(AP), P + 0.9 * M, P - 1.2 * M
TEETH = (-168, -55)  # the other gear is always inside these degrees


def inv(a):
    return math.tan(a) - a


def tooth(a, z0, z1):
    h = (math.pi * M / 2 - 0.125) / 2 / P
    q = [(RR - 0.8, h + inv(AP) + 0.03)]
    for i in range(9):
        r = max(RB, RR) + (RO - max(RB, RR)) * i / 8
        q.append((r, h + inv(AP) - inv(math.acos(min(1, RB / r)))))
    q = q + [(r, -t) for r, t in reversed(q)]
    return poly([(r * math.cos(a + t), r * math.sin(a + t)) for r, t in q], z0, z1)


def pin_hole(o, u, y):
    """M2 screw from below that a part turns on: hole 2.3, head sunk 1.2"""
    return o.cut(cyl(1.15, 0, 20, u, y)).cut(cyl(2.1, 0, A0 + 1.2, u, y))


def crank(left):
    """around its pivot, pointing ahead. The right one is the mirror, with its teeth moved by half a tooth"""
    o = bar(0, 0, 5.6, L, 0, 3.4, A0, A1)
    wedge = [(0, 0)] + [
        (20 * math.cos(math.radians(a)), 20 * math.sin(math.radians(a)))
        for a in [TEETH[0] - 14 + (TEETH[1] - TEETH[0] + 28) * i / 6 for i in range(7)]
    ]
    o = o.union(cyl(RR, A0, A1).intersect(poly(wedge, 0, 30)))
    for i in range(Z):
        a = (-90 + (i + (0 if left else 0.5)) * 360 / Z + 180) % 360 - 180
        if TEETH[0] <= a <= TEETH[1]:
            o = o.union(tooth(math.radians(a), A0, A1))
    o = pin_hole(o, L, 0)
    if left:
        o = o.cut(
            bar(0, 0, 4.25, 15.9, 0, 2.75, SEAT, 30)
        )  # seat of the single horn, up to 18.6 mm long
        o = o.cut(cyl(2.8, 0, 30))  # the screw of the shaft, from below
        # M2 into a hole of the horn, 6.4 to 8.5 mm from the shaft
        o = o.cut(bar(6.2, 0, 1.15, 8.8, 0, 1.15, 0, 30)).cut(
            bar(6.2, 0, 2.1, 8.8, 0, 2.1, 0, A0 + 1.2)
        )
        return o
    o = o.cut(cyl(3.2, 0, 30)).cut(cyl(4.7, 0, A0 + 1.9))  # axle 6.0; washer and screw from below
    return o.mirror("XZ")


def arm():
    o = bar(0, 0, 3.2, L, 0, 3.2, A0, A1)
    return pin_hole(pin_hole(o, 0, 0), L, 0)


def jaw():
    """the left one, around its pin on the crank. It prints without supports, lying on the face that grips"""
    o = box(JU, JL, -J, -J + T, A0, Z1)
    o = o.union(bar(0, 0, 3.4, EU, EY, 3.2, LZ0, LZ1)).union(box(-3.4, JU, -J, 0, LZ0, LZ1))
    # the plate becomes a rib on the outside of the finger
    o = o.union(poly([(0, -J), (JU, -J), (24, -J), (24, -J + T), (EU + 2.6, EY + 1.9)], LZ0, LZ1))
    o = o.union(poly([(JU, -J), (JU + T, -J), (JU + T, 3.0), (JU, 4.5)], LZ0, Z1 - 4))
    for u, y in ((0, 0), (EU, EY)):
        o = o.cut(cyl(0.8, 0, LZ1 + 1, u, y))
    for u in (28, 36, 44):  # a rubber band around the finger stays in these
        for z in (A0, Z1):
            o = o.cut(cq.Workplane("XY").box(3.2, 12, 1.6).translate((u, -J, z)))
    return o


def frame():
    o = box(-2.1, 1.7, -11.3, 11.3, 0, 19.6)
    o = o.union(box(0.15, 3.0, -17.6, 17.6, 2.6, ZS)).union(box(-0.4, 1.7, -17.6, 17.6, 2.6, 7.2))
    shelf = [
        (0.15, 17.6),
        (18, 26),
        (26, 26),
        (34.6, 21),
        (34.6, -10),
        (26, -26),
        (18, -26),
        (0.15, -17.6),
    ]
    o = o.union(poly(shelf, ZS - SH, ZS))
    o = o.union(
        box(-1.0, 10, -17.6, 17.6, 0, 1.6)
    )  # foot: without it the plate comes off the bed while it prints
    for y in (-17.6, -1.2, 15.2):  # ribs under it
        w = (
            cq.Workplane("XZ")
            .polyline([(0.15, 2.6), (3, 2.6), (11, ZS - SH), (0.15, ZS - SH)])
            .close()
        )
        o = o.union(w.extrude(-2.4).translate((0, y, 0)))
    # the right crank turns on this axle
    o = o.union(cyl(4.8, A1 + 0.3, ZS - SH, XB, -P)).union(cyl(3.0, A0 + 1.8, ZS - SH, XB, -P))
    o = o.cut(cyl(0.8, 0, ZS - 2, XB, -P))
    for k in (1, -1):  # the two arms turn on M2x12 screws
        u, y = XB + EU, k * (P + EY)
        o = o.union(cyl(3.4, A1 + 0.3, ZS - SH, u, y)).cut(cyl(0.8, 0, ZS - 2, u, y))
    o = o.cut(box(XB - 6.35, XB + 6.35, SY - 11.6, SY + 11.6, 13, 40))  # servo case 22.8 x 12.4
    o = o.cut(cyl(6.2, 13, 40, XB, P))
    for k in (1, -1):
        o = o.cut(cyl(0.8, ZS - SH + 0.8, ZS + 1, XB, SY + k * 13.9))  # ear screws, from above
    return o


def washer():
    return cyl(4.3, 0, 0.8).cut(cyl(1.15, -1, 2))


def servo_model():
    zb = ZS - 9.9
    return (
        box(XB - 6.2, XB + 6.2, SY - 11.4, SY + 11.4, ZS - 4, ZS + 18.5)
        .union(box(XB - 6.2, XB + 6.2, SY - 16.05, SY + 16.05, ZS, ZS + 2.5))
        .union(cyl(5.9, zb, ZS - 3.9, XB, P))
        .union(cyl(2.7, zb, ZS - 3.9, XB, P - 8.8))
    )


def horn():
    """far face at the bottom of its seat, plate 2 mm, hub towards the servo"""
    o = bar(0, 0, 3.5, 16.2, 0, 2.2, SEAT, SEAT + 2)
    return o.union(cyl(3.5, SEAT, SEAT + 2.9))


def screw(u, y, top):
    return cyl(1.9, top - 1.4, top, u, y)


def assembled(t, parts):
    """everything that moves, with the cranks at t degrees"""
    a = math.radians(t)
    cu, cy = L * math.cos(a), L * math.sin(a)

    def turn(o, u, y, d):
        return o.rotate((0, 0, 0), (0, 0, 1), d).translate((u, y, 0))

    left = parts["jaw_left"].translate((XB + cu, P + cy, 0))
    head = A0 + 1.2
    heads = (
        screw(XB + cu, P + cy, head)
        .union(screw(XB + cu + EU, P + cy + EY, head))
        .union(screw(XB + EU, P + EY, head))
    )
    return dict(
        crank_left=turn(parts["crank_left"], XB, P, t),
        crank_right=turn(parts["crank_right"], XB, -P, -t),
        arm_left=turn(parts["arm"], XB + EU, P + EY, t),
        arm_right=turn(parts["arm"], XB + EU, -P - EY, -t),
        jaw_left=left,
        jaw_right=left.mirror("XZ"),
        horn=turn(horn(), XB, P, t),
        screws_left=heads,
        screws_right=heads.mirror("XZ"),
    )


if __name__ == "__main__":
    import sys

    parts = dict(
        frame=frame(),
        crank_left=crank(True),
        crank_right=crank(False),
        arm=arm(),
        jaw_left=jaw(),
        jaw_right=jaw().mirror("XZ"),
        washer=washer(),
        servo_model=servo_model(),
    )
    for n, o in parts.items():
        b = o.val().BoundingBox()
        print(
            f"{n:12} solids {len(o.solids().vals())} valid {o.val().isValid()}",
            f"cm3 {sum(s.Volume() for s in o.solids().vals()) / 1000:.2f}",
            [round(x, 1) for x in (b.xlen, b.ylen, b.zlen)],
        )
        cq.exporters.export(o, f"{OUT}/{n}.stl", tolerance=0.03, angularTolerance=0.15)
        cq.exporters.export(o, f"{OUT}/{n}.step")
    bad = 0
    angles = [float(a) for a in sys.argv[1:]] or [CLOSED, -5, 8, 20, 35, 50, OPEN]
    for t in angles:  # collisions, common volumes in mm3
        moving = assembled(t, parts)
        everything = dict(frame=parts["frame"], servo=parts["servo_model"], **moving)
        names = list(everything)
        found = []
        for i, a in enumerate(names):
            for b in names[i + 1 :]:
                common = everything[a].intersect(everything[b]).solids().vals()
                v = sum(s.Volume() for s in common)
                if v > 0.05:
                    found.append((a, b, round(v, 1)))
        bad += len(found)
        gap = 2 * (P + L * math.sin(math.radians(t)) - J)
        print(
            f"cranks at {t:5.1f} deg, {gap:4.1f} mm open: common volumes {found or 'none'}",
            flush=True,
        )
        for n, o in moving.items():
            cq.exporters.export(o, f"{OUT}/pose{t:g}_{n}.stl", tolerance=0.05, angularTolerance=0.2)
    sys.exit(bad > 0)
