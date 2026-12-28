"""The USB cable: finds the board and opens its port without restarting it."""

import glob
import os
import subprocess
import sys
import termios


def find_port():
    """SESAME_TTY, otherwise the only Espressif board that is connected."""
    port = os.environ.get("SESAME_TTY")
    if port:
        return port
    ports = glob.glob("/dev/serial/by-id/*Espressif*")
    if len(ports) != 1:
        found = "board not connected" if not ports else "more than one board connected"
        sys.exit(found + ": connect one, or write its port in SESAME_TTY (example: /dev/ttyACM0)")
    return ports[0]


def open_port():
    port = find_port()
    if not os.access(port, os.R_OK | os.W_OK):
        allow = ["setfacl", "-m", f"u:{os.getuid()}:rw", os.path.realpath(port)]
        try:  # works only where sudo does not ask for the password
            subprocess.run(["sudo", "-n", *allow], check=True, capture_output=True)
        except (OSError, subprocess.CalledProcessError):
            how = "run  sudo usermod -aG dialout $USER  then log out and in again"
            sys.exit(f"no permission for {port}: {how}")
    fd = os.open(port, os.O_RDWR | os.O_NOCTTY | os.O_NONBLOCK)
    a = termios.tcgetattr(fd)
    a[0] = a[1] = a[3] = 0
    a[2] = termios.CS8 | termios.CREAD | termios.CLOCAL
    a[4] = a[5] = termios.B115200
    termios.tcsetattr(fd, termios.TCSANOW, a)
    termios.tcflush(fd, termios.TCIFLUSH)  # old answers do not count
    return fd
