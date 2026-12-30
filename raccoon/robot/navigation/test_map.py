"""Looks at the floor with the webcam and draws what it takes for objects.

The picture is ~/.cache/sesame-navigation/objects.jpg
"""

import os
import time

import cv2
import numpy as np
from floor_map import FloorMap

t = time.time()
floor = FloorMap()
print(
    "crossings",
    floor.crossings,
    "plan",
    floor.plan_w,
    floor.plan_h,
    "origin",
    floor.origin,
    end=" ",
)
print("%.1f s" % (time.time() - t))
t = time.time()
mask = floor.find_things(floor.median)
labels, objects = floor.objects(mask)
print("search %.2f s" % (time.time() - t))
image = cv2.convertScaleAbs(floor.median, alpha=1.5)
image[mask > 0] = (image[mask > 0] * 0.5 + np.array([0, 0, 130])).astype(np.uint8)
for k in objects:
    x, y, w, h = k["box"]
    print(k["box"], k["area"], "on the floor at", k["floor"].round(2))
    cv2.rectangle(image, (x, y), (x + w, y + h), (0, 255, 255), 2)
cv2.imwrite(os.path.expanduser("~/.cache/sesame-navigation/") + "objects.jpg", image)
