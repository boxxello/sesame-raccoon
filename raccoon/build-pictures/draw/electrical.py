"""Plates 01 and 03 to 07: wiring. Run: python3 electrical.py [01 03 ...]

Pins, servo order: servoPins, I2C_SDA, I2C_SCL and ServoNames in the firmware. Holes and values: the build notes.
"""

import sys

from PIL import Image, ImageDraw
from style import (
    BAD,
    BRASS,
    CHIP,
    COPPER,
    DARK,
    GND,
    GREY,
    INK,
    OK,
    PALE,
    PANEL_BAD,
    PANEL_OK,
    PCB,
    SCL,
    SDA,
    SIG,
    SOLDER,
    V3,
    V5,
    K,
    Plate,
)

# header column, channel, servo, joint, GPIO
SERVOS = [
    ("B", "S0", "R1", "front right", "hip", 4),
    ("C", "S1", "R2", "rear right", "hip", 5),
    ("D", "S2", "L1", "front left", "hip", 6),
    ("E", "S3", "L2", "rear left", "hip", 7),
    ("F", "S4", "R4", "rear right", "leg", 10),
    ("G", "S5", "R3", "front right", "leg", 11),
    ("H", "S6", "L3", "front left", "leg", 12),
    ("I", "S7", "L4", "rear left", "leg", 13),
]


def p01():
    p = Plate(
        1800,
        "1. The whole circuit",
        "Hand-wired Sesame robot with a Waveshare ESP32-S3-Zero. Follow the names on the wires, not only the colours.",
    )
    # power line
    p.box(40, 160, 250, 310, "BATTERY\n2S, 7.4 V", "#dfeedd")
    p.wire([(250, 195), (470, 195)], V5)
    p.wire([(690, 195), (900, 195)], V5)
    p.wire([(250, 280), (900, 280)], GND)
    p.box(470, 158, 690, 232, "SWITCH", "#e2e2e2")
    p.box(900, 160, 1150, 310, "UBEC\nset to 5 V", "#dde7f5")
    p.text(360, 170, "+", 32, V5, True, "mm")
    p.text(795, 170, "+", 32, V5, True, "mm")
    p.text(580, 303, "black: minus, not cut", 23, INK, True, "mm")
    p.text(
        385,
        322,
        "On the robot we tested, the switch is in\nthe minus wire. Both ways break the circuit.",
        22,
        GREY,
        narrow=True,
    )
    p.text(900, 322, "measure 4.9 to 5.4 V here\nbefore you connect the rest", 23, BAD, True)
    # rails
    x0, dx, yg, yv, ys = 330, 125, 640, 735, 825
    p.wire([(1150, 195), (1450, 195), (1450, yv), (110, yv), (110, 1010 + 20)], V5)
    p.wire([(1150, 280), (1390, 280), (1390, yg), (60, yg), (60, 1590), (1090, 1590)], GND)
    p.tag(1300, 195, "+5 V", V5)
    p.tag(1275, 280, "GROUND", GND)
    p.text(85, yg - 42, "GROUND rail", 25, GND, True, narrow=True)
    p.text(135, yv - 42, "+5 V rail", 25, V5, True, narrow=True)
    p.text(135, ys - 16, "signal", 25, "#a85600", True, narrow=True)
    for i, (c, s, n, where, part, pin) in enumerate(SERVOS):
        x = x0 + i * dx
        p.rect(x - 59, 430, x + 59, 592, PALE, "#777", 2)
        p.text(x, 456, n, 30, INK, True, "mm")
        p.text(x, 494, where, 22, INK, False, "mm", True)
        p.text(x, 522, part, 22, INK, False, "mm", True)
        p.text(x, 562, f"plug {s}", 22, GREY, True, "mm", True)
        p.wire([(x, ys), (x, 880)], SIG, 7)
        for y, col in ((yg, GND), (yv, V5), (ys, SIG)):
            p.rect(x - 15, y - 15, x + 15, y + 15, col, "white", 3, 4)
        p.tag(x, 895, f"GPIO {pin}", SIG, 23, ink=INK, narrow=True, pad=(8, 6))
    p.text(
        270,
        385,
        "8 SERVOS. Brown wire to ground, red to +5 V, orange is the signal.",
        26,
        INK,
        True,
    )
    # capacitor
    x = 1300
    p.wire([(x, yg), (x, 672)], GND, 7)
    p.wire([(x, 700), (x, yv)], V5, 7)
    p.rect(x - 36, 668, x + 36, 678, GND, None, 0, 1)
    p.rect(x - 36, 696, x + 36, 706, V5, None, 0, 1)
    p.tag(x - 58, 687, "C", "#555", 24)
    p.panel(
        1490,
        575,
        1770,
        760,
        "C = capacitor",
        ["1000 uF, 16 V", "stripe (−) to ground", "long leg (+) to +5 V"],
        "plain",
        23,
    )
    for q in ((1390, yg, GND), (1450, yv, V5), (x, yg, GND), (x, yv, V5)):
        p.dot(q[0], q[1], 10, q[2], "white")
    # ESP32
    used = {str(s[5]): SIG for s in SERVOS} | {"5V": V5, "GND": GND, "3V3": V3, "9": SCL, "8": SDA}
    ex, ey, ew = 640, 1000, 260
    pin = {
        n: (
            ex + (n in Plate.RIGHT) * ew,
            ey + 50 + 50 * (Plate.RIGHT if n in Plate.RIGHT else Plate.LEFT).index(n),
        )
        for n in Plate.LEFT + Plate.RIGHT
    }
    y5, y0 = pin["5V"][1], pin["GND"][1]
    p.wire([(110, 1030), (110, y5), pin["5V"]], V5)
    p.wire([(60, y0), pin["GND"]], GND)
    p.dot(60, y0, 10, GND, "white")
    y3 = pin["3V3"][1]
    p.wire([pin["3V3"], (400, y3), (400, 1535), (1090, 1535)], V3, 7)
    p.wire([pin["9"], (1090, pin["9"][1])], SCL, 7)
    p.wire([pin["8"], (1090, pin["8"][1])], SDA, 7)
    for c, s, n, _, _, g in SERVOS:
        a, b = pin[str(g)]
        t = 1 if a > ex else -1
        p.wire([(a, b), (a + t * 50, b)], SIG, 7)
        p.tag(a + t * 110, b, f"{s}  {n}", SIG, 23, ink=INK)
    p.esp32(ex, ey, ew, 50, used)
    p.diode(270, y5)
    p.text(150, 972, "1N5822 diode: stripe faces the ESP32", 23, INK, True, narrow=True)
    p.tag(520, y0, "GROUND", GND, 22)
    p.tag(500, y3, "3.3 V", V3, 22)
    # modules
    yy = [pin["9"][1], pin["8"][1], 1535, 1590]
    p.rect(1090, 1290, 1370, 1640, "#5b2d82", INK)
    p.rect(1500, 1290, 1760, 1640, DARK, INK)
    for y, t, c in zip(yy, ("SCL", "SDA", "VCC", "GND"), (SCL, SDA, V3, GND)):
        p.wire([(1370, y), (1500, y)], c, 7)
        for a in (1090, 1370, 1500):
            p.dot(a, y, 11, "#f2c94c", "#333")
        p.text(1112, y, t, 24, "white", True, "lm")
        p.text(1522, y, t, 24, "white", True, "lm")
    p.text(1230, 1475, "BALANCE SENSOR\nMPU-6050", 24, "white", True, "mm", True)
    p.text(1640, 1475, "DISPLAY\nOLED", 24, "white", True, "mm")
    p.tag(1000, yy[0], "SCL", SCL, 22, ink=INK)
    p.tag(1000, yy[1], "SDA", SDA, 22)
    p.tag(1000, 1535, "3.3 V", V3, 22)
    p.tag(800, 1590, "GROUND", GND, 22)
    p.text(40, 322, "Check + and − with a meter\nfirst: see picture 3", 23, BAD, True, narrow=True)
    p.panel(
        1130,
        985,
        1770,
        1255,
        "Four rules",
        [
            "Display and sensor: 3V3 pad only, never +5 V.",
            "All grounds join on the ground rail.",
            "Battery goes to the UBEC input only.",
            "Our program has these pins already (picture 5).",
        ],
        "note",
        25,
        48,
    )
    p.usb_rule(1665)
    p.footer(1762)
    p.save("01-wiring-overview.png")


