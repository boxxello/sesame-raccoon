#!/usr/bin/env python3
"""Listens to the Wi-Fi waves through the robot: wifi_waves.py record SECONDS FILE.npz [address]

Keeps a fast ping towards the robot (it needs packets), reads /waves and saves. The motors are not
involved. Address: the last argument, SESAME_IP or sesame-robot.local.
"""

import json
import os
import signal
import subprocess
import sys
import time
import urllib.request

import numpy as np

IP = os.environ.get("SESAME_IP", "sesame-robot.local")
# one packet as the robot sends it, see WaveSample in sesame-s3zero/wifi_waves.h
PACKET = np.dtype(
    [
        ("n", "<u4"),
        ("ms", "<u4"),
        ("dbm", "i1"),
        ("channel", "u1"),
        ("invalid", "u1"),
        ("zero", "u1"),
        ("v", "i1", (64, 2)),
    ]
)


def read(ip, query, timeout=4):
    return urllib.request.urlopen(f"http://{ip}/waves{query}", timeout=timeout).read()


class Listener:
    """Turns the listening on; close() must always follow, or the robot never goes to low power."""

    def __init__(self, ip):
        self.ip = ip
        self.ping = None
        for name in (signal.SIGTERM, signal.SIGHUP):  # kill, or the terminal closed: like Ctrl+C
            signal.signal(name, lambda *a: sys.exit("interrupted"))
        try:
            answer = read(ip, "?on=1").decode()
            print(answer)
            state = json.loads(read(ip, ""))
            if not state["on"]:
                sys.exit("the robot does not listen: " + answer)
            self.next = state["samples"]
            self.ping = subprocess.Popen(
                ["ping", "-i", "0.02", "-q", ip], stdout=subprocess.DEVNULL
            )
        except BaseException:
            self.close()
            raise

    def new_packets(self):
        b = np.frombuffer(read(self.ip, f"?from={self.next}"), PACKET)
        if len(b):
            self.next = int(b["n"][-1]) + 1
        return b

    def turn_on_again(self):
        """If another program turned the listening off. Only then the count starts from zero."""
        if not json.loads(read(self.ip, ""))["on"]:
            read(self.ip, "?on=1")
            self.next = 0

    def close(self):
        if self.ping:
            self.ping.terminate()
        try:
            read(self.ip, "?off=1")
        except Exception as e:
            print("turning off:", e)


def amplitudes(b):
    """The useful subcarriers.

    Each packet is divided by its mean, because the volume of the receiver changes by itself.
    """
    a = np.hypot(b["v"][:, :, 0].astype(float), b["v"][:, :, 1])
    k = np.r_[2:27, 38:64]  # 0 = central carrier, 27-37 = guard; the first ones can be dirty
    a = a[:, k]
    return a / a.mean(1, keepdims=True).clip(1e-6)


if __name__ == "__main__":
    listener = Listener(sys.argv[4] if len(sys.argv) > 4 else IP)
    parts = []
    t = time.time()
    try:
        while time.time() - t < float(sys.argv[2]):
            time.sleep(0.5)
            parts.append(listener.new_packets())
    finally:
        listener.close()
    if not any(map(len, parts)):
        sys.exit("no samples")
    b = np.concatenate(parts)
    np.savez_compressed(sys.argv[3], b=b, t0=t)
    lost = int(b["n"][-1] - b["n"][0] + 1 - len(b))
    print("samples", len(b), "per second", round(len(b) / float(sys.argv[2]), 1), "lost", lost)
