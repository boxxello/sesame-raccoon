#!/usr/bin/env python3
"""Writes the home Wi-Fi and the update password to the board, over the USB cable. Needed only once.

Wi-Fi: from the NetworkManager profile of this PC named by the first argument, or by
SESAME_WIFI_PROFILE in ../../.env. An open network (no password) is fine.
Update password: SESAME_OTA_PASSWORD in ../../.env, 12 characters at least.
The board is the only Espressif one connected, or the port in SESAME_TTY. The secret values are
never printed, not even if the board repeats them.
"""

import os
import select
import subprocess
import sys
import time

import link
import usb

ANSWERS = ("home saved", "home NOT saved", "invalid @home line", "busy: send stop first")
env = link.settings()
PROFILE = sys.argv[1] if len(sys.argv) > 1 else env.get("SESAME_WIFI_PROFILE")
if not PROFILE:
    sys.exit("which Wi-Fi? Write SESAME_WIFI_PROFILE in raccoon/.env, or setup_wifi.py PROFILE")


def nm(field):
    r = subprocess.run(
        ["nmcli", "-s", "-g", field, "con", "show", PROFILE],
        capture_output=True,
        text=True,
        check=True,
    )
    return r.stdout.rstrip("\n").replace("\\:", ":").replace("\\\\", "\\")


network = nm("802-11-wireless.ssid")
key = nm("802-11-wireless-security.psk")
ota = env.get("SESAME_OTA_PASSWORD", "")
if not network:
    sys.exit("this NetworkManager profile is not a Wi-Fi")
if not key and nm("802-11-wireless-security.key-mgmt"):
    sys.exit("NetworkManager does not give the password of this Wi-Fi")
if key and len(key) < 8:
    sys.exit("the Wi-Fi password is too short")
if len(ota) < 12:
    sys.exit("SESAME_OTA_PASSWORD must have 12 characters at least")
if any(c in network + key + ota for c in "\t\r\n\0"):
    sys.exit("the network name and the passwords cannot have tabs or new lines")

fd = usb.open_port()
line = f"@home\t{network}\t{key}\t{ota}\n".encode()
if os.write(fd, line) != len(line):
    sys.exit("NOT saved: the board did not take the whole line, try again")
end = time.monotonic() + 4
out = b""
answer = None
while answer is None and time.monotonic() < end:
    if select.select([fd], [], [], 0.1)[0]:
        try:
            out += os.read(fd, 4096)
        except OSError:  # the board restarts and the port disappears
            break
    # only whole lines, and only the known ones: the board could repeat the passwords
    lines = [x.decode(errors="replace").strip() for x in out.split(b"\n")[:-1]]
    answer = next((x for x in lines if x.startswith(ANSWERS)), None)
if answer is None:
    sys.exit("NOT confirmed: the board did not answer")
known = next(a for a in ANSWERS if answer.startswith(a))
print(known)
sys.exit(known != ANSWERS[0])
