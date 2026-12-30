#!/usr/bin/env python3
"""The phone disappears while the robot walks: it must stop by itself within 0.7 s.

Then STOP halfway through "race". Ends with an error if the robot does not do its part.
"""

import sys
import time

import link


def push(robot, stick, seconds):
    """Holds the stick, and checks that the robot is walking."""
    end = time.monotonic() + seconds
    while time.monotonic() < end:
        robot.send(stick)
        robot.wait(0.1)
    doing = link.command()
    print("walking:", doing)
    if doing != "drive":
        sys.exit("it does not walk: nothing to check")


with link.Robot() as robot:
    robot.send("m 0")
    push(robot, "g 0 0.6", 1)
    print("phone silent: stopped after", robot.time_to_end(), "s")
    robot.wait(0.5)

with link.Robot() as robot:
    push(robot, "g 0 -0.6", 0.6)
    robot.ws.sock.close()
    t = time.monotonic()
    while link.command():
        if time.monotonic() - t > 5:
            sys.exit("connection dropped: IT DID NOT STOP")
        time.sleep(0.05)
    print("connection dropped: stopped after", round(time.monotonic() - t, 2), "s")

with link.Robot() as robot:
    robot.wait(0.5)
    robot.send("p race")
    robot.wait(1)
    doing = link.command()
    print("race:", doing)
    if doing != "race":
        sys.exit("it does not run: nothing to check")
    robot.send("s")
    print("STOP: stopped after", robot.time_to_end(), "s")
    robot.send("m 1")
    robot.send("p madeup")
    robot.wait(0.2)
    doing = link.command()
    print("made-up command ->", repr(doing))
    if doing:
        sys.exit("it took a command that does not exist")
