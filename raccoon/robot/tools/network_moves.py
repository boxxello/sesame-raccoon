#!/usr/bin/env python3
"""Moves the robot slowly over Wi-Fi: network_moves.py up | down | dance | stop | status

Address in SESAME_IP, otherwise sesame-robot.local. Warn first: hands away.
"""

import sys
import time

import link

command = sys.argv[1] if len(sys.argv) > 1 else "status"
if command not in ("up", "down", "dance", "stop", "status"):
    sys.exit("network_moves.py up | down | dance | stop | status")
if command == "stop" and not link.stop():
    sys.exit(1)
try:
    if command == "dance":
        # The dance is in the robot (sesame-s3zero/dance.h), about 25 s.
        print('It repeats the dance for 2 minutes, also if this PC is turned off: "stop" ends it')
        link.get("/cmd?pose=dance")
    elif command in ("up", "down"):
        # The robot makes the ramp, from wherever its legs are.
        link.get("/cmd?pose=" + command)
        end = time.monotonic() + 6
        while link.command() and time.monotonic() < end:
            time.sleep(0.1)
    print(link.get("/api/status"))
except OSError as e:
    sys.exit(f"{link.IP}: {e}")
