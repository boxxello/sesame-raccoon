#!/usr/bin/env python3
"""Moves the motors one at a time over USB and leaves them in the middle.

Only before you solder the diode: it needs the USB cable and the battery together, see
../test-sketches/README.md. Afterwards try the motors from the phone page, with the battery alone.

The board runs the real program (sesame-s3zero). If a command is not confirmed, or on Ctrl+C, all the
motors are turned off where they are: nothing moves any more.

Usage: turn_motors.py [minutes] [names...]   e.g. turn_motors.py 5   |   turn_motors.py 2 L1 R3
"""

import os
import select
import signal
import sys
import termios
import time

import usb

NAMES = ["R1", "R2", "L1", "L2", "R4", "R3", "L3", "L4"]
COLUMNS = ["L1", "L2", "R1", "R2", "R4", "R3", "L3", "L4"]  # the order on the board
minutes = float(sys.argv[1]) if len(sys.argv) > 1 else 5
chosen = sys.argv[2:] or COLUMNS
if not set(chosen) <= set(NAMES):
    sys.exit("the motors are " + " ".join(COLUMNS))
fd = usb.open_port()


def turn(motor, angle, seconds=0.6):
    """Turns a motor. Ends the program if the board does not say it did exactly this."""
    index = NAMES.index(motor)
    os.write(fd, f"{index} {angle}\n".encode())
    end = time.monotonic() + seconds
    out = b""
    while time.monotonic() < end:
        if select.select([fd], [], [], 0.05)[0]:
            out += os.read(fd, 1024)
    lines = [line.strip() for line in out.decode(errors="replace").split("\n")]
    if f"Servo {index} set to {angle}" not in lines:
        sys.exit(f"{motor} {angle}: not confirmed, received {out!r}")


def rounds():
    """Turns the chosen motors until the time is up. Ends the program if a move is not confirmed."""
    end = time.monotonic() + minutes * 60
    n = 0
    while time.monotonic() < end:
        for motor in chosen:
            for angle in (60, 120, 60, 120):
                turn(motor, angle)
            turn(motor, 90, 0.9)
        n += 1
        print(f"round {n} done, motors in the middle", flush=True)
        time.sleep(3)


for name in (signal.SIGINT, signal.SIGTERM, signal.SIGHUP):
    signal.signal(name, lambda *a: sys.exit("interrupted"))
try:
    rounds()
except BaseException:
    for name in (signal.SIGINT, signal.SIGTERM, signal.SIGHUP):
        signal.signal(name, signal.SIG_IGN)  # a second Ctrl+C must not cut the STOP
    try:
        os.write(fd, b"\nstop\n")  # the first new line ends a command cut halfway
        termios.tcdrain(fd)
        print("STOP sent, motors off: the last one may not be in the middle", flush=True)
    except OSError:
        print("STOP NOT SENT: turn the robot off by hand", flush=True)
    raise
