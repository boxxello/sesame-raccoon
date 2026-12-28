"""Prints the objects found in a photo and in the photo of the empty floor.

Usage: one_photo.py PHOTO EMPTY_FLOOR_PHOTO
"""

import cv2
import sys
from navigator import *
import floor_map

image = cv2.imread(sys.argv[1])
empty = cv2.imread(sys.argv[2])
floor_map.grab = lambda: empty
floor = floor_map.FloorMap()
for i in (image, empty):
    for k in floor.objects(floor.find_things(i))[1]:
        print([int(v) for v in k["box"]], k["area"], "rel", round(k["rel"], 3), k["floor"].round(2))
    print("-")
