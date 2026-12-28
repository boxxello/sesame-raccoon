#!/usr/bin/env python3
"""Tests of the programs in robot/tools, without robot, USB cable, webcam or network.

    python3 test_tools.py

Each program runs whole, with a fake robot, a fake board and a fake clock.
"""

import contextlib
import io
import os
import runpy
import signal
import subprocess
import sys
import tempfile
import termios
import time
import unittest
import urllib.error
import urllib.request
from types import SimpleNamespace
from unittest import mock

os.environ["SESAME_IP"] = "robot.invalid"
HERE = os.path.dirname(os.path.abspath(__file__))
TOOLS = os.path.join(HERE, "..", "tools")
sys.path.insert(0, TOOLS)
import numpy as np
import websocket
import link
import walk_tour
import wifi_waves

SECRETS = {"SESAME_WIFI_PROFILE": "Home", "SESAME_OTA_PASSWORD": 'ota"pass\\word1'}


class FakeRobot:
    """Answers HTTP and WebSocket. log: everything it received, (seconds, text)."""

    def __init__(self):
        self.t = 1000.0
        self.log = []
        self.command = ""
        self.ends = 0.0  # when the running move ends by itself
        self.body = {"motors_on": False, "sensor": True, "stops": 0}
        self.uptime = 500.0
        self.broken = ()  # parts of an address that get no answer
        self.on_wait = lambda: None
        self.last_news = 0.0
        self.sock = SimpleNamespace(close=lambda: None)
        self.delay = 20
        self.last_stick = -1e9
        self.blocked = False

    def sleep(self, seconds):
        self.t += max(seconds, 0.001)
        self.on_wait()

    def now(self):
        if self.command and self.t > self.ends:
            self.command = ""
        return self.command

    def start(self, command):
        self.command = command
        self.body["motors_on"] = command != "down"
        self.ends = self.t + {"drive": 0.7, "race": 5, "bow": 3, "dance": 120}.get(command, 1.6)

    def stop(self):
        """STOP, from this program or from a phone: the sticks being sent do not count any more."""
        self.command = ""
        self.body["motors_on"] = False
        self.body["stops"] += 1
        self.blocked = self.t - self.last_stick < 1.5

    def http(self, address, timeout=0):
        path = address.split("robot.invalid", 1)[1]
        self.log.append((self.t - 1000, path))
        if any(part in path for part in self.broken):
            raise OSError("no answer")
        self.t += 0.01
        answer = "OK"
        if path.startswith("/cmd?pose=") and "madeup" not in path:
            self.start(path.split("=")[1])
        elif path.startswith("/cmd?stop"):
            self.stop()
        elif path == "/api/status":
            answer = (
                f'{{"currentCommand":"{self.now()}","uptime_s":{self.uptime:.0f},'
                '"free_memory":1,"networkIP":"10.0.0.9"}'
            )
        elif path == "/body":
            answer = str(self.body).replace("'", '"').replace("T", "t").replace("F", "f")
        elif path in ("/cmd?pose=madeup", "/i2c", "/waves?on=1"):
            raise urllib.error.HTTPError(address, 409, "", {}, io.BytesIO(b"no"))
        elif path.startswith("/setSettings"):
            self.delay = max(0, int(path.split("=")[1]))
        elif path == "/getSettings":
            answer = f'{{"motorCurrentDelay":{self.delay}}}'
        elif path == "/screen":
            return SimpleNamespace(read=lambda: bytes(1024))
        return SimpleNamespace(read=answer.encode, status=200)

    # the WebSocket
    def send(self, message):
        self.log.append((self.t - 1000, message))
        if message[0] == "g":
            if self.t - self.last_stick > 1.5:
                self.blocked = False
            if message.split()[3:] != [str(self.body["stops"])]:
                return
            self.last_stick = self.t
            if not self.blocked:
                self.start("drive")
        elif message[0] == "p" and message != "p madeup":
            self.start(message[2:])
            self.blocked = False
        elif message[0] == "r":
            self.command = ""
            self.blocked = False
        elif message[0] == "s":
            self.stop()

    def recv(self):
        self.sleep(0.02)
        if self.t - self.last_news > 1:
            self.last_news = self.t
            return self.now() + "|-50"
        raise websocket.WebSocketTimeoutException()

    def settimeout(self, seconds):
        pass

    def close(self):
        pass

    def texts(self, first=""):
        return [m for _, m in self.log if m.startswith(first)]


