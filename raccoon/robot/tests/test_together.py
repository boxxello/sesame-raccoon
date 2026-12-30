#!/usr/bin/env python3
"""The PC programs and the REAL robot program together: same messages, addresses, names and texts.

    python3 test_together.py        after run.sh has compiled build/robot_in_a_pipe

Groups: Guide, Tools and Cable (the PC programs), PhonePage (the two pages in a real browser).
The robot program runs on the PC, see robot_in_a_pipe.cpp. No network, no cable, no motors.
"""

import io
import json
import os
import signal
import subprocess
import time
import unittest
import urllib.error
import urllib.request
from types import SimpleNamespace
from unittest import mock

import test_navigator  # first: these two say where the programs are
import test_tools

# isort: split
import navigator as N
import numpy as np
import simulated_robot
import walk_tour
import websocket

PROGRAM = os.path.join(test_tools.HERE, "build", "robot_in_a_pipe")


class Pipe:
    """The robot program and its clock. t: seconds; motors: how many are on; writes: to the motors,
    since the last look; x, y: how it walks now."""

    def __init__(self):
        self.program = subprocess.Popen(
            [PROGRAM], stdin=subprocess.PIPE, stdout=subprocess.PIPE, text=True, bufsize=1
        )
        self.t = 1000.0
        self.news, self.printed = [], []
        self.answers = {}  # number of the request: (code, body)
        self.requests = 0
        self.motors = self.writes = 0
        self.x = self.y = 0.0
        self.command = ""
        self.phones = set()  # numbers in use
        self.after = []  # (time, function)
        self.sleep(1.5)

    def close(self):
        self.program.kill()
        self.program.communicate()

    def tell(self, line):
        self.program.stdin.write(line + "\n")

    def sleep(self, seconds):
        for _ in range(max(1, round(seconds * 100))):
            self.tell("pass 10")
            self.t += 0.01
            for line in self.program.stdout:
                kind, _, rest = line.rstrip("\n").partition(" ")
                if kind == "state":
                    motors, writes, x, y, self.command = rest.split(" ", 4)
                    self.motors, self.x, self.y = int(motors), float(x), float(y)
                    self.writes += int(writes)
                    break
                if kind == "web":
                    number, code, body = rest.split(" ")
                    self.answers[int(number)] = int(code), bytes.fromhex(body)
                else:
                    (self.printed if kind == "printed" else self.news).append(rest)
            for event in [e for e in self.after if e[0] <= self.t]:
                self.after.remove(event)
                event[1]()

    def ask(self, path):
        self.requests += 1
        self.tell(f"web {self.requests} {path}")
        return self.requests

    def http(self, address, timeout=0):
        number = self.ask("/" + address.split("/", 3)[3])
        while number not in self.answers:
            self.sleep(0.01)
        code, body = self.answers.pop(number)
        if code >= 400:
            raise urllib.error.HTTPError(address, code, "", {}, io.BytesIO(body))
        return SimpleNamespace(read=lambda: body, status=code)

    def connect(self, *a, **k):
        return Phone(self, min(set(range(5)) - self.phones))


class Phone:
    """A WebSocket: like the real robot, five places."""

    def __init__(self, robot, number):
        self.robot, self.number = robot, number
        self.sock = SimpleNamespace(close=self.close)
        robot.phones.add(number)
        robot.tell(f"open {number}")

    def send(self, message):
        self.robot.tell(f"text {self.number} {message}")

    def recv(self):
        if not self.robot.news:
            self.robot.sleep(0.02)
        if self.robot.news:
            return self.robot.news.pop(0)
        raise websocket.WebSocketTimeoutException()

    def settimeout(self, seconds):
        pass

    def close(self):
        if self.number is not None:
            self.robot.tell(f"close {self.number}")
            self.robot.phones.remove(self.number)
            self.number = None

    shutdown = close


# ---- The guide


