"""Prints where the robot is in a recorded clip (webcam.sh clip): from_video.py CLIP.mp4"""

import cv2
import sys
import floor_map
from floor_map import *

clip = cv2.VideoCapture(sys.argv[1])
frames = []
while True:
    ok, image = clip.read()
    if not ok:
        break
    frames.append(image)
fps = clip.get(5) or 10
print("frames", len(frames), "fps", fps)
if not frames:
    sys.exit("no pictures in " + sys.argv[1])
last = frames[-60::4][-12:]
floor_map.grab = lambda: last.pop()
floor = floor_map.FloorMap(len(last))
for k in range(0, len(frames), 4):
    mask = floor.find_things(frames[k])
    _, objects = floor.objects(mask)
    objects = [q for q in objects if q["box"][1] > 200 and q["area"] > 900]
    if objects:
        q = max(objects, key=lambda q: q["area"])
        x, y, w, h = q["box"]
        print((round(k / fps, 1), int(x), int(y), int(w), int(h), *q["floor"].round(2).tolist()))