class ToolTest(unittest.TestCase):
    def setUp(self):
        self.robot = FakeRobot()
        for where, name, value in (
            (time, "time", lambda: self.robot.t),
            (time, "monotonic", lambda: self.robot.t),
            (time, "sleep", self.robot.sleep),
            (urllib.request, "urlopen", self.robot.http),
            (websocket, "create_connection", lambda *a, **k: self.robot),
            (link, "settings", lambda: dict(SECRETS)),
        ):
            self.patch(where, name, value)
        for name in link.Robot.SIGNALS:
            self.addCleanup(signal.signal, name, signal.getsignal(name))

    def patch(self, where, name, value):
        change = mock.patch.object(where, name, value)
        change.start()
        self.addCleanup(change.stop)

    def run_tool(self, name, *args):
        """Exit code (0, 1 or a text) of the program; its output goes in self.out."""
        out = self.captured = io.StringIO()
        with mock.patch.object(sys, "argv", [name, *args]):
            with contextlib.redirect_stdout(out), contextlib.redirect_stderr(out):
                try:
                    if name == "walk_tour.py":
                        walk_tour.main()  # the loaded one, with the fake webcam
                    else:
                        runpy.run_path(os.path.join(TOOLS, name), run_name="__main__")
                    code = 0
                except SystemExit as e:
                    code = e.code or 0
        self.out = out.getvalue()
        return int(code) if isinstance(code, bool) else code