class WalkingRobot:
    """Takes the place of SimulatedRobot: the program decides the steps, here they become a place."""

    def __init__(self, rng):
        self.pipe = Pipe()
        self.pipe.connect()
        self.other = self.pipe.connect()  # somebody else's phone
        self.rng = rng
        self.p, self.a, self.r0 = np.zeros(2), 0.0, rng.uniform(-180, 180)
        self.history = []
        self.ahead = 0.0

    def receive(self, m, t):
        self.pipe.tell("text 0 " + m)

    def move(self, dt, t):
        """The requests have already taken some time: the two clocks stay together."""
        self.ahead -= dt
        while self.ahead <= -0.005:
            self.pipe.sleep(0.01)
            self.ahead += 0.01
        x, y = self.pipe.x, self.pipe.y
        self.a += x * 65 * dt + (self.rng.normal(0, 1.5) * dt**0.5 if x or y else 0)
        way = np.array([np.cos(np.radians(self.a)), np.sin(np.radians(self.a))])
        self.p = self.p + way * 0.2 * y * (1 - 0.4 * abs(x)) * dt
        self.history = [*self.history[-40:], (t, self.p.copy(), self.a)]
        self.pipe.tell(f"heading {self.r0 - self.a}")

    def ask(self, path):
        before = self.pipe.t
        answer = self.pipe.http("http://robot" + path).read()
        self.ahead += self.pipe.t - before
        return answer


class Simulation(simulated_robot.Simulation):
    def __init__(self, *a):
        with mock.patch.object(simulated_robot, "SimulatedRobot", WalkingRobot):
            super().__init__(*a)
        N.urllib.request.urlopen = lambda url, **k: SimpleNamespace(
            read=lambda: self.robot.ask("/" + url.split("/", 3)[3])
        )

    def recv(self):
        news = self.robot.pipe.news
        if news:
            return news.pop(0)
        raise websocket.WebSocketTimeoutException()

    def read(self, path, timeout=2):
        return json.loads(self.robot.ask(path))


class Guide(test_navigator.Trip):
    def setUp(self):
        with mock.patch.object(test_navigator, "Simulation", Simulation):
            super().setUp()
        self.robot = self.sim.robot
        self.pipe = self.robot.pipe
        self.addCleanup(self.pipe.close)

    def must_stay_off(self, seconds=4):
        self.sim.sleep(0.3)
        self.pipe.writes = 0
        self.sim.sleep(seconds)
        self.assertEqual((self.pipe.motors, self.pipe.writes, self.pipe.command), (0, 0, ""))

    def test_arrives_and_stays_up(self):
        self.assertTrue(self.nav.go(self.goal), self.nav.msg)
        self.sim.sleep(1)
        self.assertLess(np.hypot(*(self.robot.p - self.goal)), 0.2)
        self.pipe.writes = 0
        self.sim.sleep(2)
        self.assertEqual((self.pipe.motors, self.pipe.writes, self.pipe.command), (8, 0, ""))

    def test_stop_from_a_phone(self):
        """At any moment, also while no stick is being sent. Then a new click works."""
        ways = (lambda: self.robot.other.send("s"), lambda: self.pipe.ask("/cmd?stop=1"))
        # around 2 s it has just stood up and the first stick is about to leave
        for i, seconds in enumerate((0.7, 1.4, 1.92, 1.96, 2.0, 2.2, 3.0, 5.0, 7.0)):
            with self.subTest(seconds=seconds):
                self.setUp()
                self.at(seconds, ways[i % 2])
                self.assertFalse(self.nav.go(self.goal), self.nav.msg)
                self.assertIn("somebody else", self.nav.msg)
                self.assertLess(self.sim.t - self.t0, seconds + 2)
                self.must_stay_off()
        self.assertTrue(self.nav.go(self.goal), self.nav.msg)

    def test_stop_from_a_phone_on_a_slow_network(self):
        """One answer of the robot takes a second: the PC hears late about the STOP, the robot must
        not obey it in the meantime."""
        for seconds in (1.6, 1.96, 4.4):
            with self.subTest(seconds=seconds):
                self.setUp()
                poll, start = self.nav.poll_once, self.t0 + seconds - 0.03
                self.nav.poll_once = lambda: None if 0 <= self.sim.t - start < 1.1 else poll()
                self.at(seconds, lambda: self.robot.other.send("s"))
                self.at(seconds + 0.1, lambda: setattr(self.pipe, "writes", 0))
                self.assertFalse(self.nav.go(self.goal), self.nav.msg)
                self.assertEqual((self.pipe.motors, self.pipe.writes), (0, 0))
                self.must_stay_off()

    def test_stop_from_a_phone_just_before_it_stands_up(self):
        """The PC does not know yet: its "stand up" arrives after the STOP."""
        send = self.nav.send

        def late(message):
            if message.startswith("p up"):
                self.robot.other.send("s")
                self.pipe.sleep(0.05)
                self.pipe.writes = 0
            return send(message)

        self.nav.send = late
        self.assertFalse(self.nav.go(self.goal), self.nav.msg)
        self.assertIn("somebody else", self.nav.msg)
        self.assertEqual((self.pipe.motors, self.pipe.writes), (0, 0))
        self.must_stay_off()

    def test_stop_on_the_page(self):
        self.at(6, self.nav.stop)
        self.assertFalse(self.nav.go(self.goal))
        self.must_stay_off()

    def test_out_of_sight(self):
        self.at(6, lambda: setattr(self.sim, "background", self.sim.background * 0))
        self.assertFalse(self.nav.go(self.goal))
        self.assertLess(self.sim.t - self.t0, 7.5)
        self.sim.sleep(0.5)
        self.pipe.writes = 0
        self.sim.sleep(2)
        self.assertEqual((self.pipe.motors, self.pipe.writes, self.pipe.command), (8, 0, ""))

    def test_falls(self):
        self.at(6, lambda: self.pipe.tell("tilt 80"))
        self.assertFalse(self.nav.go(self.goal))
        self.assertIn("fell", self.nav.msg)
        self.sim.sleep(1)
        self.pipe.tell("tilt 0")
        self.must_stay_off()