def p04():
    p = Plate(
        2520,
        "4. Perfboard map: which hole does what",
        "Perfboard 3 x 7 cm, 10 x 24 holes. Use the letters and numbers printed on the board.",
    )
    # header side
    p.heading(
        40, 142, "A. HEADER SIDE (the servo plugs go in here). Letter A is on the RIGHT.", 30, OK
    )
    u, x0, y0 = 62, 130, 280
    h = p.perfboard(x0, y0, u, "header")
    px = h("P1")[0]
    ov = Image.new("RGBA", p.im.size, (0, 0, 0, 0))
    ImageDraw.Draw(ov).rectangle(
        [(x0 - u * 0.75) * K, (y0 - u * 0.75) * K, px * K, (y0 + 9 * u + u * 0.75) * K],
        fill=(255, 255, 255, 190),
    )
    p.im.paste(Image.alpha_composite(p.im.convert("RGBA"), ov).convert("RGB"))
    p.d = ImageDraw.Draw(p.im)
    p.text(
        (x0 + px) / 2 - 20, y0 + 4.5 * u, "this part is\ncut off", 32, BAD, True, "mm", halo="white"
    )
    p.dashed((px, y0 - 40), (px, y0 + 9 * u + 62), BAD, 7, 20)
    p.text(px, y0 + 9 * u + 84, "CUT through the holes of column P", 25, BAD, True, "mm")
    for r, col in ((8, SIG), (9, V5), (10, GND)):
        a, y = h(f"J{r}")
        b = h(f"B{r}")[0]
        p.rect(a - 28, y - 28, b + 28, y + 28, "#2b2b2b", "#000", 2, 5)
        for c in "BCDEFGHIJ":
            q = h(f"{c}{r}")[0]
            p.rect(
                q - 14,
                y - 14,
                q + 14,
                y + 14,
                "#9a9a9a" if (c, r) == ("J", 8) else col,
                "white",
                3,
                3,
            )
    # capacitor
    kx, y9, y10 = h("K9")[0], h("K9")[1], h("K10")[1]
    cx0, cx1, cy0, cy1 = h("N1")[0] - 24, h("K1")[0] + 24, h("K2")[1] - 26, h("K7")[1] + 24
    p.wire([(cx0 + 62, cy1), (cx0 + 62, y10), (kx, y10)], GND, 8)
    p.wire([(cx1 - 62, cy1), (cx1 - 62, y9), (kx, y9)], V5, 8)
    p.rect(cx0, cy0, cx1, cy1, DARK, INK, 3, 16)
    p.rect(cx0 + 12, cy0 + 4, cx0 + 50, cy1 - 4, "#d5dbe6", None, 0, 4)
    for i in range(4):
        p.text(cx0 + 31, cy0 + 60 + i * 72, "−", 30, INK, True, "mm")
    p.text(
        (cx0 + cx1) / 2 + 24,
        (cy0 + cy1) / 2,
        "CAPACITOR\n1000 uF\n16 V\nlying flat",
        23,
        "white",
        True,
        "mm",
        True,
    )
    p.dot(kx, y9, 13, V5, "white")
    p.dot(kx, y10, 13, GND, "white")
    p.box(
        h("H1")[0] - 20,
        h("H3")[1] - 8,
        h("B1")[0] + 20,
        h("H4")[1] + 30,
        "Capacitor legs: a sleeve on\nBOTH. Red on +, black on −",
        "white",
        INK,
        25,
        INK,
        r=8,
        lw=3,
        narrow=True,
    )
    yb = y0 + 9 * u + 46
    for c, s, n, *_ in SERVOS:
        p.text(h(f"{c}10")[0], yb + 38, f"{s}\n{n}", 23, INK, True, "mm", True)
    p.text(h("J10")[0], yb + 38, "UBEC", 22, BAD, True, "mm", True)
    y = yb + 100
    p.tag(40 + 12, y, "ROW 8  signal: orange wire of the plug", SIG, 25, "lm", INK)
    p.tag(665, y, "ROW 9  +5 V: red wire, middle", V5, 25, "lm")
    p.tag(1165, y, "ROW 10  ground: brown wire, at the edge", GND, 25, "lm")
    # solder side
    y = 1075
    p.heading(
        40,
        y,
        "B. SOLDER SIDE (same board turned over). Letter A is on the LEFT. Red dashes: the cut.",
        30,
        OK,
    )
    u, x1, y1 = 56, 330, y + 125
    g = p.perfboard(x1, y1, u, "solder", "ABCDEFGHIJKLMNOP", range(5, 11))
    for r in range(5, 11):  # row numbers go to the right here: the rails leave on the left
        a, b = g(f"A{r}")
        p.rect(a - u * 0.75 - 48, b - 17, a - u * 0.75 - 6, b + 17, "white", None, 0, 0)
    p.texts = [t for t in p.texts if not (t[1] in {str(r) for r in range(5, 11)} and t[0][1] > y)]
    for r, col, t in ((9, V5, "to the diode"), (10, GND, "to ESP32 GND")):
        a, b = g(f"J{r}")
        p.wire([(150, b), (a, b)], col, 12)
        for c in "BCDEFGHIJ":
            p.dot(*g(f"{c}{r}"), 13)
        p.wire([g(f"K{r}"), (a, b)], "#8d8d8d", 7)
        p.dot(*g(f"K{r}"), 10)
        p.dot(a, b, 13)
        p.tag(52, b, t, col, 22, "lm", narrow=True, pad=(10, 3))
    for c, *_ in SERVOS:
        a, b = g(f"{c}6")
        e = g(f"{c}8")[1]
        p.wire([(a, b), (a, e - 24)], SIG, 9)
        p.wire([(a, e - 24), (a, e)], COPPER, 5)
        p.dot(a, e, 13)
        p.dot(a, b, 9, SIG)
    p.dot(*g("J8"), 13)
    a, b = g("J9")
    p.rect(a - 24, b - 24, g("K9")[0] + 22, g("K10")[1] + 24, None, OK, 5, 14)
    for r, t, col in (
        (6, "Row 6: signal wire comes through", INK),
        (7, "Row 7: stays empty, no solder", INK),
        (8, "Row 8: solder the signal wire HERE", "#a85600"),
        (9, "Row 9: +5 V rail, bare wire J to A", V5),
        (10, "Row 10: ground rail, bare wire J to A", GND),
    ):
        p.text(1235, g(f"A{r}")[1], t, 25, col, True, "lm", True)
    p.text(1235, g("A5")[1], "Row 5: empty (rows 1 to 4 not shown)", 24, GREY, False, "lm", True)
    cut = g("P5")[0]
    p.dashed((cut, g("P5")[1] - 40), (cut, g("P10")[1] + 55), BAD, 6, 18)
    y = g("A10")[1] + 75
    p.panel(
        40,
        y,
        890,
        y + 400,
        "Order",
        [
            "1. Three 9-pin headers in B to J: rows 8, 9 and 10.",
            "2. Ground rail (row 10), then +5 V rail (row 9).\n    No beep between the rows after each one.",
            "3. Capacitor.   4. UBEC output (picture 3).",
            "5. The two tests in the yellow box.",
            "6. Signal wires (picture 5), then the ground of\n    display and sensor at I10 (picture 6).",
            "7. Cut the board last. Tape over the bare rails.",
        ],
        "plain",
        25,
        38,
    )
    p.panel(
        910,
        y,
        1760,
        y + 400,
        "The two rails",
        [
            "One 22 AWG wire each, about 12 cm: black for\nground, red for +5 V. Strip 3 cm at one end.",
            "Twist the bare part and put solder on it: stiff, no\nloose strand. Row 9 and row 10 are only 2.5 mm apart.",
            "The bare part lies from J to A. The covered rest\nleaves at A: black to ESP32 GND, red to the diode.",
            "The ground wire lies on the outer side of its pins.",
        ],
        "plain",
        25,
        38,
    )
    y += 420
    p.panel(
        40,
        y,
        890,
        y + 385,
        "Green frame",
        [
            "Capacitor: + leg (long) in K9, − leg (stripe) in K10.\nPut a sleeve on both legs first: red on +, black on −.\nOnly the tips stay bare.",
            "Bend the tips over to J9 and J10 and solder them.",
            "UBEC output: red to J9, black to J10. Solder the two\nwires: a ninth plug does not fit next to eight.\nThis joint is our proposal, not confirmed on a robot.",
            "J8 is not used.",
        ],
        "ok",
        25,
        37,
    )
    p.panel(
        910,
        y,
        1760,
        y + 385,
        "Two tests before you go on",
        [
            "1. All unplugged: no beep between rows 8, 9 and 10.\nOne short beep from the capacitor is normal.",
            "2. No servos, no diode, no USB. Tape the free end of\nthe red wire. Plug in the battery. Red probe on\nrow 9, black probe on row 10: 4.9 to 5.4 V, no\nminus sign. Then unplug the battery again.",
            "After the cut the board is about 43 mm long. More\nthan 44 mm does not fit in the cover (3D model).",
        ],
        "note",
        25,
        37,
    )
    p.usb_rule(y + 405)
    p.footer(y + 504)
    p.save("04-perfboard-map.png")