class Walking(ToolTest):
    """walk_tour.py and test_drive.py. The fake webcam sees the robot in self.p."""

    def setUp(self):
        super().setUp()
        self.p = [0.5, 0.5]
        self.hidden_from = 1e9
        self.image = np.zeros((180, 320))
        self.last_seen = 0

        def look():
            self.robot.t += 0.03
            if self.robot.t - 1000 > self.hidden_from:
                return self.image, None
            self.last_seen = self.robot.t - 1000
            if self.robot.now() == "drive":
                self.p[0] += 0.003
            return self.image, [(*self.p, 100.0)]

        self.patch(walk_tour, "look", look)

    def at(self, seconds, f):
        done = []

        def check():
            if not done and self.robot.t - 1000 >= seconds:
                done.append(1)
                f()

        self.robot.on_wait = check

    def test_short_lived_sticks(self):
        self.assertEqual(self.run_tool("walk_tour.py", "up forward:2 left:1"), 0, self.out)
        self.assertFalse(self.robot.texts("/cmd?go"), "a walk that goes on without the PC")
        sticks = [t for t, m in self.robot.log if m == "g 0 1 0"]
        self.assertLess(max(np.diff(sticks)), 0.3)
        self.assertAlmostEqual(sticks[-1] - sticks[0], 2, delta=0.3)
        self.assertEqual(self.robot.texts("r"), ["r", "r"])
        self.assertFalse(self.robot.texts("s"))

    def test_out_of_sight(self):
        self.hidden_from = 3
        self.assertEqual(self.run_tool("walk_tour.py", "forward:8"), 1)
        last = [t for t, m in self.robot.log if m[0] == "g"][-1]
        self.assertLess(last - self.last_seen, 0.6)
        self.assertIn("robot not seen", self.out)

    def test_lost_before_starting(self):
        self.hidden_from = 1
        self.assertIn("not starting", self.run_tool("walk_tour.py", "forward:8"))
        self.assertFalse(self.robot.log)

    def test_closed_terminal(self):
        for name in link.Robot.SIGNALS:
            with self.subTest(signal=name):
                self.robot.log.clear()
                self.robot.t = 1000.0
                self.p = [0.5, 0.5]
                self.at(3, lambda: os.kill(os.getpid(), name))
                self.assertEqual(self.run_tool("walk_tour.py", "forward:8"), "interrupted")
                self.assertEqual(self.robot.texts()[-2:], ["s", "/cmd?stop=1"])

    def test_stop_not_delivered(self):
        def no_network():
            self.robot.broken = ("stop",)
            os.kill(os.getpid(), signal.SIGTERM)

        self.at(3, no_network)
        self.run_tool("walk_tour.py", "forward:8")
        self.assertIn("STOP NOT CONFIRMED", self.out)

    def test_somebody_near(self):
        def hand():
            self.image = np.zeros((180, 320))
            self.image[:, :60] = 200

        self.at(3, hand)
        self.assertEqual(self.run_tool("walk_tour.py", "forward:8"), 1)
        self.assertIn("somebody is coming near", self.out)
        self.assertEqual(self.robot.texts()[-2], "/cmd?stop=1")
        self.assertFalse(self.robot.texts("r"), "after STOP it must not stand up again")

    def test_stop_from_the_phone(self):
        """While it walks, while it stands up, in the pause between two steps: nothing after it."""
        for seconds in (1.5, 2.5, 4.5, 6.2, 6.5):
            for tool, steps in (
                ("walk_tour.py", "up forward:3 left:3 forward:3"),
                ("test_drive.py", "up; g 0 1 3; g -1 0 3; p wag 2; g 0 1 3"),
            ):
                with self.subTest(tool=tool, seconds=seconds):
                    self.robot.__init__()
                    self.p = [0.5, 0.5]
                    self.at(seconds, self.robot.stop)
                    code = self.run_tool(tool, steps)
                    self.assertTrue(code)
                    self.assertIn("somebody else", self.out + str(code))
                    late = [m for t, m in self.robot.log if m[0] == "p" and t > seconds]
                    self.assertFalse(late)
                    late = [t for t, m in self.robot.log if m[0] == "g"]
                    self.assertTrue(not late or late[-1] < seconds + 2.5, late[-1:])
                    self.assertFalse(self.robot.body["motors_on"])

    def test_stop_from_the_phone_in_a_move(self):
        """During a move of test_drive.py that does not walk, down included."""
        for steps, seconds in (
            ("up; p wag 5; g 0 1 3", 4),
            ("up; g 0 1 3; p wag 6; p down 3", 9),
            ("up; g 0 1 3; p down 3; p up", 8),
        ):
            with self.subTest(steps=steps):
                self.robot.__init__()
                self.p = [0.5, 0.5]
                self.at(seconds, self.robot.stop)
                self.assertIn("somebody else", str(self.run_tool("test_drive.py", steps)))
                late = [m for t, m in self.robot.log if m[0] in "gp" and t > seconds]
                self.assertFalse(late)

    def test_own_stop_is_not_somebody_else(self):
        self.assertEqual(
            self.run_tool("test_drive.py", "up; g 0 1 2; s; g 0 1 2; p down 1"), 0, self.out
        )

    def test_stop_from_the_phone_in_a_long_step(self):
        self.at(4, self.robot.stop)
        self.assertEqual(self.run_tool("walk_tour.py", "forward:9"), 1)
        self.assertIn("somebody else", self.out)
        self.assertLess([t for t, m in self.robot.log if m[0] == "g"][-1], 5.5)
        self.assertFalse(self.robot.body["motors_on"])

    def test_a_shoe_is_not_the_robot(self):
        self.patch(walk_tour, "look", lambda: (self.image, [(0.5, 0.5, 100.0)]))
        self.assertEqual(self.run_tool("walk_tour.py", "forward:8"), 1)
        self.assertIn("it is not the robot", self.out)

    def test_a_shoe_is_noticed_in_short_steps_too(self):
        self.patch(walk_tour, "look", lambda: (self.image, [(0.5, 0.5, 100.0)]))
        self.assertEqual(self.run_tool("walk_tour.py", "up forward:2 left:2 backward:2"), 1)
        self.assertIn("it is not the robot", self.out)
        self.assertEqual({m for m in self.robot.texts() if m[0] == "g"}, {"g 0 1 0"})

    def test_first_walk(self):
        """Only a straight walk shows that what it follows is the robot."""
        self.assertIn("first walk", self.run_tool("walk_tour.py", "up left:2 forward:2"))
        for steps in ("up; g -1 0 2", "p spin 4", "p race 3; g 0 1 2"):
            self.assertIn("first walk", self.run_tool("test_drive.py", steps), steps)
        self.assertFalse(self.robot.log)

    def test_wrong_steps(self):
        for step in ("stand", "g 0 1", "g 0 1 0", "g 0 1 -3", "g 0 nan 2", "p wag x", "p", "x 3"):
            self.assertIn("wrong step", str(self.run_tool("test_drive.py", step)), step)
        self.assertEqual(self.run_tool("walk_tour.py", "forwrd:3")[:9], "the moves")
        self.assertFalse(self.robot.log)

    def test_drive_example(self):
        self.assertEqual(
            self.run_tool("test_drive.py", "up; m 1; g 0 1 1; p wag 2; p down 1"), 0, self.out
        )
        sent = [m for m in self.robot.texts() if m[0] != "/"]
        self.assertEqual(sent[:2], ["p up", "m 1"])
        self.assertEqual(sent[-3:], ["r", "p wag", "p down"])

    def test_look_at_a_picture(self):
        """The real function, on a file: only a recent picture counts."""
        mock.patch.stopall()
        with tempfile.TemporaryDirectory() as folder:
            live = os.path.join(folder, "live.jpg")
            image = np.full((720, 1280, 3), 120, np.uint8)
            image[340:440, 600:720] = 10
            image[:150, 700:1000] = 10  # furniture: bigger, but cut by the edge
            walk_tour.cv2.imwrite(live, image)
            with mock.patch.object(walk_tour, "LIVE", live):
                x, y, _ = walk_tour.look()[1][0]
                self.assertAlmostEqual(x, 660 / 1280, delta=0.02)
                self.assertAlmostEqual(y, 390 / 720, delta=0.02)
                old = time.time() - 1
                os.utime(live, (old, old))
                self.assertEqual(walk_tour.look(), (None, None))
                os.remove(live)
                self.assertEqual(walk_tour.look(), (None, None))


