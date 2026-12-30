# /// script
# requires-python = ">=3.10,<3.14"
# dependencies = ["cadquery>=2.5"]
# ///
"""Gripper for the chin of Sesame: two fingers with gears, one MG90S. CadQuery, millimetres.

DRAFT: drawn and simulated, never printed, not reviewed yet. Known problems: ../README.md.
Axes: u forward from the front edge of the bottom cover, y to the robot's left, z up from the belly.
Parts: frame, jaw_left (with the tail the servo pulls), jaw_right, link, washer (print two).
The file to print, chin_with_gripper.stl, is the official bottom cover v121 joined to the frame.
"""

import math
import os

import cadquery as cq

OUT = os.path.join(os.path.dirname(os.path.abspath(__file__)), "out")
os.makedirs(OUT, exist_ok=True)
PU, P = 22.0, 9.0  # pivots: u, +-y
SU, SY = 7.6, -5.4  # servo shaft (shaft down, body centred on y = 0)
ZB = 6.2  # end of the servo boss, where the horn starts
ZS = (
    ZB + 9.9
)  # shelf under the ears (TowerPro: 9.9 from ear to boss end; 8.4 on SG90 models: then add a 1.5 mm shim under the ears)
TOE, LT, REAR, TH = 26.0, 50.0, 33.0, 2.8
OPEN = 51.0
Z0, Z1 = 0.8, 23.0  # jaw height
HZ0, HZ1 = 4.0, 15.0  # hubs
RP, A0, LL, RH = 14.0, 180.0, 8.0, 7.0
G0, G1 = 7.2, 11.2  # gear layer: between the tail (below) and the servo case (above, z 12.1)
HR = {True: 4.0, False: 7.2}  # bottom of the hub: left, right


def box(u0, u1, y0, y1, z0, z1):
    return cq.Workplane("XY").box(u1 - u0, y1 - y0, z1 - z0, centered=False).translate((u0, y0, z0))


def cyl(r, z0, z1, u=0, y=0):
    return cq.Workplane("XY").circle(r).extrude(z1 - z0).translate((u, y, z0))


def poly(pts, z0, z1):
    return cq.Workplane("XY").polyline(pts).close().extrude(z1 - z0).translate((0, 0, z0))


# ---- gears: 12 teeth, module 1.5, 25 degrees, 0.25 backlash
Z, AP = 12, math.radians(25)
M = 2 * P / Z
RB = P * math.cos(AP)
RO = P + 0.9 * M
RR = P - 1.2 * M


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


