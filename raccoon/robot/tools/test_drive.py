#!/usr/bin/env python3
"""Tries the joystick from the PC while the webcam watches.

Usage: test_drive.py "p up; m 1; g 0 1 3; p wag 6; p down 3"
The steps are the WebSocket messages of the phone. The last number of "g x y" and "p name" is the
seconds; "up" and "down" alone are fine too. It stops by itself like walk_tour.py, and like there
the first walk must be "g 0 1" or "g 0 -1".
"""

import math
import sys

import link
import walk_tour

WALKS = ("race", "square", "spin", "forward", "backward", "left", "right")  # they go somewhere


def read_steps(text):
    """List of (message, seconds). Ends the program if a step is wrong, before anything moves."""
    steps = []
    for step in text.split(";"):
        words = step.split()
        if not words:
            continue
        if words[0] in ("up", "down"):
            words.insert(0, "p")
        kind = words[0]
        # without this "stand" would be a STOP: the robot looks only at the first letter
        if kind not in list("gpfmltikrs") or (kind == "p" and len(words) < 2):
            sys.exit(f"wrong step: {step.strip()!r}")
        seconds = 0.0
        if kind == "g" or (kind == "p" and len(words) > 2):
            try:
                seconds = float(words.pop())
                good = 0 < seconds < 60 and len(words) == (3 if kind == "g" else 2)
                good = good and all(math.isfinite(float(v)) for v in words[1:] if kind == "g")
            except ValueError:
                good = False
            if not good:
                sys.exit(f"wrong step: {step.strip()!r}, write it like: g 0 1 3 or p wag 6")
        steps.append((" ".join(words), seconds))
    walks = [m for m, seconds in steps if m[0] == "g" or (m[2:] in WALKS and seconds)]
    if walks and walks[0] not in (walk_tour.STICKS["forward"], walk_tour.STICKS["backward"]):
        sys.exit("the first walk must be g 0 1 or g 0 -1: it shows that I follow the robot")
    return steps


def main():
    steps = read_steps(" ".join(sys.argv[1:]))
    s0 = link.status()
    print("up for", s0["uptime_s"], "s memory", s0["free_memory"])
    p = walk_tour.ready()
    reason = ""
    with link.Robot() as robot:
        for message, seconds in steps:
            kind, _, name = message.partition(" ")
            if kind in "gp":
                robot.check_stops()
            if kind == "g" or (name in WALKS and seconds):
                p, moved, reason = walk_tour.walk(robot, message, seconds, p)
                print(
                    message, seconds, "moved by", moved, "now at", [round(float(v), 2) for v in p]
                )
                print("  robot says", robot.news, reason)
                if reason:
                    break
            else:
                robot.send(message)
                robot.wait(0.3)
                if message in ("p up", "p down"):
                    robot.time_to_end()
                robot.wait(seconds)
                if kind == "s":
                    robot.count_stops()  # this one is ours
                print(message, seconds, "robot says", robot.news)
        if link.command():
            robot.stop()  # the last move was still running
    s1 = link.status()
    print("restarted!" if s1["uptime_s"] < s0["uptime_s"] else "no restart", end=" ")
    print("memory", s1["free_memory"], "command", repr(s1["currentCommand"]))
    sys.exit(bool(reason))


if __name__ == "__main__":
    main()