class Commands(ToolTest):
    def test_down_is_a_ramp_of_the_robot(self):
        self.assertEqual(self.run_tool("network_moves.py", "down"), 0)
        self.assertFalse(self.robot.texts("/cmd?motor"), "it made the legs jump")
        self.assertEqual(self.robot.texts("/cmd"), ["/cmd?pose=down"])
        self.assertGreater(self.robot.t - 1000, 1.6, "it must wait until it sits")

    def test_robot_refuses(self):
        def refuse(address, timeout=0):
            raise urllib.error.HTTPError(address, 409, "", {}, io.BytesIO(b"it has fallen"))

        self.patch(urllib.request, "urlopen", refuse)
        self.assertIn("it has fallen", self.run_tool("network_moves.py", "up"))
        with mock.patch.object(os.path, "isfile", lambda path: True):
            self.assertIn("it has fallen", self.run_tool("update.py"))

    def test_dance_warns(self):
        self.run_tool("network_moves.py", "dance")
        self.assertIn('"stop" ends it', self.out)

    def test_stop_not_confirmed(self):
        self.robot.broken = ("stop",)
        self.assertEqual(self.run_tool("network_moves.py", "stop"), 1)
        self.assertIn("STOP NOT CONFIRMED", self.out)

    def test_screen_photos_never_leave_it_running(self):
        self.robot.broken = ("screen",)
        with tempfile.TemporaryDirectory() as folder, self.assertRaises(OSError):
            self.run_tool("screen_photos.py", os.path.join(folder, "a.png"), "race:1")
        self.assertEqual(self.robot.texts()[-2:], ["s", "/cmd?stop=1"])

    def test_safety_programs_notice_a_robot_that_does_not_stop(self):
        now = self.robot.now
        self.robot.now = lambda: now() or "drive"
        self.assertIn("still moving", str(self.run_tool("test_safety.py")))
        self.assertEqual(self.robot.texts()[-2:], ["s", "/cmd?stop=1"])

    def test_safety_programs_pass_a_good_robot(self):
        self.robot.delay = 35
        for name in ("test_safety.py", "test_safety_more.py"):
            self.assertEqual(self.run_tool(name), 0, self.out)
        self.assertEqual(self.robot.delay, 35, "the setting was not put back")

    def test_low_power_keeps_the_battery_estimate(self):
        self.robot.body.update(mhz=240, low_power=True, wh_used=3)
        self.run_tool("test_low_power.py")
        self.assertIn("awake after", self.out)
        self.assertFalse([m for m in self.robot.texts() if m[0] == "c"])


