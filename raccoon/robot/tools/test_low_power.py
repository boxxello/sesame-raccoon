#!/usr/bin/env python3
"""Low power: the robot falls asleep, still answers, and wakes up with the first command."""

import json
import sys
import time

import link

KEYS = ("mhz", "low_power", "motors_on")


def body():
    """The /body answer and how many ms it took."""
    t = time.time()
    j = json.loads(link.get("/body"))
    return j, round((time.time() - t) * 1000)


def ping(robot, n=6):
    times = []
    for _ in range(n):
        times.append(body()[1])
        robot.wait(0.25)
    return sorted(times)[n // 2], max(times)


def next_news(robot, longest=8):
    """Waits for the next line of the robot."""
    robot.news = ""
    end = time.monotonic() + longest
    while not robot.news:
        if time.monotonic() > end:
            sys.exit("the robot says nothing")
        robot.wait(0.05)
    return time.monotonic()


with link.Robot() as robot:
    now = body()[0]
    print("awake", {k: now[k] for k in KEYS}, "answer ms (median, max)", ping(robot))
    robot.send("z")
    robot.wait(3.2)
    now = body()[0]
    print("resting", {k: now[k] for k in KEYS}, "answer ms", ping(robot))
    if not now["low_power"]:
        sys.exit("it did not fall asleep")
    t = next_news(robot)
    print("news to the phone every", round(next_news(robot) - t, 1), "s:", robot.news)
    t = time.monotonic()
    robot.send("f happy")
    while body()[0]["mhz"] != 240:
        if time.monotonic() - t > 4:
            sys.exit("it did not wake up")
        robot.wait(0.03)
    print("awake after", round(time.monotonic() - t, 2), "s")
    robot.wait(1.5)
    now = body()[0]
    print({k: now[k] for k in ("mhz", "low_power", "wh_used")})
