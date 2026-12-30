"""Simulated robot, to try the navigator without moving the real one.

Usage, from this folder: simulated_robot.py SEED FLOOR_PHOTO [-v]
FLOOR_PHOTO is a 1280x720 picture of the empty floor, taken with `webcam.sh photo FILE.jpg`.
The seed picks start, direction and goal at random; some seeds start cut by the edge of the picture.
Speeds as measured: 0.2 squares of 40 cm/s, 65 degrees/s, image 0.3 s late.
"""

import os
import sys
import threading
from types import SimpleNamespace

import cv2
import floor_map
import navigator as N
import numpy as np

HERE = os.path.dirname(os.path.abspath(__file__))
FOLDER = os.path.dirname(N.MEMORY)
CUTOUT = cv2.imread(os.path.join(HERE, "robot.png"), cv2.IMREAD_UNCHANGED)  # by crop_robot.py
ALPHA = CUTOUT[..., 3].astype(np.float32) / 255
CUTOUT = CUTOUT[..., :3]
CUTOUT_SCALE = 142.0  # pixels of half a square where the cutout was taken


class SimulatedRobot:
    """What the robot program does with the messages of the PC, and where that takes the robot."""

    def __init__(self, rng):
        self.rng = rng
        self.p = np.array([0.0, 0.0])
        self.a = 0.0
        self.r0 = rng.uniform(-180, 180)
        self.history = []
        self.stick = None
        self.last_stick = 0.0  # when the last stick arrived
        self.blocked = False  # the sticks do not count, see stop_elsewhere()
        self.stops = 0  # STOPs received: an order that carries another number does not count
        self.up = 0.0  # seconds spent standing up: it walks from 1.5 s
        self.rising = False
        self.motors = False
        self.x = self.y = 0.0  # the stick, smoothed
        self.dir = None  # the direction it keeps while it walks straight

    def receive(self, m, t):
        if m[0] == "g":
            if t - self.last_stick > 1.5:
                self.blocked = False
            x, y, stops = m.split()[1:]
            if int(stops) != self.stops:
                return
            self.last_stick = t
            if not self.blocked:
                self.stick = float(x), float(y)
                self.motors = True
        elif m.startswith("p up"):
            if int(m.split()[2]) == self.stops:
                self.rising = self.motors = True
                self.blocked = False
        elif m == "r":
            self.stick = None
            self.blocked = False
        elif m == "s":  # motors off: it has to stand up again before it walks
            self.stops += 1
            self.stick = None
            self.rising = self.motors = False
            self.up = 0.0

    def stop_elsewhere(self, t):
        """STOP on a phone: if the PC is sending the stick, it does not count any more."""
        self.receive("s", t)
        self.blocked = t - self.last_stick < 1.5

    def move(self, dt, t):
        """Like the robot program: dead zone, steering reversed when going back, smooth start."""
        if t - self.last_stick > 0.7:
            self.stick = None
        x, y = self.stick or (0, 0)
        if self.stick or self.rising:
            self.up = min(1.5, self.up + dt)
        zone = 0.1 + 0.15 * abs(y)
        x = 0 if abs(x) < zone else np.sign(x) * (abs(x) - zone) / (1 - zone)
        if y < -0.2:
            x *= 1 - 2 * min(1, (-0.2 - y) / 0.25)
        if abs(x) < 0.12 and abs(y) > 0.1:  # almost straight: it keeps its own direction
            self.dir = self.a if self.dir is None else self.dir
            x = np.clip((self.dir - self.a) * 0.02, -0.5, 0.5)
        else:
            self.dir = None
        k = min(1, dt * 7)
        self.x += (x - self.x) * k
        self.y += (y - self.y) * k
        if self.up >= 1.5:
            self.a += self.x * 65 * dt + self.rng.normal(0, 1.5) * dt**0.5
            ahead = np.array([np.cos(np.radians(self.a)), np.sin(np.radians(self.a))])
            self.p = self.p + ahead * 0.2 * self.y * (1 - 0.4 * abs(self.x)) * dt
        self.history = [*self.history[-40:], (t, self.p.copy(), self.a)]


