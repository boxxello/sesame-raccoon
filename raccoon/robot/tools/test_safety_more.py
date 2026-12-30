#!/usr/bin/env python3
"""More safety checks, starting from sitting.

1. One forward command and then silence: the robot must not walk.
2. STOP halfway through the bow: it must stop.
3. Wrong commands must be refused, and so must the wire test and the Wi-Fi waves while it stands.
"""

import json
import sys
import urllib.error
import urllib.request

import link


def read(path):
    return json.loads(link.get(path))


def http(path):
    """The HTTP code of the answer."""
    try:
        return urllib.request.urlopen(f"http://{link.IP}{path}", timeout=6).status
    except urllib.error.HTTPError as e:
        return e.code


def must_be(what, name):
    if what != name:
        sys.exit(f"it is doing {what!r}, not {name!r}: nothing to check")


with link.Robot() as robot:
    robot.send("p down")
    robot.wait(2.6)
    print("sitting, motors on:", read("/body")["motors_on"])
    robot.send("g 0 1")
    robot.wait(0.1)
    must_be(link.command(), "drive")
    print("phone silent from sitting: stopped after", robot.time_to_end(6), "s")
    robot.wait(0.6)
    robot.send("p up")
    robot.wait(2.2)
    robot.send("p bow")
    robot.wait(2.2)
    must_be(link.command(), "bow")
    robot.send("s")
    print("STOP halfway through the bow:", robot.time_to_end(), "s")
    # after STOP the motors are off: up again, the next two checks need a standing robot
    robot.send("p up")
    robot.wait(2.2)
    codes = [http(path) for path in ("/cmd?pose=madeup", "/i2c", "/waves?on=1")]
    print("made-up command:", codes[0], end=" | ")
    print("wire test while standing:", codes[1], end=" | ")
    print("waves while standing:", codes[2], end=" | ")
    before = read("/getSettings")["motorCurrentDelay"]
    try:
        http("/setSettings?motorCurrentDelay=-1")
        delay = read("/getSettings")["motorCurrentDelay"]
        print("absurd delay:", delay)
    finally:
        http(f"/setSettings?motorCurrentDelay={before}")
    if any(code < 400 for code in codes) or delay < 0:
        sys.exit("something wrong was accepted")
