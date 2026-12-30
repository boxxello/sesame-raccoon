"""Finds the tiles with the webcam and draws the grid: ~/.cache/sesame-navigation/grid.jpg"""

import os
import time

import cv2
import numpy as np
from floor import calibrate
from floor_map import grab

frames = []
for _ in range(12):
    frames.append(grab())
t = time.time()
H, joints, n = calibrate([cv2.cvtColor(frame, cv2.COLOR_BGR2GRAY) for frame in frames])
print(
    "joints",
    len(joints),
    [round(k["angle"]) for k in joints],
    "crossings used",
    n,
    "time %.1f" % (time.time() - t),
)
image = np.median(np.stack(frames), 0).astype(np.uint8)
image = cv2.convertScaleAbs(image, alpha=1.6)
if H is not None:
    V = np.linalg.inv(H)

    def to_image(points):
        return cv2.perspectiveTransform(np.array([points], np.float32), V)[0]

    corners = cv2.perspectiveTransform(
        np.array([[[0, 60], [1279, 60], [1279, 719], [0, 719]]], np.float32), H
    )[0]
    a = np.floor(corners.min(0)).astype(int)
    b = np.ceil(corners.max(0)).astype(int)
    print("area in tiles", a, b)
    for i in range(max(a[0], -15), min(b[0], 15) + 1):
        q = to_image([[i, y] for y in np.linspace(max(a[1], -15), min(b[1], 15), 60)])
        cv2.polylines(image, [np.clip(q, -4000, 4000).astype(int)], False, (0, 220, 0), 1)
    for i in range(max(a[1], -15), min(b[1], 15) + 1):
        q = to_image([[x, i] for x in np.linspace(max(a[0], -15), min(b[0], 15), 60)])
        cv2.polylines(image, [np.clip(q, -4000, 4000).astype(int)], False, (255, 120, 0), 1)
cv2.imwrite(os.path.expanduser("~/.cache/sesame-navigation/") + "grid.jpg", image)