def side_view(p, x, y, good, u=70):
    """Cut through the board, solder side up. x = centre of row 5."""
    t = 46
    p.rect(x - 40, y, x + 5 * u + 40, y + t, "#9cc48a", "#4b7a3a", 2, 3)
    for i in range(6):
        q = x + i * u
        p.rect(q - 23, y - 7, q + 23, y, COPPER, None, 0, 1)
        p.rect(q - 9, y - 7, q + 9, y + t - 1, "white", None, 0, 0)
        p.text(q, y - 60, str(i + 5), 25, INK, True, "mm")
        if i > 2:
            p.rect(q - 6, y - 24, q + 6, y + 250, BRASS, "#8a6d1d", 1, 2)
            p.rect(q - 33, y + t, q + 33, y + t + 62, "#2b2b2b", "#000", 2, 3)
            p.dot(q, y - 12, 20)
    a = x + u
    if good:
        p.wire(
            [(a - 85, y + 215), (a - 12, y + 150), (a, y + 105), (a, y - 24), (a + 100, y - 24)],
            SIG,
            13,
        )
        p.wire([(a + 100, y - 24), (x + 3 * u, y - 24)], COPPER, 6)
        p.dot(x + 3 * u, y - 18, 24)
    else:
        p.wire([(a - 85, y + 215), (a - 12, y + 150), (a, y + 105), (a, y + 20)], SIG, 13)
        p.wire([(a, y + 20), (a, y - 12)], COPPER, 6)
        p.dot(a, y - 12, 20)
        p.arrow((a + 70, y - 30), (a + 26, y - 30), BAD, 4, 14)
        p.arrow((a + 70, y - 30), (a + 114, y - 30), BAD, 4, 14)


