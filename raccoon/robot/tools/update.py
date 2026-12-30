#!/usr/bin/env python3
"""Uploads sesame-s3zero without a cable: update.py [address] [now]

Without an address it uses SESAME_IP or sesame-robot.local. First it makes the robot sit down; with
"now" it does not move the motors.
Password: SESAME_OTA_PASSWORD in ../../.env; curl gets it from stdin, not from the command line.
"""

import json
import os
import subprocess
import sys
import time

import link

HERE = os.path.dirname(os.path.abspath(__file__))
FIRMWARE = os.path.join(HERE, "..", "sesame-s3zero", "build", "sesame-s3zero.ino.bin")
args = [a for a in sys.argv[1:] if a != "now"]
if args:
    link.IP = args[0]


def quoted(text):
    """A value for the settings that curl reads from stdin."""
    return '"' + text.replace("\\", "\\\\").replace('"', '\\"') + '"'


# before moving the robot: is there everything it takes?
password = link.settings().get("SESAME_OTA_PASSWORD", "")
if len(password) < 12:
    sys.exit("SESAME_OTA_PASSWORD in raccoon/.env must have 12 characters at least")
if not os.path.isfile(FIRMWARE):
    sys.exit("no program to send: compile it first, see raccoon/README.md")

try:
    if "now" not in sys.argv:
        link.get("/cmd?pose=down")
    # the robot refuses the file while the motors are on
    for _ in range(12):
        if json.loads(link.get("/body")).get("motors_on") is False:
            break
        time.sleep(0.5)
    else:
        sys.exit("the motors are still on: nothing was sent")
except OSError as e:
    sys.exit(f"nothing was sent, {link.IP}: {e}")

t = time.time()
r = subprocess.run(
    [
        "curl",
        "-q",
        "-sS",
        "-m",
        "90",
        "--digest",
        "-K",
        "-",
        "-F",
        f"file=@{FIRMWARE}",
        "-w",
        "\n%{http_code}",
        f"http://{link.IP}/update",
    ],
    input=f"user = {quoted('sesame:' + password)}\n",
    capture_output=True,
    text=True,
)
answer, _, code = r.stdout.rpartition("\n")
print((answer or r.stderr).strip(), f"({time.time() - t:.0f} s)")
if r.returncode or code != "200" or "updated, restarting" not in answer:
    sys.exit("NOT updated" + (": wrong password" if code == "401" else ""))
sent = time.monotonic()
time.sleep(3)
for _ in range(20):
    try:
        status = link.status()
        # the time since it was turned on tells the new program from the old one still running
        if status["uptime_s"] <= time.monotonic() - sent + 2 and status.get("networkIP"):
            print("back:", status["networkIP"])
            print("leave it on for a minute: only then it keeps the new program, see README.md")
            break
    except Exception:
        pass
    time.sleep(1)
else:
    sys.exit("it did not come back on the network")
