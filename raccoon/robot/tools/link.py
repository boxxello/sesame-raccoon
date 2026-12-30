"""The robot seen from the PC tools: HTTP, WebSocket and a STOP that says if it did not get there.

Address in SESAME_IP, otherwise sesame-robot.local.
"""

import json
import os
import signal
import sys
import time
import urllib.error
import urllib.request

IP = os.environ.get("SESAME_IP", "sesame-robot.local")


def settings():
    """The values of raccoon/.env: passwords, never to be printed."""
    path = os.path.join(os.path.dirname(os.path.abspath(__file__)), "..", "..", ".env")
    try:
        with open(path) as f:
            return dict(line.rstrip("\n").split("=", 1) for line in f if "=" in line)
    except FileNotFoundError:
        sys.exit("raccoon/.env is missing: copy raccoon/.env.example and fill it in")


def get(path, timeout=4):
    try:
        return urllib.request.urlopen(f"http://{IP}{path}", timeout=timeout).read().decode()
    except urllib.error.HTTPError as e:  # it answered, but it refuses: its text says why
        raise OSError(f"refused, {e.read().decode()}") from None


def status():
    return json.loads(get("/api/status"))


def command():
    """The move the robot is doing, empty if none."""
    return status()["currentCommand"]


def stop():
    """STOP, where the robot must answer. False, with a warning, if it did not."""
    for _ in range(3):
        try:
            get("/cmd?stop=1", timeout=2)
            return True
        except Exception:
            time.sleep(0.2)
    print("STOP NOT CONFIRMED: turn the robot off by hand", file=sys.stderr, flush=True)
    return False


class Robot:
    """The WebSocket, the same as the phone. To use with `with`: after an error, Ctrl+C, the end of
    the session or a closed terminal the robot gets STOP.

    news, heard: the last line the robot said, and when it came.
    stops: how many STOPs the robot had counted when this program started. The sticks carry it:
        after another STOP the robot ignores them.
    """

    SIGNALS = (signal.SIGINT, signal.SIGTERM, signal.SIGHUP)

    def __init__(self):
        import websocket

        self.quiet = websocket.WebSocketTimeoutException
        self.ws = websocket.create_connection(f"ws://{IP}:81/", timeout=3)
        self.ws.settimeout(0.02)
        self.news = ""
        self.heard = 0
        self.count_stops()

    def __enter__(self):
        for name in self.SIGNALS:
            signal.signal(name, lambda *a: sys.exit("interrupted"))
        return self

    def __exit__(self, kind, *a):
        if kind is not None:
            for name in self.SIGNALS:
                signal.signal(name, signal.SIG_IGN)  # a second Ctrl+C must not cut the STOP
            self.stop()
        self.ws.close()

    def stop(self):
        try:
            self.ws.send("s")  # the fast way, but without a receipt
        except Exception:
            pass
        return stop()

    def send(self, message):
        self.ws.send(f"{message} {self.stops}" if message[0] == "g" else message)

    def wait(self, seconds):
        """Waits reading what the robot says: it drops who does not answer its pings."""
        end = time.monotonic() + seconds
        while True:
            try:
                news = self.ws.recv()
                if not news:
                    raise ConnectionError("the robot closed the connection")
                if news[:2] == "#1":
                    raise ConnectionError("the robot asks for its PIN, use the home Wi-Fi")
                self.news = news
                self.heard = time.monotonic()
            except self.quiet:
                pass
            if time.monotonic() >= end:
                return

    def count_stops(self):
        body = json.loads(get("/body"))
        if "stops" not in body:
            sys.exit("the program on the robot is too old for this one: update it")
        self.stops = body["stops"]

    def check_stops(self):
        """Ends the program if somebody has pressed STOP since it started."""
        before = self.stops
        self.count_stops()
        if self.stops != before:
            sys.exit("somebody else stopped the robot, its motors are off")

    def time_to_end(self, longest=5):
        """Seconds until the robot has finished what it is doing. Ends the program if it goes on."""
        t = time.monotonic()
        while command():
            if time.monotonic() - t > longest:
                sys.exit(f"after {longest} s the robot is still moving")
            self.wait(0.03)
        return round(time.monotonic() - t, 2)