def p05():
    p = Plate(
        2010,
        "5. The 8 signal wires",
        "Thin wire (30 AWG), about 10 cm each. Write the servo name on every wire.",
    )
    p.heading(40, 142, "A. Perfboard, SOLDER SIDE (letter A on the left)", 30, OK)
    u, x0, y0 = 78, 250, 400
    h = p.perfboard(x0, y0, u, "solder", "ABCDEFGHIJK", range(5, 11), 24)
    for r, col in ((9, V5), (10, GND)):
        a, b = h(f"J{r}")
        p.wire([(x0 - 48, b), (a, b)], col, 13)
        for c in "BCDEFGHIJ":
            p.dot(*h(f"{c}{r}"), 17)
    p.dot(*h("J8"), 17)
    p.text(x0 - 75, 250, "goes to\nESP32 pad", 24, INK, True, "rm")
    for c, s, n, _, _, g in SERVOS:
        a, b = h(f"{c}6")
        e = h(f"{c}8")[1]
        p.tag(a, 230, str(g), SIG, 30, ink=INK)
        p.text(a, 290, f"{s} {n}", 23, INK, True, "mm", True)
        p.wire([(a, b), (a, e - 34)], SIG, 13)
        p.wire([(a, e - 34), (a, e)], COPPER, 6)
        p.dot(a, e, 19)
        p.dot(a, b, 11, SIG, INK)
        p.text(a, e, f"{c}8", 22, INK, True, "mm", True)
    for r, t, col in (
        (6, "Row 6: the wire comes out here,\nfrom the header side", INK),
        (7, "Row 7: empty, no solder", INK),
        (8, "Row 8: solder the bare tip HERE,\nonto the header pin", "#a85600"),
        (9, "Row 9: +5 V, do not touch", V5),
        (10, "Row 10: ground, do not touch", GND),
    ):
        p.text(1115, h(f"A{r}")[1], t, 26, col, True, "lm")
    y = 905
    p.heading(40, y, "B. Side view, solder side up (numbers = rows)", 30, OK)
    p.text(260, y + 80, "CORRECT", 34, OK, True, "mm")
    p.text(810, y + 80, "WRONG", 34, BAD, True, "mm")
    p.text(260, y + 122, "bare tip soldered to pin 8", 25, INK, False, "mm")
    p.text(810, y + 122, "soldered only in row 6", 25, INK, False, "mm")
    side_view(p, 95, y + 225, True)
    side_view(p, 645, y + 225, False)
    p.text(
        270,
        y + 515,
        "The wire enters from the header side.\nThe insulation goes over row 7.",
        24,
        INK,
        False,
        "mm",
    )
    p.text(
        820,
        y + 515,
        "The rings are not joined together,\nso the signal never reaches pin 8.",
        24,
        BAD,
        True,
        "mm",
        True,
    )
    p.heading(1110, y, "C. ESP32-S3-Zero, component side", 30, OK)
    ex, ey, ew = 1325, y + 85, 250
    used = {str(s[5]): SIG for s in SERVOS}
    pin = p.esp32(ex, ey, ew, 46, used)
    for c, s, n, _, _, g in SERVOS:
        a, b = pin[str(g)]
        t = 1 if a > ex else -1
        p.wire([(a + t * 14, b), (a + t * 50, b)], SIG, 8)
        p.tag(a + t * 110, b, f"{c}8  {n}", SIG, 23, ink=INK)
    p.text(
        ex + ew + 24,
        (pin["9"][1] + pin["8"][1]) / 2,
        "9 and 8:\ndisplay, sensor",
        22,
        GREY,
        True,
        "lm",
        True,
    )
    p.panel(
        40,
        1475,
        1760,
        1640,
        "Check with everything unplugged (battery and USB)",
        [
            "Beep between each row 8 pin and its ESP32 pad: yes.     Beep between two neighbours: no.",
            "The order is not 1 to 8: S4 is R4 and S5 is R3.",
        ],
        "note",
        26,
        42,
    )
    p.panel(
        40,
        1660,
        1760,
        1860,
        "The pins in the program",
        [
            "Our program (raccoon/robot/sesame-s3zero) has these pins already: nothing to change.",
            "Official program (sesame-firmware-main.ino): it comes set for another board and does not work with this wiring.",
            "Use its lines marked Distro Board V3.2:   I2C_SDA 8     I2C_SCL 9     servoPins[8] = {4, 5, 6, 7, 10, 11, 12, 13}",
        ],
        "note",
        26,
        44,
    )
    p.usb_rule(1878)
    p.footer(1974)
    p.save("05-signal-wires.png")


