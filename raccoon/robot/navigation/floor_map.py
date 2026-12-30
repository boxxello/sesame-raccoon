"""From the webcam image to a plan of the floor: free floor, things on it, position of the robot.

Coordinates are in squares of 40 cm, x to the right and y towards the webcam (clockwise = positive,
seen from above). The tiles of the floor can have any size, told by SESAME_TILE_CM: they become
squares here, once, so that the size of the robot and all the distances stay right on every floor.
"""

import os

os.environ.setdefault("OPENBLAS_NUM_THREADS", "1")
import time

import cv2
import numpy as np
from floor import calibrate

LIVE = os.environ.get("LIVE", os.path.expanduser("~/.cache/sesame-navigation/video/live.jpg"))
SQUARE_CM = 40  # our unit of length
PX = 40  # pixels per square in the plan
RADIUS = 0.27  # of the robot with its legs, in squares


def tile_size(text):
    """Side of a tile in squares, from the centimetres written in SESAME_TILE_CM."""
    try:
        cm = float(text.replace(",", "."))
    except ValueError:
        cm = 0
    if not 10 <= cm <= 200:
        raise SystemExit("SESAME_TILE_CM is the side of a floor tile in cm, from 10 to 200")
    return cm / SQUARE_CM


TILE = tile_size(os.environ.get("SESAME_TILE_CM", "40"))
cv2.setNumThreads(1)


class Halt(Exception):
    """The robot must stop; the text says why."""


_last = b""  # the last webcam file read
age = 0.0  # seconds since it was written, when it was read


def grab():
    """The next webcam frame: always a new one, half a second old at most."""
    global _last, age
    end = time.monotonic() + 2
    while time.monotonic() < end:
        try:
            with open(LIVE, "rb") as f:
                written = time.time() - os.fstat(f.fileno()).st_mtime
                data = f.read() if abs(written) < 0.5 else _last
        except FileNotFoundError:
            break
        # a frozen webcam can keep writing the same picture: it does not count
        if data != _last:
            image = cv2.imdecode(np.frombuffer(data, np.uint8), cv2.IMREAD_COLOR)
            if image is not None:
                _last = data
                age = max(0.0, written)
                return image
        time.sleep(0.02)
    raise Halt("the webcam gives no pictures: ./webcam.sh start")