class Update(ToolTest):
    def setUp(self):
        super().setUp()
        self.patch(os.path, "isfile", lambda path: True)
        self.answer = dict(stdout="updated, restarting\n200", stderr="", returncode=0)
        self.curl = []
        self.restarts = True

        def run(args, input, **k):
            self.curl.append((args, input))
            if self.restarts:
                self.robot.uptime = 1
            return SimpleNamespace(**self.answer)

        self.patch(subprocess, "run", run)

    def test_done(self):
        self.assertEqual(self.run_tool("update.py"), 0, self.out)
        self.assertIn("back: 10.0.0.9", self.out)
        ((args, settings),) = self.curl
        self.assertEqual(settings, 'user = "sesame:ota\\"pass\\\\word1"\n')
        self.assertNotIn("word1", " ".join(args) + self.out)

    def test_motors_on(self):
        self.robot.start = lambda command: None  # it does not sit down
        for body in ({"motors_on": True}, {}):
            self.robot.body = body
            self.assertIn("still on", self.run_tool("update.py"))
        self.assertFalse(self.curl)

    def test_no_program(self):
        self.patch(os.path, "isfile", lambda path: False)
        self.assertIn("compile it first", self.run_tool("update.py"))
        self.assertFalse(self.robot.log, "the robot must not move for nothing")

    def test_refused(self):
        for change in (
            dict(returncode=56),
            dict(stdout="updated, restarting\n500"),
            dict(stdout="NOT updated\n500"),
            dict(stdout="\n401"),
        ):
            answer = {**self.answer, **change}
            with mock.patch.dict(self.answer, answer):
                self.assertIn("NOT updated", self.run_tool("update.py", "now"))

    def test_old_program_still_running(self):
        self.restarts = False
        self.assertIn("did not come back", self.run_tool("update.py", "now"))


class FakeBoard(ToolTest):
    """A board on the USB cable. replies: what it answers to each line."""

    def setUp(self):
        super().setUp()
        self.written = []
        self.replies = lambda line: b""
        self.waiting = b""
        self.boards = ["/dev/serial/by-id/usb-Espressif_1"]
        self.opened = []
        self.psk = "wifi-password-9"
        self.kind = "wpa-psk"
        self.short = 0

        def write(fd, data):
            self.written.append(data)
            self.waiting += self.replies(data)
            return len(data) - self.short

        def read(fd, n):
            data, self.waiting = self.waiting, b""
            return data

        def ready(fds, *a):
            self.robot.sleep(a[-1])
            return (fds if self.waiting else [], [], [])

        import glob
        import select

        for where, name, value in (
            (glob, "glob", lambda pattern: self.boards),
            (os, "access", lambda *a: True),
            (os, "open", lambda path, *a: self.opened.append(path) or 9),
            (os, "write", write),
            (os, "read", read),
            (select, "select", ready),
            (termios, "tcgetattr", lambda fd: [0] * 7),
            (termios, "tcsetattr", lambda *a: None),
            (termios, "tcflush", lambda *a: None),
            (termios, "tcdrain", lambda *a: None),
        ):
            self.patch(where, name, value)

        def nmcli(args, **k):
            field = args[3].split(".")[1]
            answer = {"ssid": "My:Home", "psk": self.psk, "key-mgmt": self.kind}[field]
            return SimpleNamespace(stdout=answer + "\n")

        self.patch(subprocess, "run", nmcli)