def jaw(sx):
    """drawn as the LEFT jaw around its pivot, closed; the right one is its mirror with the teeth moved by half a tooth and without tail"""
    t = math.radians(TOE)
    b = (LT - REAR * math.cos(t), -P + REAR * math.sin(t))
    n = (math.sin(t), math.cos(t))
    tip = (LT, -P + 0.15)
    o = cyl(4.9, HR[sx], HZ1)
    finger = poly(
        [
            tip,
            b,
            (b[0] + n[0] * TH, b[1] + n[1] * TH),
            (tip[0] + n[0] * TH - 0.8, tip[1] + n[1] * TH - 0.2),
            (tip[0] + 0.9, tip[1] + 0.9),
        ],
        Z0,
        Z1,
    )
    d = math.hypot(b[0] - 2, b[1] + 2)
    m = (-(b[1] + 2) / d, (b[0] - 2) / d)
    br = [(2, -2), b, (b[0] + n[0] * TH, b[1] + n[1] * TH), (2 + m[0] * 4.6, -2 + m[1] * 4.6)]
    arm = poly(br, HR[sx], HZ1).union(
        poly(br, Z0, 17.0).cut(cyl(9.0, -1, 30))
    )  # low near the pivot (roof above), full height outside
    high = poly(br, Z0, Z1).cut(cyl(15.0, -1, 30))
    pa = math.radians(15)
    post = (12 * math.cos(pa), 12 * math.sin(pa))
    post = cyl(1.9, 16.5, 21.5, *post).union(
        cyl(2.7, 20.6, 21.8, *post)
    )  # the rubber band hooks here
    o = o.union(arm).union(high).union(finger).union(post)
    o = o.union(
        cyl(RR, G0, G1).intersect(
            poly(
                [
                    (0, 0),
                    (12 * math.cos(math.radians(-150)), 12 * math.sin(math.radians(-150))),
                    (-12, -12),
                    (0, -16),
                    (12 * math.cos(math.radians(-55)), 12 * math.sin(math.radians(-55))),
                ],
                0,
                30,
            )
        )
    )
    for i in range(Z):
        a = -90 + (i + (0 if sx else 0.5)) * 360 / Z
        a = (a + 180) % 360 - 180
        if -152 <= a <= -62:
            o = o.union(tooth(math.radians(a), G0, G1))
    if sx:
        a = math.radians(A0)
        e = (RP * math.cos(a), RP * math.sin(a))
        s = (-math.sin(a) * 2.6, math.cos(a) * 2.6)
        o = (
            o.union(
                poly(
                    [
                        (s[0], s[1]),
                        (e[0] + s[0], e[1] + s[1]),
                        (e[0] - s[0], e[1] - s[1]),
                        (-s[0], -s[1]),
                    ],
                    HZ0,
                    6.0,
                )
            )
            .union(cyl(2.6, HZ0, 6.0, *e))
            .cut(cyl(0.8, 0, 7.0, *e))
        )
    o = o.cut(cyl(3.2, 0, 30))  # axle 6.0, hole 6.4
    # notches that keep a wound rubber band in place on the finger
    for k in (7, 15, 23):
        c = (LT - k * math.cos(t), -P + k * math.sin(t))
        for z in (Z0, Z1):
            o = o.cut(
                cq.Workplane("XY")
                .box(3.2, 12, 1.6)
                .rotate((0, 0, 0), (0, 0, 1), -TOE)
                .translate((c[0] + n[0] * 1.4, c[1] + n[1] * 1.4, z))
            )
    return o if sx else o.mirror("XZ")


def frame():
    o = (
        box(-2.1, 1.7, -11.3, 11.3, 0, 19.6)
        .union(box(0.15, 1.7, -17.6, 17.6, 2.6, ZS))
        .union(box(-0.4, 1.7, -17.6, 17.6, 2.6, 7.2))
    )  # back plate, tongue in the recess of the frame
    for k in (1, -1):
        y0, y1 = sorted((k * 11.7, k * 17.6))
        o = o.union(box(0, 15.9, y0, y1, ZS - 4.6, ZS))  # pads under the ears
        w = (
            cq.Workplane("XZ")
            .polyline([(0, 2.6), (1.7, 2.6), (14, ZS - 4.6), (0, ZS - 4.6)])
            .close()
            .extrude(2.0)
        )
        o = o.union(w.translate((0, 17.6 if k > 0 else -15.6, 0)))  # gussets
    o = o.union(box(14.0, 16.0, -17.6, 17.6, 12.0, 18.6))
    roof = poly(
        [
            (14.0, -17.6),
            (PU, -15.6),
            (PU + 4, -13),
            (PU + 5.4, -9),
            (PU + 5.4, 9),
            (PU + 4, 13),
            (PU, 15.6),
            (14.0, 17.6),
        ],
        HZ1 + 0.3,
        18.6,
    )
    o = o.union(roof)
    o = o.cut(box(1.5, 13.95, -11.6, 11.6, 7.0, 40))  # servo case 22.8 x 12.4
    for y in (P, -P):
        h = HR[y > 0]
        o = o.union(cyl(3.0, h - 0.3, 16, PU, y)).cut(
            cyl(0.8, 0, h + 8, PU, y)
        )  # axles, M2x8 from below
    for y in (-13.9, 13.9):
        o = o.cut(cyl(0.8, ZS - 7, ZS + 1, SU, y))  # ear screws, from above
    return o


def link():
    o = box(0, LL, -1.7, 1.7, 0, 2.2).union(cyl(2.6, 0, 2.2)).union(cyl(2.6, 0, 2.2, LL))
    return o.cut(cyl(1.15, -1, 4)).cut(cyl(1.15, -1, 4, LL))