def p06():
    p = Plate(
        1686,
        "6. Display and balance sensor on the same 4 wires",
        "OLED display and MPU-6050 sensor. The sensor sits in the middle: 2 wires on each of its pins.",
    )
    y = [300, 390, 480, 570]
    names, cols = ("GND", "VCC", "SCL", "SDA"), (GND, V3, SCL, SDA)
    p.box(40, 250, 420, 340, "PERFBOARD\nground rail (row 10)", PCB, size=24, edge="#4b7a3a")
    p.rect(40, 352, 420, 660, CHIP, "#0e2c5c")
    p.rect(800, 190, 1120, 660, "#5b2d82", INK)
    p.rect(1440, 190, 1760, 660, DARK, INK)
    p.text(200, 625, "ESP32-S3-Zero", 25, "white", True, "mm")
    p.text(960, 230, "BALANCE SENSOR\nMPU-6050", 26, "white", True, "mm")
    p.text(1600, 230, "DISPLAY\nOLED", 26, "white", True, "mm")
    for _k, (yy, n, c, a, t) in enumerate(
        zip(
            y,
            names,
            cols,
            ("", "3V3", "9", "8"),
            ("GROUND, black", "3.3 V", "SCL, yellow", "SDA, blue"),
        )
    ):
        p.wire([(420, yy), (800, yy)], c, 11)
        p.wire([(1120, yy), (1440, yy)], c, 11)
        for q in (420, 800, 1120, 1440):
            p.dot(q, yy, 15, "#f2c94c", "#333")
        if a:
            p.text(392, yy, a, 30, "white", True, "rm")
        p.text(960, yy, n, 30, "white", True, "mm")
        p.text(1470, yy, n, 30, "white", True, "lm")
        for q in (610, 1280):
            p.tag(q, yy, t, c, 24, ink=INK if n == "SCL" else "white")
    p.rect(40, 690, 1760, 780, PANEL_BAD, BAD, 4, 14)
    p.text(
        900,
        735,
        "VCC goes to the 3V3 pad. Never to 5 V: the ESP32 pins only take 3.3 V.",
        34,
        BAD,
        True,
        "mm",
    )
    # where the pads are
    p.heading(40, 815, "Where the pads are (component side)", 30, OK)
    pin = p.esp32(230, 905, 240, 50, {"3V3": V3, "9": SCL, "8": SDA, "5V": "#f2c94c"})
    p.cross(202, pin["5V"][1])
    p.text(176, pin["5V"][1], "NO", 28, BAD, True, "rm")
    for n, t, c in (("3V3", "VCC", V3), ("9", "SCL", SCL), ("8", "SDA", SDA)):
        a, b = pin[n]
        s = 1 if a > 230 else -1
        p.wire([(a + s * 14, b), (a + s * 50, b)], c, 9)
        p.tag(a + s * 92, b, t, c, 26, ink=INK if n == "9" else "white")
    # notes
    p.panel(
        720,
        815,
        1760,
        1035,
        "Follow the printed names, not the position",
        [
            "The pin order changes from one module to another.",
            "Many displays start with GND, many sensors start with VCC.",
            "Read the name next to each pin before you solder.",
        ],
        "note",
        27,
        44,
    )
    p.panel(
        720,
        1055,
        1760,
        1230,
        "On the sensor use only 4 pins",
        ["VCC, GND, SCL, SDA.", "Leave XDA, XCL, AD0 and INT empty."],
        "plain",
        27,
        44,
    )
    p.panel(
        720,
        1250,
        1760,
        1425,
        "Check",
        [
            "Power off: no beep between any two of the 4 wires.",
            "I2C addresses: display 0x3C, sensor 0x68.",
        ],
        "ok",
        27,
        44,
    )
    p.text(
        40,
        1450,
        "The sensor is optional: without it, wire the display to the same 4 points. Our program uses it to walk straight and to\nstop the motors after a fall. The official Sesame program does not read it.",
        26,
        GREY,
    )
    p.usb_rule(1541)
    p.footer(1641)
    p.save("06-display-and-balance-sensor.png")