# ---- The programs of ../tools


class RealProgram(test_tools.ToolTest):
    def setUp(self):
        with mock.patch.object(test_tools, "FakeRobot", Pipe):
            super().setUp()
        self.addCleanup(self.robot.close)
        self.patch(websocket, "create_connection", self.robot.connect)

    def good(self, name, *args):
        self.assertEqual(self.run_tool(name, *args), 0, self.out)


class Tools(RealProgram):
    def test_safety_programs(self):
        for name in ("test_safety.py", "test_safety_more.py", "test_low_power.py"):
            with self.subTest(name=name):
                self.good(name)

    def test_photos(self):
        out = os.path.join(test_navigator.HOME.name, "out.png")
        self.good("test_theme.py", out)
        self.good("screen_photos.py", out, "love:1", "race:2", "+:0.5")
        self.robot.sleep(0.3)
        self.assertEqual(self.robot.motors, 0)

    def test_moves(self):
        self.good("network_moves.py", "up")
        self.assertEqual((self.robot.motors, self.robot.command), (8, ""))
        self.good("network_moves.py", "down")
        self.assertEqual((self.robot.motors, self.robot.command), (0, ""))
        self.good("network_moves.py", "dance")
        self.assertEqual(self.robot.command, "dance")
        self.good("network_moves.py", "stop")
        self.robot.sleep(0.3)
        self.assertEqual((self.robot.motors, self.robot.command), (0, ""))

    def test_robot_on_its_side(self):
        self.good("network_moves.py", "up")
        self.robot.tell("tilt 80")
        self.robot.sleep(2)
        self.assertIn("put upright", self.run_tool("network_moves.py", "up"))

    def watch(self):
        """The webcam of walk_tour.py sees the robot move."""
        p = [0.5, 0.5]

        def look():
            self.robot.sleep(0.03)
            p[0] += 0.003 * self.robot.y
            return np.zeros((180, 320)), [(*p, 100.0)]

        self.patch(walk_tour, "look", look)

    def test_tour(self):
        self.watch()
        self.good("walk_tour.py", "up forward:3 left:2 backward:3 down")
        self.assertEqual((self.robot.motors, self.robot.command), (0, ""))
        self.good("test_drive.py", "up; m 2; g 0 1 2; p wag 5; p down 1")
        self.assertEqual((self.robot.motors, self.robot.command), (0, ""))

    def test_tour_stopped_from_a_phone(self):
        self.watch()
        tour = ("walk_tour.py", "up forward:3 left:3 forward:3")
        for seconds, tool in (
            (2.2, tour),
            (4.0, tour),
            (6.0, tour),
            (7.0, tour),
            (5.0, ("test_drive.py", "up; p wag 5; g 0 1 3")),
            (9.0, ("test_drive.py", "p up; m 1; g 0 1 3; p wag 6; p down 3")),
        ):
            with self.subTest(seconds=seconds, tool=tool):
                start = self.robot.t

                def stop():
                    return self.robot.ask("/cmd?stop=1")

                self.robot.after.append((start + seconds, stop))
                self.robot.after.append(
                    (start + seconds + 0.3, lambda: setattr(self.robot, "writes", 0))
                )
                code = self.run_tool(*tool)
                self.assertIn("somebody else", self.out + str(code))
                self.robot.sleep(3)
                self.assertEqual((self.robot.motors, self.robot.writes), (0, 0))