def washer():
    return cyl(4.5, 0, 0.8).cut(cyl(1.15, -1, 2))


def servo_model():
    o = (
        box(SU - 6.2, SU + 6.2, -11.4, 11.4, ZB + 5.9, ZB + 28.4)
        .union(box(SU - 6.2, SU + 6.2, -16.05, 16.05, ZS, ZS + 2.5))
        .union(cyl(5.9, ZB, ZB + 6, SU, SY))
        .union(cyl(2.7, ZB, ZB + 6, SU, SY + 8.8))
    )
    return o


def horn(th):
    a = math.radians(th)
    e = (7.6 * math.cos(a), 7.6 * math.sin(a))
    s = (-math.sin(a) * 2.35, math.cos(a) * 2.35)
    o = cyl(3.5, ZB - 3.7, ZB).union(
        poly(
            [(s[0], s[1]), (e[0] + s[0], e[1] + s[1]), (e[0] - s[0], e[1] - s[1]), (-s[0], -s[1])],
            ZB - 2,
            ZB,
        )
    )
    return o.translate((SU, SY, 0))


def pose(phi):
    """position of tail pin and horn hole for a jaw opened by phi, in u, y"""
    a = math.radians(A0 + phi)
    X = (PU + RP * math.cos(a), P + RP * math.sin(a))
    d = (X[0] - SU, X[1] - SY)
    r = math.hypot(*d)
    c = (RH**2 + r**2 - LL**2) / (2 * RH * r)
    th = math.atan2(d[1], d[0]) - math.acos(max(-1, min(1, c)))
    return X, (SU + RH * math.cos(th), SY + RH * math.sin(th)), math.degrees(th)


def assembled(phi, gl, gr):
    X, C, th = pose(phi)
    al = math.degrees(math.atan2(X[1] - C[1], X[0] - C[0]))
    return dict(
        jaw_left=gl.rotate((0, 0, 0), (0, 0, 1), phi).translate((PU, P, 0)),
        jaw_right=gr.rotate((0, 0, 0), (0, 0, 1), -phi).translate((PU, -P, 0)),
        link=link().rotate((0, 0, 0), (0, 0, 1), al).translate((C[0], C[1], 1.7)),
        horn=horn(th),
    )


if __name__ == "__main__":
    gl, gr, te, bi, ro, se = jaw(True), jaw(False), frame(), link(), washer(), servo_model()
    for n, o in (
        ("jaw_left", gl),
        ("jaw_right", gr),
        ("frame", te),
        ("link", bi),
        ("washer", ro),
        ("servo_model", se),
    ):
        v = o.val()
        print(
            f"{n:12} solids {len(o.solids().vals())} valid {v.isValid()}",
            f"cm3 {sum(s.Volume() for s in o.solids().vals()) / 1000:.2f}",
            [
                round(x, 1)
                for x in (
                    o.val().BoundingBox().xlen,
                    o.val().BoundingBox().ylen,
                    o.val().BoundingBox().zlen,
                )
            ],
        )
        cq.exporters.export(o, f"{OUT}/{n}.stl", tolerance=0.03, angularTolerance=0.15)
        cq.exporters.export(o, f"{OUT}/{n}.step")
    fixed = dict(frame=te, servo=se)
    for phi in (0, 8, 16, 25, 35, 45, 51):  # collisions, common volumes in mm3
        m = assembled(phi, gl, gr)
        everything = {**fixed, **m}
        k = list(everything)
        u = []
        for i, a in enumerate(k):
            for b in k[i + 1 :]:
                if (a, b) in (("frame", "servo"),):
                    continue
                try:
                    v = sum(
                        s.Volume() for s in everything[a].intersect(everything[b]).solids().vals()
                    )
                except Exception:
                    v = 0
                if v > 0.3:
                    u.append((a, b, round(v, 1)))
        X, C, th = pose(phi)
        print(f"open {phi:2} deg: horn at {th:.0f} deg, common volumes {u or 'none'}")
        if phi in (0, 25, 51):
            for n, o in m.items():
                cq.exporters.export(
                    o, f"{OUT}/pose{phi}_{n}.stl", tolerance=0.05, angularTolerance=0.2
                )
