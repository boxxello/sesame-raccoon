"""Shared look for every plate: canvas, fonts, colours, wires, ESP32-S3-Zero and perfboard helpers.

Coordinates are plain pixels on a page 1800 px wide. Everything is drawn at 2x and scaled down, so lines are smooth.
save() stops with an error when a text leaves the page, is smaller than 22 px or sits on another text.
"""

import os

from PIL import Image, ImageDraw, ImageFont

OUT = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
W, K, MIN_TEXT = 1800, 2, 22

# wires
V5, GND, SIG, SCL, SDA = "#d02020", "#151515", "#e07a10", "#e3b505", "#2f74e0"
V3 = "#8a3fb0"  # 3.3 V has its own colour, so nobody mixes it up with +5 V
# everything else
INK, GREY, LINE, PALE = "#1a1a1a", "#5c5c5c", "#b9b9b9", "#f4f4f4"
OK, BAD, PANEL_BAD, PANEL_OK, PANEL_NOTE = "#1b7a35", "#b81414", "#fdecec", "#eaf6ec", "#fff6dc"
CHIP, PCB, COPPER, SOLDER, BRASS, DARK = (
    "#2356a5",
    "#dcebd2",
    "#b9843a",
    "#aeb4ba",
    "#d9b13b",
    "#23324d",
)

_DIR = "/usr/share/fonts/truetype/dejavu/"
_cache = {}


def font(size, bold=False, narrow=False):
    key = (size, bold, narrow)
    if key not in _cache:
        name = "DejaVuSans" + ("Condensed" if narrow else "") + ("-Bold" if bold else "") + ".ttf"
        _cache[key] = ImageFont.truetype(_DIR + name, size * K)
    return _cache[key]