class Cable(RealProgram, test_tools.FakeBoard):
    """turn_motors.py and setup_wifi.py."""

    def setUp(self):
        super().setUp()

        def reply(line):
            for text in line.decode().strip("\n").split("\n"):
                self.robot.tell("cable " + text)
            self.robot.sleep(0.4)
            said = "\r\n".join(self.robot.printed) + "\r\n"
            self.robot.printed.clear()
            return said.encode()

        self.robot.printed.clear()
        self.replies = reply

    def test_turn_motors(self):
        self.good("turn_motors.py", "0.05", "L1", "R3")
        self.assertEqual(self.robot.motors, 2)

    def test_interrupted(self):
        self.robot.after.append((self.robot.t + 2, lambda: os.kill(os.getpid(), signal.SIGINT)))
        self.assertEqual(self.run_tool("turn_motors.py", "1", "L1"), "interrupted")
        self.robot.sleep(0.5)
        self.assertEqual(self.robot.motors, 0)

    def test_fallen(self):
        self.robot.after.append((self.robot.t + 2, lambda: self.robot.tell("tilt 80")))
        self.assertIn("not now", self.run_tool("turn_motors.py", "1", "L1"))
        self.assertEqual(self.robot.motors, 0)

    def test_home_wifi(self):
        self.good("setup_wifi.py")
        self.assertEqual(self.out, "home saved\n")


# ---- The two pages of the robot, as the robot sends them, in a real browser

BROWSER_SOCKET = """
window.sent = [];
window.sockets = [];
window.WebSocket = class {
  constructor() {
    this.readyState = 0;
    this.bufferedAmount = 0;
    sockets.push(this);
    sent.push('open');
    setTimeout(() => { this.readyState = 1; this.onopen() });
  }
  send(message) { sent.push('text ' + message) }
  close() { this.readyState = 3; sent.push('close'); setTimeout(() => this.onclose?.()) }
};
"""


