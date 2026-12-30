"""Real robot, no page. Without arguments it only plans a path and the robot stays still.

test_go.py X,Y [X,Y ...] WALKS the robot to those points (in tiles). It ends at the first point it
cannot reach; Ctrl+C is STOP.
"""

import os
import signal
import sys
import time

import cv2
import numpy as np
from floor_map import TILE, Halt
from navigator import MEMORY, Navigator

nav = Navigator()
for name in (signal.SIGINT, signal.SIGTERM, signal.SIGHUP):
    signal.signal(name, lambda *a: sys.exit("interrupted"))
try:
    if not any(nav.look() for _ in range(5)):
        sys.exit("I do not see the robot: put it in the middle of the picture")
    print("robot at", nav.pos, nav.box, "heading", nav.heading)
    if len(sys.argv) < 2:
        nav.goal = np.array([1.3, -1])
        nav.route = nav.find_path(nav.pos, nav.goal)
        print("test path", nav.route)
    stops = nav.body["stops"]
    for a in sys.argv[1:]:
        if nav.body["stops"] != stops:
            sys.exit("somebody else stopped the robot, its motors are off")
        t = time.time()
        ok = nav.go([float(v) * TILE for v in a.split(",")])
        print(a, ok, nav.msg, "%.1f s" % (time.time() - t), end=" ")
        print(
            "now at", None if nav.pos is None else (nav.pos / TILE).round(2), "facing", nav.facing()
        )
        for line in nav.log[::6]:
            print(" ", line)
        if not ok:
            break
    cv2.imwrite(os.path.join(os.path.dirname(MEMORY), "nav.jpg"), nav.draw())
except Halt as x:
    print(x)
finally:
    nav.close()
