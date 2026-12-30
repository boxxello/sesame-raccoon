#!/usr/bin/env python3
"""Makes the robot walk while the webcam watches it.

Usage: walk_tour.py "up forward:3 left:2 forward:3 down"
Moves: up, down, forward, backward, left, right; the number is the seconds. The first walk must be
forward or backward: only that shows that what it follows is the robot. It stops by itself when what
it follows does not move, when it loses sight of it, when it gets near the edge of the image or when
something big moves nearby. If this program or the Wi-Fi stops, the robot stops too,
within 0.7 s. Warn first: hands away.
"""

import os
import sys
import time

import cv2
import link
import numpy as np
from PIL import Image
from scipy import ndimage

LIVE = os.environ.get("LIVE", os.path.expanduser("~/.cache/sesame-navigation/video/live.jpg"))
STICKS = {"forward": "g 0 1", "backward": "g 0 -1", "left": "g -1 0", "right": "g 1 0"}
MAX_UNSEEN = 0.6  # seconds


def look():
    """The small grey image and up to 6 things that stand out from the floor.

    Each thing is (x, y, weight), with x and y from 0 to 1. The ones cut by the edge of the image
    are left out: the robot must be all inside, furniture often is not.
    """
    if not os.path.exists(LIVE) or abs(time.time() - os.stat(LIVE).st_mtime) > MAX_UNSEEN:
        return None, None
    a = np.asarray(Image.open(LIVE).convert("L").resize((320, 180)))
    floor = cv2.medianBlur(a, 41).astype(float)
    a = a.astype(float)
    mask = ndimage.binary_opening(np.abs(a - floor) > 7, np.ones((4, 4)))
    mask = ndimage.binary_dilation(mask, iterations=4)
    labels, n = ndimage.label(mask)
    cut = np.unique(np.r_[labels[0], labels[-1], labels[:, 0], labels[:, -1]])
    labels, n = ndimage.label(mask & ~np.isin(labels, cut))
    if not n:
        return a, None
    weights = ndimage.sum(np.abs(a - floor) * mask, labels, range(1, n + 1))
    centres = ndimage.center_of_mass(mask, labels, range(1, n + 1))
    return a, [
        (centres[i][1] / 320, centres[i][0] / 180, weights[i]) for i in np.argsort(-weights)[:6]
    ]


def find_robot(before):
    """Image, position and error. before: last position, None to take the most visible thing."""
    a, things = look()
    if a is None:
        return None, None, "webcam not running"
    if not things:
        return a, None, "robot not seen"
    if before is None:
        return a, things[0][:2], None
    distances = [(np.hypot(x - before[0], (y - before[1]) * 0.56), x, y) for x, y, _ in things]
    nearest = min(distances)
    return (a, nearest[1:], None) if nearest[0] < 0.12 else (a, None, "robot not seen")


def near_edge(p):
    return not (0.07 < p[0] < 0.93 and 0.08 < p[1] < 0.92)


def ready():
    """The position of the robot, seen twice and with nothing that moves; ends the program if not."""
    a0, p, error = find_robot(None)
    print("robot at", None if p is None else [round(float(v), 2) for v in p], error or "")
    if error:
        sys.exit(1)
    if len(sys.argv) < 2:
        sys.exit()
    time.sleep(1.2)
    a1, p, error = find_robot(p)
    if error:
        sys.exit(error + ": not starting")
    if near_edge(p):
        sys.exit("the robot is near the edge of the image: put it in the middle")
    moving = float((np.abs(a1 - a0) > 18).mean() * 100)
    print("movement before starting", round(moving, 2), "%")
    if moving > 0.6:
        sys.exit("something moves near the robot: not starting")
    return p


def walk(robot, message, seconds, p):
    """Repeats a stick message for some seconds, only while it sees the robot.

    A message that starts with "p" is a whole move: it is sent once and watched in the same way.
    Returns the last position and why it stopped before the time ("" if it did not).
    """
    before = look()[0]
    start = p
    t = seen = time.monotonic()
    reason = ""
    sent = False
    straight = message in (STICKS["forward"], STICKS["backward"])
    y, x = np.mgrid[0:180, 0:320]
    while time.monotonic() - t < seconds and not reason:
        a, now_at, error = find_robot(p)
        now = time.monotonic()
        if now_at is None:
            if now - seen > MAX_UNSEEN:
                reason = error
        else:
            p, seen = now_at, now
            if near_edge(p):
                reason = "near the edge of the image"
            elif message[0] == "g" and robot.heard - t > 1.2 and robot.news[:6] != "drive|":
                reason = "somebody else stopped the robot"
            elif straight and now - t > 2.5 and np.hypot(p[0] - start[0], p[1] - start[1]) < 0.01:
                reason = "what I follow does not move, it is not the robot"
            elif message[0] == "g" or not sent:
                robot.send(message)  # a stick is good for 0.7 s: without the next one it stops
                sent = True
        if a is not None and before is not None:
            changed = np.abs(a - before) > 18
            changed &= np.hypot(x / 320 - p[0], (y / 180 - p[1]) * 0.56) > 0.16
            if changed.mean() * 100 > 1.5:
                reason = "somebody is coming near"
        if not reason:
            robot.wait(0.1)
    if reason == "somebody is coming near" or (reason and message[0] == "p"):
        robot.stop()  # motors off at once
    elif message[0] == "g":
        robot.send("r")  # back to standing
    robot.wait(1.2)
    _, now_at, error = find_robot(p)
    p = now_at or p
    moved = [round(float(p[i] - start[i]), 3) for i in (0, 1)]
    if now_at is None or near_edge(p):
        reason = reason or error or "near the edge of the image"
    elif straight and not reason and np.hypot(*moved) < 0.01:
        reason = "what I follow does not move: it is not the robot, or the step is too short"
    return p, moved, reason


def main():
    moves = [c.partition(":") for c in " ".join(sys.argv[1:2]).split()]
    if not {name for name, _, _ in moves} <= {"up", "down", *STICKS}:
        sys.exit("the moves are up, down, " + ", ".join(STICKS))
    if next((name for name, _, _ in moves if name in STICKS), "forward") in ("left", "right"):
        sys.exit("the first walk must be forward or backward: it shows that I follow the robot")
    p = ready()
    reason = ""
    with link.Robot() as robot:
        robot.send("m 1")  # walking pace
        for name, _, seconds in moves:
            robot.check_stops()
            if name in ("up", "down"):
                robot.send("p " + name)
                robot.wait(0.3)
                print(name, "in", robot.time_to_end(), "s")
                continue
            p, moved, reason = walk(robot, STICKS[name], float(seconds or 2), p)
            print(
                name, seconds, "moved by", moved, "now at", [round(float(v), 2) for v in p], reason
            )
            if reason:
                break
    print(link.get("/api/status"))
    sys.exit(bool(reason))


if __name__ == "__main__":
    main()