def p07():
    p = Plate(
        1645,
        "7. The diode between the +5 V rail and the ESP32",
        "1N5822: a Schottky diode, 3 A, 40 V. Fit it last, after all the other joints are checked.",
    )
    y = 280
    p.box(40, y - 80, 330, y + 80, "PERFBOARD\n+5 V rail\n(row 9)", PCB, edge="#4b7a3a", size=27)
    p.box(1450, y - 80, 1760, y + 80, "ESP32-S3-Zero\n5V pad", CHIP, "white", 28, "#0e2c5c")
    p.wire([(330, y), (720, y)], V5, 16)
    p.wire([(1080, y), (1450, y)], V5, 11)
    p.diode(900, y, 230, 96)
    p.text(875, y, "1N5822", 27, "white", True, "mm")
    for q in (706, 1094):
        p.dot(q, y, 20)
    p.text(520, y - 42, "thick red wire", 26, V5, True, "mm")
    p.text(1268, y - 42, "short wire, 3 to 4 cm", 26, V5, True, "mm")
    sx = 900 + 230 * 0.29
    p.arrow((sx, y + 118), (sx, y + 56), OK, 7, 24)
    p.text(sx, y + 142, "The light STRIPE faces the ESP32", 32, OK, True, "mm")
    p.arrow((450, y + 142), (590, y + 142), V5, 6, 22)
    p.text(40, y + 142, "current flows this way only", 25, V5, True, "lm")
    # joints
    p.heading(40, 480, "How to join it", 32, OK)
    y = 622
    for k, t in enumerate(
        (
            "1. FIRST slide the sleeve on.",
            "2. Solder both joints.",
            "3. Slide it over, then warm it.",
        )
    ):
        x = 40 + k * 580
        p.text(x, 536, t, 26, INK, True)
        p.wire([(x + 11, y + 12), (x + 215, y + 12)], V5, 22)
        p.wire([(x + 460, y + 10), (x + 545, y + 10)], V5, 11)
        if k < 2:
            p.wire([(x + 215, y + 12), (x + 268, y + 12)], COPPER, 12)
            p.wire([(x + 412, y + 10), (x + 460, y + 10)], COPPER, 8)
            p.diode(x + 340, y, 104, 60)
            p.rect(x + 40, y - 32, x + 190, y + 50, "#2b2b2b", INK, 2, 8)
            p.text(x + 115, y + 9, "sleeve", 24, "white", True, "mm")
        if k == 1:
            for a, b in ((222, 276), (404, 456)):
                p.rect(x + a, y - 10, x + b, y + 22, SOLDER, "#666", 2, 12)
        if k == 2:
            p.box(x + 175, y - 42, x + 480, y + 58, "sleeve", "#2b2b2b", "white", 27)
    for k, t in enumerate(
        (
            "Wide enough for the diode body.",
            "Leg and wire side by side.",
            "It covers diode and BOTH joints.",
        )
    ):
        p.text(40 + k * 580, y + 70, t, 24, GREY, narrow=True)
    # does / does not
    y = 755
    p.panel(
        40,
        y,
        890,
        y + 325,
        "What it does",
        [
            "Lets the +5 V rail feed the ESP32.",
            "Stops USB power from flowing back into\nthe rail, the servos and the UBEC.",
        ],
        "ok",
        29,
        52,
    )
    p.panel(
        910,
        y,
        1760,
        y + 325,
        "What it does NOT do",
        [
            "It does not protect the computer. With the battery\non, 5 V can still reach the USB port.",
            "It does not lower a wrong voltage. If the battery is\nconnected straight to the rail, it gets through.",
            "It does not fix swapped battery wires.",
        ],
        "bad",
        28,
        46,
    )
    p.panel(
        40,
        1105,
        890,
        1395,
        "Soldering at the ESP32",
        [
            "5V: corner pad by the USB plug, same side as GND.",
            "The next pad is GND. The two must not touch.",
            "Battery and USB unplugged while you solder.",
            "After: no steady beep between 5V and GND.",
        ],
        "note",
        28,
        52,
    )
    p.panel(
        910,
        1105,
        1760,
        1395,
        "Good to know",
        [
            "The legs are thick, about 1.3 mm. Solder the diode\nin line with the wire, not into the perfboard.",
            "Other Schottky diodes of 1 A or more also work:\n1N5817, 1N5818, 1N5819, SS14, SS34.",
        ],
        "plain",
        28,
        48,
    )
    p.usb_rule(1420)
    p.text(
        900,
        1540,
        "To use USB: switch off, unplug the battery, then plug in the USB cable.",
        28,
        INK,
        True,
        "mm",
    )
    p.footer(1595)
    p.save("07-diode.png")