class Usb(FakeBoard):
    """setup_wifi.py and turn_motors.py."""

    def setup_wifi(self, reply):
        self.replies = lambda line: reply
        return self.run_tool("setup_wifi.py")

    def test_saved(self):
        self.assertEqual(self.setup_wifi(b"boot\r\nhome saved, restarting\r\n"), 0)
        self.assertEqual(self.written, [b'@home\tMy:Home\twifi-password-9\tota"pass\\word1\n'])
        self.assertEqual(self.opened, self.boards)

    def test_password_that_cannot_be_read(self):
        self.psk = ""
        self.assertIn("does not give", self.setup_wifi(b"home saved, restarting\r\n"))
        self.assertFalse(self.written)

    def test_open_network(self):
        self.psk = self.kind = ""
        self.assertEqual(self.setup_wifi(b"home saved, restarting\r\n"), 0)
        self.assertEqual(self.written[0].split(b"\t")[2], b"")

    def test_not_saved(self):
        self.assertEqual(self.setup_wifi(b"home NOT saved\r\n"), 1)
        self.assertEqual(self.setup_wifi(b"invalid @home line\r\n"), 1)
        self.assertEqual(self.setup_wifi(b"busy: send stop first\r\n"), 1)
        self.assertIn("busy", self.out)
        self.assertIn("NOT confirmed", self.setup_wifi(b""))
        self.assertIn("NOT confirmed", self.setup_wifi(b"home sav"))
        self.short = 4
        self.assertIn("NOT saved", self.setup_wifi(b"home saved, restarting\r\n"))

    def test_never_prints_an_echo(self):
        code = self.setup_wifi(b'@home\tMy:Home\twifi-pass\r\nword-9 ota"pass\r\n')
        for piece in ("My:Home", "wifi", "word", "ota"):
            self.assertNotIn(piece, self.out + str(code))

    def test_which_board(self):
        for boards in ([], ["a-Espressif", "b-Espressif"]):
            self.boards = boards
            self.assertIn("SESAME_TTY", self.setup_wifi(b"home saved, restarting\r\n"))
        self.assertFalse(self.written)
        with mock.patch.dict(os.environ, SESAME_TTY="/dev/ttyACM7"):
            self.assertEqual(self.setup_wifi(b"home saved, restarting\r\n"), 0)
        self.assertEqual(self.opened, ["/dev/ttyACM7"])

    def test_no_permission(self):
        """One sentence that says what to do, whatever sudo does."""
        self.patch(os, "access", lambda *a: False)

        def no_sudo(*a, **k):
            raise FileNotFoundError("sudo")

        def asks_password(args, **k):
            raise subprocess.CalledProcessError(1, args)

        for run in (no_sudo, asks_password):
            self.patch(subprocess, "run", run)
            self.assertIn("usermod -aG dialout", self.run_tool("turn_motors.py", "1", "L1"))
        self.assertFalse(self.opened)

    def angles(self):
        return [line.decode().strip() for line in self.written]

    def test_motors(self):
        self.replies = lambda line: b"Servo %s set to %s\r\n" % tuple(line.split())
        self.assertEqual(self.run_tool("turn_motors.py", "0.05", "L1", "R3"), 0, self.out)
        self.assertEqual(self.angles()[:5], ["2 60", "2 120", "2 60", "2 120", "2 90"])

    def test_answer_of_another_motor(self):
        self.replies = lambda line: b"Servo 0 set to %s\r\n" % line.split()[-1]
        self.assertIn("not confirmed", self.run_tool("turn_motors.py", "1", "L1"))
        self.assertEqual(self.angles(), ["2 60", "stop"])

    def test_motors_cable_out(self):
        def reply(line):
            raise OSError("no cable")

        self.replies = reply
        with self.assertRaises(OSError):
            self.run_tool("turn_motors.py", "1", "L1")
        self.assertIn("STOP NOT SENT", self.captured.getvalue())

    def test_motors_interrupted(self):
        def reply(line):
            if line == b"2 120\n":
                os.kill(os.getpid(), signal.SIGINT)
            return b"" if b"stop" in line else b"Servo %s set to %s\r\n" % tuple(line.split())

        self.replies = reply
        self.assertEqual(self.run_tool("turn_motors.py", "1", "L1"), "interrupted")
        self.assertEqual(self.angles(), ["2 60", "2 120", "stop"], "STOP must not move a motor")


