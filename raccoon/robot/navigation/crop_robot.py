"""Cuts the robot out of a photo and writes robot.png, used by simulated_robot.py.

Usage: crop_robot.py PHOTO EMPTY_FLOOR_PHOTO
"""

import cv2
import sys
import numpy as np
from navigator import *
import floor_map

image = cv2.imread(sys.argv[1])
empty = cv2.imread(sys.argv[2])
floor_map.grab = lambda: empty
floor = floor_map.FloorMap()
mask = floor.find_things(image)
labels, objects = floor.objects(mask)
robots = [k for k in objects if 0.05 < k["rel"] < 0.4]
if len(robots) != 1:
    sys.exit(f"{len(robots)} things as big as the robot in the photo: it must be the only one")
robot = robots[0]
x, y, w, h = [int(v) for v in robot["box"]]
alpha = cv2.GaussianBlur(((labels == robot["i"]) * 255).astype(np.uint8), (5, 5), 0)
cv2.imwrite("robot.png", np.dstack([image, alpha])[y : y + h, x : x + w])
p = robot["floor"]
half_square = np.linalg.norm(floor.to_image(p + [0.5, 0]) - floor.to_image(p)).round(1)
print("half a square of 40 cm there = px", half_square, end=" ")
print("robot colour", image[labels == robot["i"]].mean(0).round(), end=" ")
print("floor", image[330:420, 850:900].mean((0, 1)).round())