def p03():
    p = Plate(
        2110,
        "3. Battery, switch and UBEC",
        "Check the battery plug with a multimeter BEFORE you connect anything.",
    )
    y = 200
    p.box(40, y - 50, 260, y + 150, "BATTERY\n2S, 7.4 V", "#dfeedd", size=27)
    p.box(420, y - 50, 560, y + 150, "PLUG", "#f7f7f7", size=27)
    p.wire([(260, y), (420, y)], V5, 11)
    p.wire([(260, y + 100), (420, y + 100)], GND, 11)
    p.wire([(560, y), (780, y)], V5, 11)
    p.wire([(1000, y), (1190, y)], V5, 11)
    p.wire([(560, y + 100), (1190, y + 100)], GND, 11)
    p.box(780, y - 42, 1000, y + 42, "SWITCH", "#e2e2e2", size=27)
    p.box(1190, y - 50, 1440, y + 150, "UBEC\nset to 5 V", "#dde7f5", size=28)
    p.wire([(1440, y), (1530, y)], V5, 11)
    p.wire([(1440, y + 100), (1530, y + 100)], GND, 11)
    p.text(1550, y, "+5 V, row 9", 25, V5, True, "lm", True)
    p.text(1550, y + 100, "ground, row 10", 25, GND, True, "lm", True)
    for a in (340, 670, 1095):
        p.text(a, y - 30, "+", 34, V5, True, "mm")
    for a in (340, 1095):
        p.text(a, y + 70, "−", 34, GND, True, "mm")
    p.text(850, y + 132, "minus goes straight through, not cut", 24, INK, True, "mm")
    p.text(890, y + 65, "in the + wire", 23, V5, True, "mm")
    p.text(1225, y + 172, "input", 23, GREY, True, "mm")
    p.text(1400, y + 172, "output", 23, GREY, True, "mm")
    p.text(
        900,
        408,
        "This is the finished circuit. Fit the switch later: see Order of work. On the robot we tested, the switch is in the minus wire. Both ways break the circuit.",
        22,
        GREY,
        False,
        "mm",
        True,
    )
    p.rect(40, 440, 1760, 530, PANEL_BAD, BAD, 4, 14)
    p.text(
        900,
        485,
        "Plug colours can be swapped: the red wire may be the MINUS. Trust the meter, not the colour.",
        30,
        BAD,
        True,
        "mm",
        True,
    )
    # step 1
    p.heading(40, 565, "Step 1. Find + and − on the plug cable", 32, OK)
    p.text(
        40,
        618,
        "Meter on DC volts. Black probe in COM, red probe in V. Plug the cable into the battery. Keep the two free wire ends\napart. Red probe on the red wire, black probe on the black wire.",
        25,
    )
    for x, v, ok, a, b, _c1, _c2, l1, l2 in (
        (
            40,
            "7 to 8.4 V",
            True,
            "No minus sign: colours are right",
            "red = +     black = −",
            V5,
            GND,
            "red  +",
            "black  −",
        ),
        (
            910,
            "−7 to −8.4 V",
            False,
            "Minus sign: colours are SWAPPED",
            "red = −     black = +",
            GND,
            V5,
            "black  +",
            "red  −",
        ),
    ):
        p.rect(x, 710, x + 850, 1060, PANEL_OK if ok else PANEL_BAD, OK if ok else BAD, 3, 14)
        p.rect(x + 25, 735, x + 385, 835, "#dfe8d8", INK, 5, 14)
        p.text(x + 205, 785, v, 38, OK if ok else BAD, True, "mm")
        p.text(x + 410, 768, a, 25, OK if ok else BAD, True, "lm", True)
        p.text(x + 410, 808, b, 26, INK, True, "lm")
        p.text(x + 25, 852, "Then solder like this:", 24, GREY, True)
        for k, (l, r, cl, cr) in enumerate(
            (
                (l1, "red UBEC input", V5 if ok else GND, V5),
                (l2, "black UBEC input", GND if ok else V5, GND),
            )
        ):
            yy = 920 + k * 80
            p.wire([(x + 40, yy), (x + 255, yy)], cl, 12)
            p.wire([(x + 255, yy), (x + 400, yy)], cr, 12)
            p.dot(x + 255, yy, 17)
            p.tag(x + 140, yy, l, cl, 25)
            p.text(x + 420, yy, r, 26, INK, True, "lm")
    p.text(
        900,
        1108,
        "Unplug the battery before you solder. One sleeve on each joint, put on before soldering.",
        27,
        BAD,
        True,
        "mm",
    )
    # step 2
    p.heading(40, 1150, "Step 2. Check the UBEC output, with nothing connected to it", 32, OK)
    p.text(40, 1203, "If the UBEC has a 5 V / 6 V selector, choose 5 V. Plug in the battery.", 25)
    p.rect(40, 1255, 400, 1355, "#dfe8d8", INK, 5, 14)
    p.text(220, 1305, "4.9 to 5.4 V", 40, OK, True, "mm")
    p.text(430, 1280, "Good. Red output wire is +, black (or brown) is −.", 27, OK, True, "lm")
    p.text(
        430,
        1328,
        "Any other number, or a minus sign: stop. Do not connect the robot.",
        27,
        BAD,
        True,
        "lm",
    )
    p.text(40, 1380, "Unplug the battery: the reading must fall to about 0 V.", 25)
    # rules
    p.panel(
        40,
        1430,
        1760,
        1585,
        "Never do this",
        [
            "Battery straight to the perfboard: the servos take 6 V at most, the battery gives up to 8.4 V.",
            "Let the two probes or the two wire ends touch: that is a short circuit.",
        ],
        "bad",
        26,
        40,
    )
    p.heading(40, 1610, "Order of work (battery unplugged for every joint)", 30, OK)
    for x, t, l in (
        (
            40,
            "Now",
            [
                "Check the plug. Unplug it.",
                "Solder plug to UBEC input,\nsleeves on.",
                "Measure the output. Unplug.",
            ],
        ),
        (
            620,
            "With picture 4",
            [
                "Solder the UBEC output to\nthe perfboard: red to row 9,\nblack to row 10.",
                "Then test the rails.",
            ],
        ),
        (
            1200,
            "After picture 6: the switch",
            [
                "Press it into the rear hole of the\ncover from outside, THEN solder.",
                "Cut the + wire (red UBEC input).\nOne end on each switch pin.",
                "Beep when on, no beep when off.",
            ],
        ),
    ):
        p.panel(x, 1662, x + 560, 1900, t, l, "note", 24, 33)
    p.usb_rule(1920)
    p.text(
        900,
        2030,
        "The USB cable does not charge the battery. Use a charger made for your 2S battery.",
        26,
        INK,
        True,
        "mm",
    )
    p.footer(2065)
    p.save("03-battery-switch-ubec.png")


if __name__ == "__main__":
    for n in sys.argv[1:] or ["01", "03", "04", "05", "06", "07"]:
        globals()["p" + n]()