class FloorMap:
    """H turns image pixels into squares, M turns image pixels into pixels of the plan."""

    def __init__(self, n=12):
        frames = []
        for _ in range(n):
            frames.append(grab())
        H, _, crossings = calibrate([cv2.cvtColor(frame, cv2.COLOR_BGR2GRAY) for frame in frames])
        if H is None or crossings < 6:
            raise Halt("floor joints not found")
        h, w = frames[0].shape[:2]

        def project(H, points):
            return cv2.perspectiveTransform(np.array([points], np.float32), H)[0]

        a, b, c = project(H, [(w / 2, h * 0.7), (w / 2 + 20, h * 0.7), (w / 2, h * 0.7 + 20)])
        if np.linalg.det(np.array([b - a, c - a])) < 0:
            H = np.diag([-1.0, 1, 1]) @ H
            a, b, c = project(H, [(w / 2, h * 0.7), (w / 2 + 20, h * 0.7), (w / 2, h * 0.7 + 20)])
        # x of the plan = right side of the image
        turn = round(np.degrees(np.arctan2((b - a)[1], (b - a)[0])) / 90) * 90
        t = np.radians(-turn)
        H = np.array([[np.cos(t), -np.sin(t), 0], [np.sin(t), np.cos(t), 0], [0, 0, 1]]) @ H
        zero = np.round(project(H, [(w / 2, h / 2)])[0])
        H = np.array([[1, 0, -zero[0]], [0, 1, -zero[1]], [0, 0, 1.0]]) @ H
        H = np.diag([TILE, TILE, 1.0]) @ H  # from here on squares, no more tiles
        corners = project(H, [(0, h * 0.1), (w, h * 0.1), (w, h), (0, h)])
        self.origin = np.floor(np.maximum(corners.min(0), project(H, [(w / 2, h * 0.8)])[0] - 7))
        end = np.ceil(np.minimum(corners.max(0), project(H, [(w / 2, h * 0.8)])[0] + 7))
        self.H = H
        self.crossings = crossings
        self.plan_w, self.plan_h = ((end - self.origin) * PX).astype(int)
        self.M = (
            np.array([[PX, 0, -self.origin[0] * PX], [0, PX, -self.origin[1] * PX], [0, 0, 1.0]])
            @ H
        )
        self.w, self.h = w, h
        self.in_view = (
            cv2.warpPerspective(
                np.full((h, w), 255, np.uint8),
                self.M,
                (self.plan_w, self.plan_h),
                flags=cv2.INTER_NEAREST,
            )
            > 0
        )
        y, x = np.mgrid[0:h, 0:w]
        depth = self.H[2, 0] * x + self.H[2, 1] * y + self.H[2, 2]
        self.beyond_horizon = np.sign(depth) != np.sign(self.H[2] @ [w / 2, h * 0.7, 1])
        self.median = np.median(np.stack(frames), 0).astype(np.uint8)

    def to_floor(self, p):
        """Image pixels -> squares."""
        return cv2.perspectiveTransform(np.array([[p]], np.float32), self.H)[0, 0]

    def to_image(self, p):
        """Squares -> image pixels."""
        return cv2.perspectiveTransform(np.array([[p]], np.float32), np.linalg.inv(self.H))[0, 0]

    def find_things(self, image):
        """Mask, in the IMAGE, of everything that is not floor."""
        small = cv2.resize(image, (self.w // 4, self.h // 4), interpolation=cv2.INTER_AREA)
        lab = cv2.cvtColor(cv2.GaussianBlur(small, (0, 0), 0.9), cv2.COLOR_BGR2LAB).astype(
            np.float32
        )
        h, w = lab.shape[:2]
        # the colour of the floor changes slowly across the image: fit a smooth surface, then look
        # for what differs from it
        y, x = np.mgrid[0:h, 0:w]
        x = (x / w - 0.5).ravel()
        y = (y / h - 0.5).ravel()
        A = np.stack([np.ones_like(x), x, y, x * x, x * y, y * y], 1).astype(np.float32)
        colours = lab.reshape(-1, 3)
        sample = np.random.default_rng(0).choice(len(x), 4000)
        ok = np.ones(4000, bool)
        for _ in range(7):
            fit = np.linalg.lstsq(A[sample][ok], colours[sample][ok], rcond=None)[0]
            error = np.abs((colours[sample] - A[sample] @ fit) @ np.diag([1, 1.6, 1.6])).max(1)
            ok = error < max(7, np.median(error) * 2.2)
        difference = ((colours - A @ fit) * [1, 1.6, 1.6]).reshape(lab.shape)
        self.difference = np.abs(difference).max(2)
        mask = (self.difference > 15).astype(np.uint8)
        mask = cv2.morphologyEx(
            mask, cv2.MORPH_OPEN, cv2.getStructuringElement(cv2.MORPH_ELLIPSE, (3, 3))
        )
        mask = cv2.morphologyEx(
            mask, cv2.MORPH_CLOSE, cv2.getStructuringElement(cv2.MORPH_ELLIPSE, (7, 7))
        )
        return cv2.resize(mask, (self.w, self.h), interpolation=cv2.INTER_NEAREST)

    def objects(self, mask):
        """Separate pieces of the mask of the last image: box, area, contrast with the floor, point
        where they rest on the floor."""
        n, labels, stats, _ = cv2.connectedComponentsWithStats(mask)
        found = []
        for i in range(1, n):
            x, y, w, h, area = stats[i]
            if area < 250:
                continue
            foot = (x + w / 2, min(y + h * 0.72, self.h - 1))
            floor = self.to_floor(foot)
            q = [self.to_image(floor + d) for d in ((0, 0), (1, 0), (0, 1))]
            # rel = area in squares: the real robot is about 0.1-0.2
            tile_area = abs(np.linalg.det(np.array([q[1] - q[0], q[2] - q[0]])))
            found.append(
                dict(
                    i=i,
                    box=(x, y, w, h),
                    area=int(area),
                    floor=floor,
                    rel=float(area / max(1, tile_area)),
                    contrast=float(self.difference[labels[::4, ::4] == i].mean()),
                )
            )
        return labels, found
