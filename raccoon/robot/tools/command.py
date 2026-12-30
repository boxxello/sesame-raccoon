#!/usr/bin/env python3
"""Sends commands to the test-board sketch over USB and prints the answers.

The board does not restart. Port: the only Espressif board connected, or SESAME_TTY.

Usage: command.py i2c | command.py test,0 | command.py rest stop
"""

import os
import select
import sys
import termios
import time

import usb

fd = usb.open_port()


def read(longest, quiet):
    """Reads until nothing comes for `quiet` seconds, for `longest` seconds at most."""
    end = time.time() + longest
    last = time.time()
    out = b""
    while time.time() < end and time.time() - last < quiet:
        if select.select([fd], [], [], 0.05)[0]:
            out += os.read(fd, 1024)
            last = time.time()
    return out.decode(errors="replace").strip()


read(0.3, 0.3)
failed = 0
for c in sys.argv[1:] or ["?"]:
    os.write(fd, (c + "\n").encode())
    r = read(9, 1.2)
    failed |= not r
    print(f"> {c}\n{r or '(no answer)'}", flush=True)
termios.tcflush(fd, termios.TCIOFLUSH)
os._exit(failed)