class PhonePage(unittest.TestCase):
    def setUp(self):
        from playwright.sync_api import sync_playwright

        self.pipe = Pipe()
        self.addCleanup(self.pipe.close)
        self.other = self.pipe.connect()  # another phone
        self.phone = None
        play = sync_playwright().start()
        self.addCleanup(play.stop)
        chrome = play.chromium.launch(
            executable_path=os.environ.get("CHROME", "/usr/bin/google-chrome"),
            args=["--remote-debugging-port=0"],
        )
        self.addCleanup(chrome.close)
        self.errors = []
        self.page = chrome.new_page(locale="en-US", viewport={"width": 390, "height": 800})
        self.page.on("pageerror", lambda e: self.errors.append(str(e)))
        self.page.add_init_script(BROWSER_SOCKET)
        self.page.route("**/*", self.serve)
        self.addCleanup(lambda: self.assertFalse(self.errors))

    def serve(self, route):
        try:
            answer = self.pipe.http(route.request.url)
            route.fulfill(status=200, body=answer.read(), content_type="text/html; charset=utf-8")
        except urllib.error.HTTPError as e:
            route.fulfill(status=e.code, body=e.read())

    def wait(self, seconds):
        """The clock of the robot follows the one of the browser."""
        end = time.monotonic() + seconds
        before = time.monotonic()
        while before < end:
            self.page.wait_for_timeout(30)
            for what in self.page.evaluate("sent.splice(0)"):
                if what == "open":
                    self.phone = self.pipe.connect()
                elif what == "close":
                    self.phone.close()
                else:
                    self.phone.send(what[5:])
            now = time.monotonic()
            self.pipe.sleep(now - before)
            before = now
            news = self.pipe.news[:]
            self.pipe.news.clear()
            self.page.evaluate(
                "news => news.forEach(data => sockets.at(-1)?.onmessage?.({ data }))", news
            )

    def press(self, selector, x=0.5, y=0.5):
        """The finger goes down and stays there."""
        box = self.page.locator(selector).bounding_box()
        self.page.mouse.move(box["x"] + box["width"] * x, box["y"] + box["height"] * y)
        self.page.mouse.down()

    def robot(self):
        return self.pipe.motors, self.pipe.command

    def test_main_page(self):
        self.page.goto("http://robot.test/")
        self.wait(1.5)
        self.page.click("text=English")
        self.wait(1.2)
        self.assertEqual(self.page.inner_text("#statusText"), "Connected")
        self.page.click("text=Stand up")
        self.wait(1.2)
        self.assertEqual(self.page.inner_text("#statusText"), "Standing up")
        self.wait(2)
        self.assertEqual(self.robot(), (8, ""))

        self.press("#joystick", 0.5, 0.05)
        self.wait(2.5)
        self.assertEqual(self.robot(), (8, "drive"))
        self.page.mouse.up()
        self.wait(0.6)
        self.assertEqual(self.robot(), (8, ""), "finger lifted: standing, motors on")

        self.press("#joystick", 0.5, 0.05)
        self.wait(2)
        self.other.send("s")
        self.wait(0.3)
        self.pipe.writes = 0
        self.wait(2.5)
        self.assertEqual((*self.robot(), self.pipe.writes), (0, "", 0), "STOP from another phone")
        self.page.mouse.move(200, 300)
        self.assertEqual(self.page.evaluate("[pointer, sent.length]"), [None, 0])
        self.page.mouse.up()
        self.press("#joystick", 0.5, 0.05)
        self.wait(0.5)
        self.assertEqual(self.pipe.command, "drive", "a new touch works at once")
        self.page.mouse.up()
        self.page.click("#stop")
        self.wait(0.4)
        self.assertEqual(self.robot(), (0, ""))

        # The map: the walk of before is on it; back to the start, and STOP on the way.
        self.wait(1.2)
        self.assertRegex(self.page.inner_text("#mapText"), r"^0\.[1-9] m from the start")
        self.assertGreater(self.page.evaluate("trail.length"), 1)
        self.page.click("#goHome")
        self.wait(1.5)
        self.assertEqual(self.robot(), (8, "home"))
        self.assertEqual(self.page.inner_text("#statusText"), "Going back")
        self.page.click("#stop")
        self.wait(0.4)
        self.assertEqual(self.robot(), (0, ""), "STOP on the way back")
        self.page.click("text=The start is here")
        self.wait(1.2)
        self.assertRegex(self.page.inner_text("#mapText"), r"^0\.0 m")

        self.page.fill("#newPin", "4826")
        self.page.click("#savePin")
        self.wait(0.3)
        self.assertEqual(self.page.evaluate("document.cookie"), "pin=4826")
        self.wait(1.2)
        self.assertEqual(self.page.inner_text("#savePin"), "Remove PIN")
        # On the home network the PIN is asked only to who arrives from elsewhere, like this page.
        self.page.evaluate("document.cookie = 'pin=;path=/;max-age=0'; sockets.at(-1).close()")
        self.wait(1.5)
        self.assertTrue(self.page.is_visible("#pinScreen"))
        self.page.fill("#pinInput", "4826")
        self.page.click("#pinEnter")
        self.wait(0.5)
        self.assertFalse(self.page.is_visible("#pinScreen"))

    def test_advanced_page(self):
        self.page.goto("http://robot.test/advanced")
        self.wait(0.5)
        arrow = "button:text-is('\u25b2')"
        self.press(arrow)
        self.wait(3)
        self.assertEqual(self.robot(), (8, "drive"))
        self.assertGreater(self.pipe.y, 0.9)
        self.page.mouse.up()
        self.wait(0.6)
        self.assertEqual(self.robot(), (8, ""), "arrow released: standing, motors on")
        self.press(arrow)
        self.wait(1)
        self.assertEqual(self.robot(), (8, "drive"))
        self.page.evaluate("stop()")
        self.wait(0.4)
        self.pipe.writes = 0
        self.page.mouse.up()
        self.wait(1)
        self.assertEqual(
            (*self.robot(), self.pipe.writes), (0, "", 0), "STOP, then the finger lifted"
        )

        self.press(arrow)
        self.wait(2.5)
        self.assertEqual(self.robot(), (8, "drive"), "a new touch works at once")
        self.pipe.sleep(1.2)  # the phone is stuck, or the Wi-Fi has gone
        self.assertEqual(self.robot(), (8, ""), "an arrow that nobody repeats any more")
        self.page.mouse.up()
        self.wait(0.3)

        self.page.click("text=Bow")
        self.wait(1)
        self.assertEqual(self.robot(), (8, "bow"))
        self.page.click("text=STOP ALL >> nth=0")
        self.wait(0.6)
        self.assertEqual(self.robot(), (0, ""))

        self.page.evaluate("openSettings()")
        self.wait(0.3)
        read = "['frameDelay', 'motorCurrentDelay'].map(id => +document.getElementById(id).value)"
        self.assertEqual(self.page.evaluate(read), [100, 20])
        self.assertIn("Connected to home", self.page.inner_text("#wifiStatus"))
        self.page.evaluate("document.getElementById('frameDelay').value = 200; saveSettings()")
        self.wait(0.3)
        settings = json.loads(self.pipe.http("http://robot/getSettings").read())
        self.assertEqual(settings["frameDelay"], 200)

    def test_sliders(self):
        self.page.goto("http://robot.test/advanced")
        self.wait(0.5)
        self.page.evaluate("openMotorControl()")
        self.press("#motor5", 0.5)
        self.wait(0.2)
        self.page.mouse.move(300, self.page.locator("#motor5").bounding_box()["y"] + 3, steps=8)
        self.wait(0.6)
        value = self.page.input_value("#motor5")
        self.assertEqual(self.page.inner_text("#m5val"), value + "\u00b0")
        self.assertEqual(self.robot(), (1, ""))
        self.other.send("s")
        self.wait(0.3)
        self.page.mouse.move(150, self.page.locator("#motor5").bounding_box()["y"] + 3, steps=8)
        self.wait(0.5)
        self.assertEqual(self.robot(), (0, ""), "STOP from another phone, the finger goes on")
        self.page.mouse.up()
        # From standing the first touch would make a leg jump.
        self.other.send("p up")
        self.wait(2.5)
        self.pipe.writes = 0
        self.press("#motor5", 0.52)
        self.wait(0.4)
        self.page.mouse.up()
        self.assertEqual(self.pipe.writes, 0)
        self.assertEqual(self.page.inner_text("#m5val"), "make it sit down first")


if __name__ == "__main__":
    unittest.main()