class Waves(ToolTest):
    def setUp(self):
        super().setUp()
        self.on = False
        self.n = 0
        self.can_listen = True
        self.asked = []
        self.pings = []
        self.programs = ("ping", "ffplay")

        def read(ip, query, timeout=4):
            self.asked.append(query)
            if query == "?on=1":
                self.on = self.can_listen
                return b"on, slots 3000" if self.on else b"out of memory"
            if query == "?off=1":
                self.on = False
                return b"off"
            if not query:
                return b'{"on":%s,"samples":%d}' % (b"true" if self.on else b"false", self.n)
            start = int(query.split("=")[1])
            samples = np.zeros(max(0, self.n - start), wifi_waves.PACKET)
            samples["n"] = np.arange(start, start + len(samples))
            return samples.tobytes()

        def program(args, **k):
            if args[0] not in self.programs:
                raise FileNotFoundError(args[0])
            self.pings.append(args[0])
            return SimpleNamespace(terminate=lambda: self.pings.remove(args[0]))

        self.patch(wifi_waves, "read", read)
        self.patch(subprocess, "Popen", program)

    def test_listener(self):
        listener = wifi_waves.Listener("x")
        self.n = 100
        self.assertEqual(len(listener.new_packets()), 100)
        listener.turn_on_again()  # it was on: the same samples must not come twice
        self.assertEqual(len(listener.new_packets()), 0)
        self.on, self.n = False, 0
        listener.turn_on_again()
        self.assertTrue(self.on)
        self.assertEqual(listener.next, 0)
        listener.close()
        self.assertFalse(self.on)
        self.assertFalse(self.pings)

    def test_cannot_listen(self):
        self.can_listen = False
        with self.assertRaises(SystemExit):
            wifi_waves.Listener("x")
        self.assertFalse(self.pings)

    def test_no_ping(self):
        self.programs = ()
        with self.assertRaises(FileNotFoundError):
            wifi_waves.Listener("x")
        self.assertFalse(self.on, "the robot would never go to low power")

    def test_killed(self):
        """With kill, or with the terminal closed, close() runs as with Ctrl+C, at any moment."""
        read = wifi_waves.read
        for name in (signal.SIGTERM, signal.SIGHUP):
            with self.subTest(name=name):
                self.patch(wifi_waves, "read", read)
                listener = wifi_waves.Listener("x")
                with self.assertRaises(SystemExit):
                    os.kill(os.getpid(), name)
                listener.close()

                def killed_here(ip, query, timeout=4):
                    if not query:
                        os.kill(os.getpid(), name)
                    return read(ip, query, timeout)

                self.patch(wifi_waves, "read", killed_here)
                with self.assertRaises(SystemExit):
                    wifi_waves.Listener("x")
                self.assertFalse(self.on)
                self.assertFalse(self.pings)

    def test_robot_silent_after_it_was_turned_on(self):
        """Its answer is lost: it may be listening all the same."""
        read = wifi_waves.read

        def lost(ip, query, timeout=4):
            answer = read(ip, query, timeout)
            if query == "?on=1":
                raise TimeoutError
            return answer

        self.patch(wifi_waves, "read", lost)
        with self.assertRaises(TimeoutError):
            wifi_waves.Listener("x")
        self.assertFalse(self.on)

    def test_no_window(self):
        self.programs = ("ping",)
        with self.assertRaises(FileNotFoundError):
            self.run_tool("wifi_waves_live.py", "1")
        self.assertFalse(self.asked)
        self.assertFalse(self.pings)


class WebcamScript(unittest.TestCase):
    def setUp(self):
        folder = tempfile.TemporaryDirectory()
        self.addCleanup(folder.cleanup)
        self.home = folder.name
        self.video = os.path.join(self.home, ".cache/sesame-navigation/video")
        os.makedirs(self.video)

    def run_script(self, *args):
        return subprocess.run(
            ["bash", os.path.join(HERE, "..", "navigation", "webcam.sh"), *args],
            env={**os.environ, "HOME": self.home},
            capture_output=True,
        ).returncode

    def file(self, name, age):
        path = os.path.join(self.video, name)
        open(path, "w").close()
        os.utime(path, (time.time() - age, time.time() - age))

    def test_photo(self):
        good, bad = os.path.join(self.home, "a.jpg"), os.path.join(self.home, "none", "a.jpg")
        self.assertNotEqual(self.run_script("photo", good), 0)
        self.file("live.jpg", 10)
        self.assertNotEqual(self.run_script("photo", good), 0)
        self.file("live.jpg", 0)
        self.assertEqual(self.run_script("photo", good), 0)
        self.assertNotEqual(self.run_script("photo", bad), 0)

    def test_clip_never_takes_old_video(self):
        self.file("s001.ts", 3600)
        self.assertNotEqual(self.run_script("clip", "10", os.path.join(self.home, "c")), 0)
        with open(os.path.join(self.video, "list.txt")) as f:
            self.assertEqual(f.read(), "")
        self.assertNotEqual(self.run_script("clip", "ten", "c"), 0)


if __name__ == "__main__":
    unittest.main()