class Simulation:
    """Clock, webcam and network of the navigator, all simulated: no threads, so every run is the
    same on any PC. Time moves only when the navigator waits or looks.

    sent: every message to the robot, (time, message).
    """

    def __init__(self, seed, background):
        self.rng = np.random.default_rng(seed)
        self.background = background
        self.robot = SimulatedRobot(self.rng)
        self.t = 1000.0
        self.nav = None
        self.map = None
        self.sent = []
        self.next_tick = 0.0
        N.MEMORY = os.path.join(FOLDER, f"memory{seed}.json")
        if os.path.exists(N.MEMORY):
            os.remove(N.MEMORY)
        N.time = SimpleNamespace(time=self.time, monotonic=self.time, sleep=self.sleep)
        N.grab = self.grab
        N.read = self.read
        N.threading = SimpleNamespace(
            RLock=threading.RLock, Thread=lambda **k: SimpleNamespace(start=lambda: None)
        )
        N.websocket.create_connection = lambda *a, **k: self
        N.urllib.request.urlopen = lambda *a, **k: SimpleNamespace(read=lambda: self.send("s"))
        floor_map.grab = self.render
        nav = N.Navigator()
        self.map = nav.map
        self.nav = nav

    def place(self, p, a):
        """Puts the robot, sitting, at p with the head towards a."""
        self.robot.p, self.robot.a = np.array(p, float), a
        self.robot.history = [(0, self.robot.p.copy(), a)]
        self.sleep(0.3)

    # ---- clock

    def time(self):
        return self.t

    def sleep(self, x):
        end = self.t + x
        while self.t < end - 1e-9:
            dt = min(0.03, end - self.t)
            self.t += dt
            self.robot.move(dt, self.t)
            if self.nav and self.t >= self.next_tick:  # what the two threads do
                self.next_tick = self.t + 0.1
                self.nav.poll_once()
                self.nav.talk_once()

    # ---- network

    def send(self, m):
        self.sent.append((self.t, m))
        self.robot.receive(m, self.t)

    def settimeout(self, x):
        pass

    def recv(self):
        return ("drive" if self.robot.stick else "") + "|-50"

    def shutdown(self):
        pass

    close = shutdown

    def read(self, path, timeout=2):
        if path == "/api/status":
            return dict(uptime_s=100)
        r = self.robot
        return dict(sensor=True, heading=r.r0 - r.a, tilt=0.0, motors_on=r.motors, stops=r.stops)

    # ---- webcam

    def grab(self):
        self.sleep(0.2)
        return self.render()

    def render(self):
        """The floor photo plus noise, with the robot where it was 0.3 s ago, as big as it looks."""
        image = self.background.copy()
        if self.map is not None and self.robot.history:
            history = self.robot.history
            p = history[max(0, len(history) - 10)][1]
            c = self.map.to_image(p)
            k = float(np.linalg.norm(self.map.to_image(p + [0.5, 0]) - c)) / CUTOUT_SCALE
            w, h = int(CUTOUT.shape[1] * k), int(CUTOUT.shape[0] * k)
            if -400 < c[0] < 1700 and -300 < c[1] < 1100 and 4 < w < 900:
                self.paste(image, c, w, h)
        return np.clip(image + self.rng.normal(0, 3, image.shape), 0, 255).astype(np.uint8)

    def paste(self, image, c, w, h):
        cutout = cv2.resize(CUTOUT, (w, h))
        alpha = cv2.resize(ALPHA, (w, h))[..., None]
        x0, y0 = int(c[0] - w / 2), int(c[1] - h * 0.7)
        a0, b0 = max(0, -x0), max(0, -y0)
        a1, b1 = min(w, 1280 - x0), min(h, 720 - y0)
        light = self.background[np.clip(int(c[1]), 0, 719), np.clip(int(c[0]), 0, 1279)].mean() / 74
        cutout = np.clip(cutout * light, 0, 255)
        if a1 > a0 and b1 > b0:
            z = image[y0 + b0 : y0 + b1, x0 + a0 : x0 + a1]
            z[:] = (
                z * (1 - alpha[b0:b1, a0:a1]) + cutout[b0:b1, a0:a1] * alpha[b0:b1, a0:a1]
            ).astype(np.uint8)


def main():
    seed = int(sys.argv[1])
    background = cv2.imread(sys.argv[2])
    if background is None or background.shape != (720, 1280, 3):
        sys.exit("FLOOR_PHOTO must be a 1280x720 picture of the empty floor")
    sim = Simulation(seed, background)
    nav, robot, rng = sim.nav, sim.robot, sim.rng
    Y, X = np.nonzero(nav.free_cells())

    def centre(i):
        return np.array([X[i] + 0.5, Y[i] + 0.5]) / N.CELLS + nav.map.origin

    i, j = rng.integers(len(X), size=2)
    start, facing, goal = centre(i), rng.uniform(-180, 180), centre(j)
    if seed % 6 == 3:  # some seeds start at the edge of the image
        start = nav.map.to_floor([(60, 650), (1230, 640), (640, 700)][seed // 6 % 3])
    sim.place(start, facing)
    t = sim.t
    ok = nav.go(goal, limit=70)
    sim.sleep(0.5)
    distance = np.hypot(*(robot.p - goal))
    print(
        f"seed {seed}: from {start.round(1)} px {nav.map.to_image(start).round()} "
        f"facing {round(facing)} to {goal.round(1)} -> "
        f"{'OK' if ok and distance < 0.15 else 'NO'} {nav.msg}; true error {distance:.2f}; "
        f"facing wrong by {None if nav.offset is None else round(N.wrap(nav.facing() - robot.a))}; "
        f"{sim.t - t:.0f} s",
        flush=True,
    )
    if "-v" in sys.argv:
        for line in nav.log[::8]:
            print("  ", line)
    cv2.imwrite(os.path.join(FOLDER, f"simulated{seed}.jpg"), nav.draw())


if __name__ == "__main__":
    main()