class Plate:
    def __init__(self, height, title, subtitle=""):
        self.h = height
        self.im = Image.new("RGB", (W * K, height * K), "white")
        self.d = ImageDraw.Draw(self.im)
        self.texts = []
        self.text(40, 24, title, 46, bold=True)
        if subtitle:
            self.text(40, 88, subtitle, 27, color=GREY)

    # ---- basics
    def text(
        self, x, y, s, size=26, color=INK, bold=False, anchor="la", narrow=False, gap=8, halo=None
    ):
        """anchor: PIL anchor of the whole block, first letter l/m/r, second a (top) / m (middle) / d (bottom)."""
        assert size >= MIN_TEXT, (s, size)
        f = font(size, bold, narrow)
        kw = dict(
            font=f, spacing=gap * K, align={"l": "left", "m": "center", "r": "right"}[anchor[0]]
        )
        if "\n" not in s and anchor[1] == "a":
            anchor = anchor[0] + "a"
        xy = (x * K, y * K)
        b = self.d.multiline_textbbox(xy, s, anchor=anchor, **kw)
        self.texts.append((tuple(v / K for v in b), s))
        self.d.multiline_text(
            xy,
            s,
            fill=color,
            anchor=anchor,
            stroke_width=4 * K if halo else 0,
            stroke_fill=halo,
            **kw,
        )
        return tuple(v / K for v in b)

    def rect(self, x0, y0, x1, y1, fill=None, edge=None, lw=3, r=12):
        self.d.rounded_rectangle(
            [x0 * K, y0 * K, x1 * K, y1 * K], r * K, fill=fill, outline=edge, width=int(lw * K)
        )

    def box(
        self,
        x0,
        y0,
        x1,
        y1,
        s,
        fill=PALE,
        color=INK,
        size=26,
        edge=INK,
        bold=True,
        r=12,
        lw=3,
        narrow=False,
    ):
        self.rect(x0, y0, x1, y1, fill, edge, lw, r)
        if s:
            self.text((x0 + x1) / 2, (y0 + y1) / 2, s, size, color, bold, "mm", narrow)

    def tag(self, x, y, s, color, size=24, anchor="mm", ink="white", pad=(12, 7), narrow=False):
        """Coloured label with text, used to name wires. Returns its box."""
        f = font(size, True, narrow)
        b = self.d.textbbox((x * K, y * K), s, font=f, anchor=anchor)
        x0, x1 = b[0] / K - pad[0], b[2] / K + pad[0]
        half = size * 0.62 + pad[1]
        self.rect(x0, y - half, x1, y + half, color, None, 0, 8)
        self.text(x, y, s, size, ink, True, anchor, narrow)
        return x0, y - half, x1, y + half

    def wire(self, pts, color, w=9):
        p = [(x * K, y * K) for x, y in pts]
        self.d.line(p, fill=color, width=int(w * K), joint="curve")
        r = w * K / 2
        for x, y in p:
            self.d.ellipse([x - r, y - r, x + r, y + r], fill=color)

    def dashed(self, p, q, color, w=4, dash=16):
        (x0, y0), (x1, y1) = p, q
        n = max(1, int(((x1 - x0) ** 2 + (y1 - y0) ** 2) ** 0.5 / dash))
        for i in range(0, n + 1, 2):
            a, b = i / n, min(1, (i + 1) / n)
            self.d.line(
                [
                    (x0 + (x1 - x0) * a) * K,
                    (y0 + (y1 - y0) * a) * K,
                    (x0 + (x1 - x0) * b) * K,
                    (y0 + (y1 - y0) * b) * K,
                ],
                fill=color,
                width=w * K,
            )

    def dot(self, x, y, r=11, fill=SOLDER, edge="#555", lw=2):
        self.d.ellipse(
            [(x - r) * K, (y - r) * K, (x + r) * K, (y + r) * K],
            fill=fill,
            outline=edge,
            width=int(lw * K),
        )

    def arrow(self, p, q, color=INK, w=5, head=18):
        (x0, y0), (x1, y1) = p, q
        n = ((x1 - x0) ** 2 + (y1 - y0) ** 2) ** 0.5
        ux, uy = (x1 - x0) / n, (y1 - y0) / n
        bx, by = x1 - ux * head, y1 - uy * head
        self.d.line([x0 * K, y0 * K, bx * K, by * K], fill=color, width=w * K)
        self.d.polygon(
            [
                (x1 * K, y1 * K),
                ((bx - uy * head * 0.6) * K, (by + ux * head * 0.6) * K),
                ((bx + uy * head * 0.6) * K, (by - ux * head * 0.6) * K),
            ],
            fill=color,
        )

    def cross(self, x, y, r=16, color=BAD, w=7):
        for s in (1, -1):
            self.d.line(
                [(x - r) * K, (y - s * r) * K, (x + r) * K, (y + s * r) * K],
                fill=color,
                width=w * K,
            )

    def heading(self, x, y, s, size=32, color=INK):
        self.text(x, y, s, size, color, True)

    def panel(self, x0, y0, x1, y1, title, lines, kind="note", size=26, step=None):
        """Box with a bold title and one line of text per entry."""
        fill, edge = dict(
            note=(PANEL_NOTE, "#b98900"),
            bad=(PANEL_BAD, BAD),
            ok=(PANEL_OK, OK),
            plain=(PALE, "#888"),
        )[kind]
        self.rect(x0, y0, x1, y1, fill, edge, 3, 14)
        y = y0 + 18
        if title:
            self.text(x0 + 24, y, title, size + 3, edge if kind in ("bad", "ok") else INK, True)
            y += (size + 3) * 1.55
        for t in lines:
            b = self.text(x0 + 24, y, t, size)
            assert b[2] <= x1 - 10, ("text wider than its panel", t, b[2], x1)
            y += (step or size * 1.5) * (1 + t.count("\n"))
        assert b[3] <= y1 - 10, ("text taller than its panel", title, b[3], y1)

    # ---- parts
    def diode(self, cx, cy, w=130, h=54, stripe="right"):
        """1N5822 lying flat. stripe: side of the light band."""
        self.d.line(
            [(cx - w * 0.85) * K, cy * K, (cx + w * 0.85) * K, cy * K], fill="#9a9a9a", width=8 * K
        )
        self.rect(cx - w / 2, cy - h / 2, cx + w / 2, cy + h / 2, "#151515", INK, 2, 8)
        s = 1 if stripe == "right" else -1
        a, b = sorted((cx + s * w * 0.22, cx + s * w * 0.36))
        self.d.rectangle([a * K, (cy - h / 2) * K, b * K, (cy + h / 2) * K], fill="#ededed")

    LEFT = ["5V", "GND", "3V3", "1", "2", "3", "4", "5", "6"]
    RIGHT = ["TX", "RX", "13", "12", "11", "10", "9", "8", "7"]

    def esp32(self, x, y, w=260, pitch=50, used=None, size=25, note="ESP32-\nS3-Zero"):
        """ESP32-S3-Zero, component side up, USB at the top. used = {pin name: colour}. Returns {pin name: (x, y)}."""
        used = used or {}
        h = pitch * 9 + 40
        self.rect(x, y, x + w, y + h, CHIP, "#0e2c5c", 3, 14)
        self.box(x + w * 0.3, y - 26, x + w * 0.7, y + 32, "USB-C", "#c9c9c9", size=22, r=6, lw=2)
        if note:
            self.text(x + w / 2, y + 50 + pitch * 4, note, 23, "white", True, "mm", True)
        pins = {}
        for side, names in ((0, self.LEFT), (1, self.RIGHT)):
            for i, n in enumerate(names):
                px, py = x + side * w, y + 50 + i * pitch
                pins[n] = (px, py)
                self.dot(px, py, 13, used.get(n, "#f2c94c"), "white" if n in used else "#333", 2.5)
                self.text(
                    px + (22 if side == 0 else -22),
                    py,
                    n,
                    size,
                    "white",
                    True,
                    "lm" if side == 0 else "rm",
                )
        return pins

    def perfboard(
        self,
        x,
        y,
        pitch,
        side,
        cols="ABCDEFGHIJKLMNOPQRSTUVWX",
        rows=range(1, 11),
        label=22,
        letters="top",
        margin=0.75,
    ):
        """Bare board with row 10 at the bottom. side = 'solder' (A on the left) or 'header' (A on the right).
        x, y = centre of the top left hole. Returns hole(name) -> (x, y), for example hole('B8')."""
        assert side in ("solder", "header")
        order = list(cols) if side == "solder" else list(cols)[::-1]
        rows = list(rows)
        m = pitch * margin
        x1, y1 = x + (len(order) - 1) * pitch, y + (len(rows) - 1) * pitch
        self.rect(x - m, y - m, x1 + m, y1 + m, PCB, "#4b7a3a", 3, 8)

        def hole(name):
            return x + order.index(name[0]) * pitch, y + rows.index(int(name[1:])) * pitch

        for c in order:
            for r in rows:
                a, b = hole(f"{c}{r}")
                self.dot(a, b, pitch * 0.24, "white", COPPER, max(2, pitch * 0.07))
        ly = y - m - 20 if letters == "top" else y1 + m + 20
        for c in order:
            self.text(hole(f"{c}{rows[0]}")[0], ly, c, label, GREY, True, "mm")
        for r in rows:
            self.text(x - m - 12, hole(f"{order[0]}{r}")[1], str(r), label, GREY, True, "rm")
        return hole

    # ---- end of page
    def usb_rule(self, y):
        self.rect(40, y, W - 40, y + 84, PANEL_BAD, BAD, 4, 14)
        self.text(
            W / 2,
            y + 42,
            "Never connect USB while the battery is on, not even with the diode fitted.",
            33,
            BAD,
            True,
            "mm",
        )

    def footer(self, y):
        self.text(
            40,
            y,
            "Unofficial build notes. Based on the open-source Sesame robot: github.com/dorianborian/sesame-robot (Apache-2.0).",
            22,
            GREY,
        )

    def save(self, name):
        bad = [
            s for b, s in self.texts if b[0] < 8 or b[1] < 8 or b[2] > W - 8 or b[3] > self.h - 8
        ]
        assert not bad, ("text off the page", bad)
        for i, (a, s) in enumerate(self.texts):
            for b, t in self.texts[:i]:
                if a[0] < b[2] and b[0] < a[2] and a[1] < b[3] and b[1] < a[3]:
                    raise AssertionError(("texts on top of each other", s, t))
        p = os.path.join(OUT, name)
        self.im.resize((W, self.h), Image.LANCZOS).save(p, optimize=True)
        print(name, (W, self.h))
