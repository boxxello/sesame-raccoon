#!/usr/bin/env python3
"""Tests of the automatic guide, without robot, webcam or network.

    python3 test_navigator.py            all of them, about a minute
    python3 test_navigator.py Stop       only one group

The robot, the webcam and the clock are simulated (navigation/simulated_robot.py) on a drawn floor.
"""

import copy
import os
import sys
import tempfile
import threading
import unittest
from types import SimpleNamespace

# the tests write their memory and pictures here, not in the folder of the real guide
HOME = tempfile.TemporaryDirectory()
os.environ["HOME"] = HOME.name
os.environ["SESAME_IP"] = "robot.invalid"
HERE = os.path.dirname(os.path.abspath(__file__))
sys.path.insert(0, os.path.join(HERE, "..", "navigation"))
import cv2
import floor
import floor_map
import navigator as N
import numpy as np
import page
import people
from robot_map import RobotMap
from simulated_robot import Simulation

REAL_GRAB, REAL_TIME = floor_map.grab, floor_map.time


def drawn_floor(tile=1.0):
    """Tiles with dark joints, seen as the webcam sees them. Their side is in squares of 40 cm."""
    tiles = np.array([[0, 0], [2, 0], [0, 2], [2, 2]], np.float32)
    seen = np.array([[327, 523], [927, 412], [166, 122], [650, 121]], np.float32)
    H = cv2.getPerspectiveTransform(tiles, seen)
    image = np.full((720, 1280, 3), (92, 98, 104), np.uint8)
    for i in np.arange(-4, 8.01, tile):
        for line in ([[i, -4], [i, 8]], [[-4, i], [8, i]]):
            a, b = cv2.perspectiveTransform(np.array([line], np.float32), H)[0]
            cv2.line(image, tuple(map(int, a)), tuple(map(int, b)), (74, 79, 84), 3)
    return cv2.GaussianBlur(image, (0, 0), 1)


FLOOR = drawn_floor()
floor_map.grab = lambda: FLOOR
MAP = floor_map.FloorMap(1)  # the same for every test: finding the joints takes a second
N.FloorMap = lambda: copy.copy(MAP)


class Trip(unittest.TestCase):
    """A simulated robot sitting in the middle, looking to the right."""

    start = (0.0, 0.0)
    facing = 0.0
    goal = (1.0, 0.0)

    def setUp(self):
        self.sim = Simulation(6, FLOOR)
        self.nav = self.sim.nav
        self.sim.place(self.start, self.facing)
        self.sim.sent.clear()
        self.t0 = self.sim.t

    def at(self, seconds, f):
        """Runs f once, `seconds` after the start, in the middle of whatever is going on."""
        move, done = self.sim.robot.move, []

        def moved(dt, t):
            move(dt, t)
            if not done and t - self.t0 >= seconds:
                done.append(1)
                f()

        self.sim.robot.move = moved

    def messages(self, since=0.0, kinds="gprs"):
        return [
            (round(t - self.t0, 2), m)
            for t, m in self.sim.sent
            if m[0] in kinds and t - self.t0 >= since
        ]


class RobotsMap(unittest.TestCase):
    """The corrections and the obstacles for the map on the robot's page. Tiles of 40 cm."""

    def setUp(self):
        self.sent = []
        self.map = RobotMap(lambda m: self.sent.append(m))
        self.map.sent = {}  # no obstacles left from before

    def news(self, x, y, direction, sure=1, start=1, t=0.0):
        news = f"drive|-55|1|2|-1|0.00|0|0|1|0|3|{x:.0f}|{y:.0f}|{direction:.0f}|{sure}|{start}|1"
        self.map.hear(news, t)

    def test_start_and_corrections(self):
        self.map.update((2, 2), 90, [], 0)
        self.assertFalse(self.sent, "before the first news it knows nothing")
        self.map.hear("|-55|1|2|-1|0.00|0|0|1|0|3", 0)  # a robot program without the map
        self.map.update((2, 2), 90, [], 1)
        self.assertIsNone(self.map.start)
        self.news(0, 0, 0, t=1)
        self.map.update((2, 2), 90, [], 2)  # looks down on the plan: its right is on the left
        self.assertFalse(self.sent, "they agree")
        self.news(0, 40, 0, t=4)
        self.map.update((2, 3), 90, [], 4)
        self.assertFalse(self.sent, "it walked as much as it believes")
        self.map.update((1.5, 3), None, [], 6)
        self.assertEqual(self.sent, ["x 20 40 0 1"], "it is more to its right")

    def test_the_picture_is_old(self):
        """While it walks the webcam is late: that is not an error."""
        self.news(0, 0, 0, t=0)
        self.map.update((2, 2), 0, [], 0)
        for i in range(1, 40):
            self.news(0, 5 * i, 0, t=i / 4)
        self.map.update((2 + 20 * 9.45 / 40, 2), 0, [], 9.45)
        self.assertFalse(self.sent)

    def test_starts_in_the_middle_of_a_walk(self):
        self.news(40, 80, 90)  # it looks to the left of its start
        self.map.update((5, 5), 0, [], 0)
        self.assertFalse(self.sent)
        np.testing.assert_allclose(self.map.to_map((5, 5)), (40, 80), atol=1e-6)
        np.testing.assert_allclose(self.map.to_map((6, 5)), (0, 80), atol=1e-6)

    def test_not_too_often_new_start_and_fall(self):
        self.news(0, 0, 0)
        self.map.update((2, 2), 0, [], 0)
        for t in (1.1, 1.5, 1.9):
            self.map.update((3, 2), 0, [], t)
        self.assertEqual(self.sent, ["x 0 40 0 1"])
        self.news(0, 0, 0, start=2, t=4)
        self.map.update((3, 2), 0, [], 5)
        self.assertEqual(len(self.sent), 1, "a new start: that is the zero now")
        self.news(0, 0, 0, sure=0, start=2, t=6)
        self.map.update((3, 2), None, [], 7)
        self.assertEqual(
            len(self.sent), 1, "after a fall it waits until it knows where the robot looks"
        )
        self.map.update((3, 3), 90, [], 9)
        self.assertEqual(
            self.sent[1:], ["x 40 0 -90 2"], "put upright one tile to the right, turned"
        )
        self.news(10, 10, 0, sure=0, start=3, t=10)
        self.map.update((3, 2), 0, [], 11)
        self.assertEqual(self.map.start[0], 2, "a new start after a fall: it does not guess")

    def test_a_gyroscope_that_drifts(self):
        """As measured: 40 degrees a minute, a body that slips to the left and walks a little faster."""

        def lap(corrected, drift):
            rng = np.random.default_rng(3)
            self.sent.clear()
            self.map = RobotMap(lambda m: self.sent.append(m))
            self.map.sent = {}
            real, own, a, b = (
                np.zeros(2),
                np.zeros(2),
                0.0,
                0.0,
            )  # a: where it looks, b: as it believes
            pictures, worst = [], 0.0
            for i in range(1200):  # 60 s, 9 m, with four curves
                t, turning = i / 20, i % 300 > 270
                rate = 60 if turning else 0
                a += rate / 20
                b += (rate + drift) / 20
                for p, direction, speed in ((real, a + 5, 16.5), (own, b, 15.3)):
                    w = np.radians(direction)
                    p += np.array([-np.sin(w), np.cos(w)]) * speed / 20 * (not turning)
                pictures.append((t, real + rng.normal(0, 1.5, 2)))
                if i % 5 == 0:
                    self.news(*own, (b + 180) % 360 - 180, t=t)
                if i % 8 == 0 and i > 8 and corrected:
                    late, p = pictures[-7]
                    before = len(self.sent)
                    # webcam plan: the start at (4, 4), ahead = right on the picture, its right = down
                    self.map.update((4 + p[1] / 40, 4 + p[0] / 40), 0, [], late)
                    if len(self.sent) > before:
                        x, y, turn = map(float, self.sent[-1].split()[1:4])
                        own[:] = x, y
                        b += turn
                if i > 100:
                    worst = max(worst, np.hypot(*(real - own)))
            return worst

        for drift in (-0.65, 0.65):
            alone, helped = lap(False, drift), lap(True, drift)
            self.assertGreater(alone, 40, "the test is too easy")
            self.assertLess(helped, 16)
            self.assertLess(len(self.sent), 45, "too many corrections")

    def test_obstacles_of_a_program_that_has_ended(self):
        self.map = RobotMap(lambda m: self.sent.append(m))
        self.news(0, 0, 0)
        self.map.update((2, 2), 0, [((3, 2), 0.5)], 0)
        left = [f"q {n} 0 0 0 1" for n in range(1, 24)]
        self.assertEqual(self.sent, ["q 0 0 40 20 1", *left])

    def test_far_from_where_it_believes(self):
        """Carried by hand it is corrected; something else seen for a moment is not the robot."""
        self.news(0, 0, 0)
        self.map.update((2, 2), 0, [], 0)
        self.sent.clear()
        for t, x in ((2, 6), (4, 6), (6, 2), (8, 6), (10, 6)):
            self.map.update((x, 2), 0, [], t)
        self.assertFalse(self.sent, "never three looks in a row")
        self.map.update((6, 2), 0, [], 12)
        self.assertEqual(self.sent, ["x 0 160 0 1"])

    def test_pushed_sideways_is_not_a_turn(self):
        self.news(0, 0, 0)
        self.map.update((2, 2), 0, [], 0)
        self.sent.clear()
        for i in range(1, 7):
            self.news(0, 12 * i, 0, t=2 * i)
            self.map.update((2 + 12 * i / 40, 2), 0, [], 2 * i)
        self.assertFalse(self.sent, "they agree")
        self.map.update((2 + 72 / 40, 2 + 30 / 40), 0, [], 14)  # a hand has moved it to its right
        self.assertEqual(self.sent, ["x 30 72 0 1"])

    def test_start_from_here_after_a_drift(self):
        """The guide's facing can be wrong by 30 degrees when nobody has driven from the PC."""
        self.news(0, 0, 0)
        self.map.update((2, 2), 0, [], 0)
        self.news(0, 0, 90, t=2)  # it has turned to its left: up on the plan
        self.news(0, 0, 0, start=2, t=3)
        self.map.update((2, 2), -60, [], 4)
        np.testing.assert_allclose(self.map.to_map((2, 1)), (0, 40), atol=1e-6)
        self.news(0, 0, 0, start=700, t=6)  # switched off and on: nobody knows how it has turned
        self.map.update((2, 2), 0, [], 7)
        np.testing.assert_allclose(self.map.to_map((3, 2)), (0, 40), atol=1e-6)

    def test_the_direction_is_a_difference(self):
        """It turns while the message travels: only the lost degrees are sent."""
        self.news(0, 0, 0)
        self.map.update((2, 2), 0, [], 0)
        self.sent.clear()
        self.news(0, 80, 40, t=3)  # it has walked straight, and now it turns
        a = np.radians(20)  # but it went 20 degrees to the left of what it believes
        self.map.update((2 + 2 * np.cos(a), 2 - 2 * np.sin(a)), None, [], 3)
        self.assertEqual(self.sent[0].split()[3], "20")

    def test_obstacles_keep_their_number(self):
        self.news(0, 0, 0)
        box, ball = ((3, 2), 0.5), ((2, 3), 0.2)
        self.map.update((2, 2), 0, [ball, box], 0)
        self.assertEqual(self.sent, ["q 0 0 40 20 1", "q 1 40 0 8 1"])
        self.sent.clear()
        self.map.update((2, 2), 0, [box, ((2.03, 3), 0.2)], 2)
        self.assertFalse(self.sent, "nothing has changed")
        self.map.update((2, 2), 0, [ball], 4)
        self.assertEqual(self.sent, ["q 0 0 0 0 1"], "taken away")
        self.sent.clear()
        self.map.update((2, 2), 0, [ball] + [((5 + i, 5), 0.3) for i in range(30)], 6)
        self.assertEqual(len(self.sent), 24, "as many as the robot can hold")
        self.assertTrue(all(int(m.split()[1]) < 24 for m in self.sent))


class Walk(Trip):
    def test_arrives_and_stays_up(self):
        self.assertTrue(self.nav.go(self.goal), self.nav.msg)
        self.sim.sleep(2)
        self.assertLess(np.hypot(*(self.sim.robot.p - self.goal)), 0.15)
        self.assertEqual(self.messages()[-1][1], "r")
        self.assertFalse(self.messages(kinds="s"), "a normal trip must not cut the motors")

    def test_already_there_does_not_move(self):
        self.nav.look()
        self.assertTrue(self.nav.go(self.nav.pos))
        self.assertFalse(self.messages())

    def test_small_corrections_are_felt(self):
        """The robot takes a steering below 0.12, after its dead zone, for a straight walk."""
        self.sim.place(self.start, 40)
        self.assertTrue(self.nav.go(self.goal), self.nav.msg)
        sticks = [m.split()[1:3] for _, m in self.messages(kinds="g")]
        steering = {abs(float(x)) for x, y in sticks if float(y) == 1} - {0}
        self.assertTrue(steering)
        zone = 0.25  # drive.h, steer(): 0.1 + 0.15 * |y|
        self.assertGreater((min(steering) - zone) / (1 - zone), 0.12)

    def test_slides_away_while_stopping(self):
        """It says "arrived" only for the place where it really stands."""
        release, moved = self.nav.release, []

        def pushed():
            if self.nav.msg == "on the way" and self.nav.stick and not moved:
                moved.append(1)
                self.sim.robot.p = self.sim.robot.p + [0, 0.2]
            release()

        self.nav.release = pushed
        self.assertTrue(self.nav.go(self.goal), self.nav.msg)
        self.assertTrue(moved)
        self.assertLess(np.hypot(*(self.sim.robot.p - self.goal)), 0.15)

    def two_things(self):
        """A box next to the robot, nearer to the webcam, there since the program started."""
        x, y = self.nav.map.to_image((1.0, 0.45)).astype(int)
        self.sim.background = self.sim.background.copy()
        self.sim.background[y - 60 : y + 30, x - 60 : x + 60] = (40, 60, 160)
        self.nav.forget()
        self.nav.learn_fixed()
        self.sim.sent.clear()
        self.goal = (1.4, -0.6)

    def test_which_one_is_the_robot(self):
        """It never guesses: it does not even stand up until the user clicks on the robot."""
        self.two_things()
        self.assertFalse(self.nav.go(self.goal))
        self.assertIn("click on the robot", self.nav.msg)
        self.nav.choose((3, 3))  # on the floor
        self.assertFalse(self.nav.go(self.goal))
        self.assertFalse(self.messages(kinds="gp"))
        self.nav.choose(self.sim.robot.p)
        self.assertTrue(self.nav.go(self.goal), self.nav.msg)
        self.assertLess(np.hypot(*(self.sim.robot.p - self.goal)), 0.15)

    def test_the_other_thing_goes_away(self):
        self.two_things()
        self.nav.look()
        self.assertFalse(self.nav.sure)
        self.sim.background = FLOOR
        self.nav.look()
        self.assertTrue(self.nav.sure)
        self.assertLess(np.hypot(*(self.nav.pos - self.sim.robot.p)), 0.2)

    def test_robot_where_it_was_when_the_program_ended(self):
        self.two_things()
        self.sim.background, two = FLOOR, self.sim.background
        self.nav.look()
        box = [int(k) for k in self.nav.box]
        self.sim.background = two
        self.nav.forget()
        self.nav.expected = box
        self.nav.look()
        self.assertTrue(self.nav.sure)
        self.assertLess(np.hypot(*(self.nav.pos - self.sim.robot.p)), 0.2)

    def test_no_way_back_before_it_has_moved(self):
        """The user shows the wrong thing and the real robot comes near it."""
        self.two_things()
        self.sim.place((0.2, 0.4), 0)  # it looks towards the box
        self.nav.choose((1.0, 0.4))
        self.assertTrue(self.nav.sure)
        self.assertFalse(self.nav.go(self.goal))
        self.assertIn("not the robot", self.nav.msg)
        self.assertEqual({m[:11] for _, m in self.messages(kinds="g")}, {"g 0.00 1.00"})

    def test_robot_that_cannot_move(self):
        self.sim.robot.up = -1e9  # its motors are on, but it never gets up
        self.assertFalse(self.nav.go(self.goal))
        walked = self.messages(kinds="g")
        self.assertLess(walked[-1][0] - walked[0][0], 3.2)
        self.assertIsNone(self.nav.box, "a thing that does not move is not the robot")


class OutOfSight(Trip):
    def hide(self, seconds):
        """From then on the webcam sees the empty floor. The answer says when it last saw the robot."""
        render, last = self.sim.render, [self.t0]

        def hidden():
            if self.sim.t - self.t0 < seconds:
                last[0] = self.sim.t
                return render()
            here, self.sim.map = self.sim.map, None
            image = render()
            self.sim.map = here
            return image

        self.sim.render = hidden
        return last

    def test_no_stick_without_seeing(self):
        for seconds in (0, 1, 3, 4.2, 6):
            with self.subTest(hidden_after=seconds):
                self.setUp()
                last = self.hide(seconds)
                self.assertFalse(self.nav.go(self.goal))
                self.sim.sleep(3)
                late = [m for m in self.messages(kinds="gp") if m[0] > last[0] - self.t0 + 0.6]
                self.assertFalse(late)
                self.assertIn("do not see the robot", self.nav.msg)

    def test_never_seen(self):
        self.sim.place((0, 30), 0)
        self.assertFalse(self.nav.go(self.goal))
        self.assertFalse(self.messages())

    def test_webcam_stops(self):
        def stops():
            def no_pictures():
                self.sim.sleep(2)
                raise N.Halt("the webcam gives no pictures")

            N.grab = no_pictures

        self.at(6, stops)
        self.assertFalse(self.nav.go(self.goal))
        self.assertLess(self.messages(kinds="g")[-1][0], 6.7)

    def test_old_pictures(self):
        """A slow PC: the half second of the stick counts from when the picture was taken."""
        self.nav.trip, self.nav.end = self.nav.new_order(), self.sim.t + 60
        self.addCleanup(setattr, floor_map, "age", 0.0)
        floor_map.age = 0.4
        self.nav.look()
        self.nav.drive((0, 1))
        self.assertAlmostEqual(self.nav.expires - self.sim.t, 0.1, delta=0.01)

    def test_program_stuck(self):
        """The stick is good for half a second, also if nobody takes it back."""
        self.nav.trip, self.nav.end = self.nav.new_order(), self.sim.t + 60
        self.nav.look()
        self.nav.drive((0, 1))
        self.sim.sleep(4)
        self.assertLess(self.messages(kinds="g")[-1][0], 0.85)
        self.assertEqual(self.messages()[-1][1], "r")


class Edge(Trip):
    """The robot starts cut by the lower edge of the picture."""

    start = (0.2, 0.0)

    def setUp(self):
        super().setUp()
        for y in np.arange(0, 3, 0.02):  # the first place where a third of it is missing
            self.sim.place((0.3, y), self.facing)
            self.nav.forget()
            self.nav.look()
            if self.nav.box and self.nav.edges()[1] and self.nav.box[3] < 0.75 * self.nav.box[2]:
                break
        self.sim.sent.clear()
        self.t0 = self.sim.t

    def steps(self):
        """Runs of equal sticks: (seconds, stick)."""
        runs = []
        for t, m in self.messages(kinds="g"):
            if runs and runs[-1][2] == m and t - runs[-1][1] < 0.3:
                runs[-1][1] = t
            else:
                runs.append([t, t, m])
        return [(round(b - a, 2), m) for a, b, m in runs]

    def test_one_step_and_then_words(self):
        """Along the edge the step does not help: it stops and says what to do."""
        self.assertFalse(self.nav.go((0, 0)))
        self.assertEqual(len(self.steps()), 1, self.steps())
        self.assertLessEqual(self.steps()[0][0], 1.0)
        self.assertIn("middle of the picture", self.nav.msg)

    def test_step_inside(self):
        self.sim.place(self.sim.robot.p, -90)
        ok = self.nav.go((0, 0))
        self.assertLessEqual(self.steps()[0][0], 1.0)
        self.assertEqual(self.steps()[0][1], "g 0.00 0.70 0")
        self.assertTrue(ok or "middle of the picture" in self.nav.msg, self.nav.msg)

    def test_step_outside(self):
        """It looks out of the picture: one step makes it worse. No walking back, only words."""
        self.sim.place(self.sim.robot.p, 90)
        self.assertFalse(self.nav.go((0, 0)))
        self.assertEqual([m for _, m in self.steps()], ["g 0.00 0.70 0"])
        self.assertLessEqual(self.steps()[0][0], 1.0)
        self.assertIn("middle of the picture", self.nav.msg)


class Stop(Trip):
    def silent_after_stop(self):
        self.sim.sleep(3)
        after = self.messages()
        cut = next(i for i, m in enumerate(after) if m[1] == "s")
        self.assertEqual({m for _, m in after[cut:]}, {"s"}, after[cut:])

    def test_stop_in_every_phase(self):
        for seconds in (0.1, 1.0, 2.5, 5.0, 7.0):  # looking, standing up, first steps, walking
            with self.subTest(seconds=seconds):
                self.setUp()
                self.at(seconds, self.nav.stop)
                self.assertFalse(self.nav.go(self.goal))
                self.assertEqual(self.nav.msg, "stopped: STOP")
                self.silent_after_stop()

    def test_stop_before_the_trip_starts(self):
        trip = self.nav.new_order()
        self.nav.stop()
        self.assertFalse(self.nav.go(self.goal, trip))
        self.silent_after_stop()

    def test_new_click_ends_the_trip(self):
        self.at(6, self.nav.new_order)
        self.assertFalse(self.nav.go(self.goal))
        self.assertEqual(self.messages()[-1][1], "r")

    def test_stop_while_the_stick_is_being_sent(self):
        """Real threads: STOP arrives when the stick was already picked up to be sent."""
        send, stops = self.nav.send, []

        def slow(m):
            if m[0] == "g" and not stops:
                stops.append(threading.Thread(target=self.nav.stop))
                stops[0].start()
                stops[0].join(0.3)
            return send(m)

        self.nav.send = slow
        self.nav.new_order()
        self.nav.stick, self.nav.expires = (0, 1), 1e9
        self.nav.talk_once()
        stops[0].join()
        self.nav.talk_once()
        self.assertEqual([m for _, m in self.messages()][:2], ["g 0.00 1.00 0", "s"])
        self.silent_after_stop()

    def test_not_confirmed(self):
        def broken(*a, **k):
            raise OSError("no network")

        N.urllib.request.urlopen = broken
        self.sim.send = broken
        self.assertFalse(self.nav.stop())
        self.assertFalse(self.nav.online)

    def test_somebody_stops_it_from_the_phone(self):
        """The robot does not obey the stick any more; the PC notices and does not insist."""
        for body_too in (True, False):  # False: only the news of the robot tells it
            with self.subTest(body_too=body_too):
                self.setUp()
                if not body_too:
                    read = N.read
                    N.read = lambda path, timeout=2: {**read(path), "motors_on": True, "stops": 0}
                self.at(6, lambda: self.sim.robot.stop_elsewhere(self.sim.t))
                self.assertFalse(self.nav.go(self.goal))
                self.assertIn("somebody else", self.nav.msg)
                self.assertLess(self.messages(kinds="g")[-1][0], 6.3)
                self.assertFalse(self.sim.robot.motors)

    def test_new_click_right_after_stop(self):
        """The STOP of this program counts too: the next trip must start from the new number."""
        self.at(3, self.nav.stop)
        self.assertFalse(self.nav.go(self.goal))
        self.assertTrue(self.nav.go(self.goal), self.nav.msg)

    def test_program_of_the_robot_too_old(self):
        read = N.read
        N.read = lambda path, timeout=2: {k: v for k, v in read(path).items() if k != "stops"}
        with self.assertRaisesRegex(N.Halt, "too old"):
            N.Navigator()

    def test_somebody_stops_it_while_it_does_not_push(self):
        """The stick is not being sent (standing up, a pause): the robot would obey the next one."""
        release, pauses = self.nav.release, []

        def pause():
            pushing = self.nav.stick is not None
            release()
            if pushing and not pauses:
                pauses.append(self.sim.t - self.t0)
                self.sim.robot.stop_elsewhere(self.sim.t)

        for seconds in (0.7, 1.5, 2.3, None):  # None: in the first pause of the walk
            with self.subTest(seconds=seconds):
                self.setUp()
                pauses.clear()
                if seconds is None:
                    release, self.nav.release = self.nav.release, pause
                else:
                    self.at(seconds, lambda: self.sim.robot.stop_elsewhere(self.sim.t))
                self.assertFalse(self.nav.go(self.goal))
                self.assertIn("motors", self.nav.msg)
                stopped = seconds or pauses[0]
                late = [m for m in self.messages(kinds="gp") if m[0] > stopped + 0.3]
                self.assertFalse(late)
                self.assertFalse(self.sim.robot.motors)

    def test_program_closed(self):
        self.at(6, self.nav.close)
        self.assertFalse(self.nav.go(self.goal))
        self.silent_after_stop()


class RobotTrouble(Trip):
    def body(self, **changes):
        read = self.sim.read
        self.sim.read = N.read = lambda path, timeout=2: (
            dict(read(path), **changes) if path == "/body" else read(path)
        )

    def test_falls(self):
        self.at(6, lambda: self.body(tilt=70.0))
        self.assertFalse(self.nav.go(self.goal))
        self.assertIn("fell", self.nav.msg)
        self.assertLess(self.messages(kinds="g")[-1][0], 6.4)
        self.assertEqual(self.messages()[-1][1], "s")
        self.assertIsNone(self.nav.offset)

    def test_sensor_off(self):
        """Without the sensor /body keeps repeating the last angles."""
        self.at(6, lambda: self.body(sensor=False))
        self.assertFalse(self.nav.go(self.goal))
        self.assertIn("sensor", self.nav.msg)
        self.assertLess(self.messages(kinds="g")[-1][0], 6.4)

    def test_silent(self):
        def silent():
            def nothing(path, timeout=2):
                raise OSError("no answer")

            N.read = nothing

        self.at(6, silent)
        self.assertFalse(self.nav.go(self.goal))
        self.assertLess(self.messages(kinds="g")[-1][0], 7.9)

    def test_connection_closed(self):
        """websocket-client gives an empty message when the robot closes the connection."""
        self.at(6, lambda: setattr(self.sim, "recv", lambda: ""))
        self.assertFalse(self.nav.go(self.goal))
        self.assertIn("connection lost", self.nav.msg)
        self.assertLess(self.messages(kinds="g")[-1][0], 6.2)

    def reconnect(self, uptime):
        self.nav.offset = 30.0
        self.nav._lost_link("test")
        N.read = lambda path, timeout=2: dict(uptime_s=uptime)
        connect = self.nav.connect

        def once():
            connect()
            self.nav.alive = False

        self.nav.connect = once
        self.nav._talk()
        self.assertTrue(self.nav.online)

    def test_restarted_robot_points_elsewhere(self):
        self.reconnect(uptime=5)
        self.assertIsNone(self.nav.offset)

    def test_same_robot_after_a_gap(self):
        self.reconnect(uptime=100 + round(self.sim.t - 1000))
        self.assertEqual(self.nav.offset, 30.0)


class Path(Trip):
    """Hand-made maps: 1 free, 0 blocked, 10 cells per tile."""

    def path(self, cells, start, end, **k):
        self.nav.free_cells = lambda: np.array(cells, bool)
        zero = self.nav.map.origin
        points = self.nav.find_path(zero + start, zero + end, **k)
        return [tuple((p - zero).round(2)) for p in points]

    def test_no_squeezing_between_corners(self):
        with self.assertRaises(N.Halt):
            self.path([[1, 0], [0, 1]], (0.05, 0.05), (0.15, 0.15))

    def test_no_shortcut_over_one_blocked_cell(self):
        cells = np.ones((3, 81))
        cells[1, 1] = 0
        path = self.path(cells, (0.05, 0.15), (8.05, 0.15))
        self.assertTrue(any(y != 0.15 for x, y in path), "straight through the blocked cell")

    def test_blocked_goal(self):
        with self.assertRaisesRegex(N.Halt, "click on free floor"):
            self.path([[1, 1, 0, 0]], (0.05, 0.05), (0.35, 0.05))
        self.assertEqual(
            self.path([[1, 1, 0, 0]], (0.05, 0.05), (0.35, 0.05), reach=1)[-1][0], 0.15
        )

    def test_goal_out_of_the_plan(self):
        with self.assertRaisesRegex(N.Halt, "click on free floor"):
            self.path([[1, 1, 1, 1]], (0.05, 0.05), (-0.3, 0.05))

    def test_blocked_start_goes_first_to_free_floor(self):
        path = self.path([[0, 0, 1, 1]], (0.05, 0.05), (0.35, 0.05))
        self.assertEqual(path[0], (0.25, 0.05))

    def test_click_on_a_thing(self):
        """Refused at once, the robot does not even stand up."""
        self.nav.look()
        at = self.nav.map.to_image((1, 0)).astype(int)
        self.sim.background = self.sim.background.copy()
        self.sim.background[at[1] - 40 : at[1] + 40, at[0] - 40 : at[0] + 40] = 255
        self.assertFalse(self.nav.go(self.goal))
        self.assertIn("click on free floor", self.nav.msg)
        self.assertFalse(self.messages())


class Sight(Trip):
    """What the webcam sees: boxes painted on the empty floor."""

    def setUp(self):
        super().setUp()
        self.sim.map = None  # no simulated robot
        self.nav.forget()

    def show(self, *boxes, light=1.0):
        image = self.sim.background.copy()
        for x, y, w, h, colour in boxes:
            image[y : y + h, x : x + w] = colour
        N.grab = lambda: cv2.convertScaleAbs(image, alpha=light)
        return self.nav.look()

    def test_bigger_thing_does_not_take_its_place(self):
        for _ in range(3):
            self.assertTrue(self.show((480, 370, 110, 90, 0)))
        self.show()
        self.assertFalse(self.show((450, 330, 200, 180, 0)))

    def test_faint_shadow_does_not_take_its_place(self):
        for _ in range(3):
            self.assertTrue(self.show((480, 370, 110, 90, 0)))
        self.assertFalse(self.show((470, 350, 120, 100, 72)))

    def test_thing_next_to_the_robot_stays_an_obstacle(self):
        mask = np.zeros((720, 1280), np.uint8)
        mask[350:450, 480:600] = 1  # the robot
        mask[300:500, 608:612] = 1  # a table leg
        mask[380:384, 606:607] = 1  # a speck
        self.show()
        self.nav.map.find_things = lambda image: mask
        self.nav.add_background = lambda mask: mask
        self.assertTrue(self.show())
        self.assertEqual(tuple(self.nav.box), (480, 350, 120, 100))
        self.assertTrue(self.nav.mask[300:500, 608:612].all())
        self.assertEqual(np.count_nonzero(self.nav.mask), 800)

    def test_nobody_recognised(self):
        """Something that moves is not a person: it asks for a click and does not walk."""
        open(people.MODEL, "w").close()
        found = people.find_people
        self.addCleanup(setattr, people, "find_people", found)
        self.addCleanup(os.remove, people.MODEL)
        people.find_people = lambda image, threshold: []
        frames = [FLOOR.copy(), FLOOR.copy()]
        frames[1][340:440, 850:960] = 0
        N.grab = lambda: (self.sim.sleep(0.2), frames.append(frames.pop(0)), frames[0])[2]
        where, message = self.nav.find_person()
        self.assertIsNone(where)
        self.assertIn("click", message)

    def test_no_model(self):
        where, message = self.nav.find_person()
        self.assertIsNone(where)
        self.assertIn("README", message)


class Webcam(unittest.TestCase):
    def setUp(self):
        self.t = 5000.0
        self.file = os.path.join(HOME.name, "live.jpg")
        self.write(100)
        floor_map._last = b""
        for name, value in dict(
            LIVE=self.file,
            grab=REAL_GRAB,
            time=SimpleNamespace(time=lambda: self.t, monotonic=lambda: self.t, sleep=self.sleep),
        ).items():
            self.addCleanup(setattr, floor_map, name, getattr(floor_map, name))
            setattr(floor_map, name, value)

    def sleep(self, x):
        self.t += x

    def write(self, grey, when=0.0):
        cv2.imwrite(self.file, np.full((72, 128, 3), grey, np.uint8))
        os.utime(self.file, (self.t + when, self.t + when))

    def test_only_new_pictures(self):
        self.assertEqual(floor_map.grab()[0, 0, 0], 100)
        self.write(140)
        self.assertEqual(floor_map.grab()[0, 0, 0], 140)
        with self.assertRaises(floor_map.Halt):  # the same picture again
            floor_map.grab()

    def test_age_of_the_picture(self):
        for age in (0, 0.45):
            self.write(100 + 10 * age, -age)
            floor_map.grab()
            self.assertAlmostEqual(floor_map.age, age, delta=0.01)

    def test_frozen_webcam_that_keeps_writing(self):
        floor_map.grab()
        sleep = self.sleep

        def rewrite(x):
            sleep(x)
            self.write(100)

        floor_map.time.sleep = rewrite
        with self.assertRaises(floor_map.Halt):
            floor_map.grab()

    def test_old_and_future_pictures(self):
        for when in (-1, 3600):
            self.write(100, when)
            with self.assertRaises(floor_map.Halt):
                floor_map.grab()


class Calibration(unittest.TestCase):
    def joints(self, upright, flat):
        """Perfect joints: upright at these x, flat at these y."""
        return [dict(angle=90, normal=np.array([1.0, 0]), offset=-float(x)) for x in upright] + [
            dict(angle=0, normal=np.array([0, 1.0]), offset=-float(y)) for y in flat
        ]

    def crossings(self, *joints):
        self.addCleanup(setattr, floor, "find_joints", floor.find_joints)
        floor.find_joints = lambda grey: self.joints(*joints)
        return floor.calibrate([np.zeros((720, 1280), np.uint8)])

    def test_crossings_out_of_the_picture(self):
        for flat in ((900, 1200), (100, 1300)):
            H, _, n = self.crossings((100, 400, 700), flat)
            self.assertIsNone(H)
            self.assertEqual(n, 0)

    def test_double_joint_counts_once(self):
        self.assertEqual(self.crossings((100, 109, 500), (100, 500))[2], 4)

    def test_tiles_of_other_sizes(self):
        """The same place, the same centimetres, whatever the tiles: the robot does not change size."""
        self.addCleanup(setattr, floor_map, "TILE", floor_map.TILE)
        self.addCleanup(setattr, floor_map, "grab", floor_map.grab)
        pairs = [((400, 450), (800, 400)), ((640, 300), (640, 520)), ((500, 380), (820, 560))]
        for cm in (30, 45, 60):
            image = drawn_floor(cm / 40)
            floor_map.grab = lambda: image
            floor_map.TILE = floor_map.tile_size(str(cm))
            other = floor_map.FloorMap(1)
            for a, b in pairs:
                right = np.hypot(*(MAP.to_floor(a) - MAP.to_floor(b)))
                found = np.hypot(*(other.to_floor(a) - other.to_floor(b)))
                self.assertAlmostEqual(found / right, 1, delta=0.05, msg=f"tiles of {cm} cm")

    def test_size_of_the_tiles(self):
        self.assertEqual(floor_map.tile_size("40"), 1)
        self.assertAlmostEqual(floor_map.tile_size("33,3"), 0.8325)
        for wrong in ("", "big", "0", "-40", "0.4", "nan"):
            with self.assertRaises(SystemExit, msg=wrong):
                floor_map.tile_size(wrong)

    def test_drawn_floor(self):
        _H, _, n = floor.calibrate([cv2.cvtColor(FLOOR, cv2.COLOR_BGR2GRAY)])
        self.assertGreaterEqual(n, 6)


class Page(Trip):
    """The orders of the page, without opening a port."""

    def setUp(self):
        super().setUp()
        self.trips = []
        for name, value in dict(
            nav=self.nav,
            last_stop=0,
            busy=threading.Lock(),
            threading=SimpleNamespace(
                Thread=lambda target, daemon: SimpleNamespace(
                    start=lambda: self.trips.append(target)
                )
            ),
            time=N.time,
        ).items():
            self.addCleanup(setattr, page, name, getattr(page, name))
            setattr(page, name, value)
        self.nav.look()

    def ask(self, method, path, **headers):
        """The answer: (code, text)."""
        answer = []
        request = page.Handler.__new__(page.Handler)
        request.path = path
        request.headers = {"Host": "127.0.0.1:8793", **headers}
        request.reply = lambda code, body, kind="": answer.append((code, body))
        getattr(request, "do_" + method)()
        return answer[0]

    def post(self, path, **headers):
        return self.ask("POST", path, **headers)[0]

    def walked(self):
        while self.trips:
            self.trips.pop(0)()
        return self.messages(kinds="gp")

    def test_click_walks(self):
        x, y = self.nav.map.to_image(self.goal) / (1280, 720)
        self.assertEqual(self.post(f"/go?x={x}&y={y}&n=5"), 200)
        self.assertTrue(self.walked())
        self.assertLess(np.hypot(*(self.sim.robot.p - self.goal)), 0.2, self.nav.msg)

    def test_click_on_the_robot(self):
        """The first click shows which thing is the robot, the second one where it must go."""
        Walk.two_things(self)
        self.nav.look()
        self.assertIn(b"click on the robot", self.ask("GET", "/state")[1])
        x, y = self.nav.map.to_image(self.sim.robot.p) / (1280, 720)
        self.assertEqual(self.post(f"/go?x={x}&y={y}"), 200)
        self.assertFalse(self.walked())
        self.assertIn(b"that is the robot", self.ask("GET", "/state")[1])
        x, y = self.nav.map.to_image(self.goal) / (1280, 720)
        self.post(f"/go?x={x}&y={y}")
        self.assertTrue(self.walked())
        self.assertLess(np.hypot(*(self.sim.robot.p - self.goal)), 0.2, self.nav.msg)

    def test_stop_between_click_and_start(self):
        for order in ("/go?x=0.6&y=0.5", "/person"):
            self.assertEqual(self.post(order), 200)
            self.assertEqual(self.post("/stop"), 200)
            self.assertFalse(self.walked())

    def test_stop_while_it_looks_for_a_person(self):
        self.nav.find_person = lambda: (self.nav.stop(), (np.array(self.goal), "person"))[1]
        self.post("/person")
        self.assertFalse(self.walked())

    def test_click_that_arrives_after_a_later_stop(self):
        self.assertEqual(self.post("/stop?n=101"), 200)
        self.assertEqual(self.post("/go?x=0.6&y=0.5&n=100"), 409)
        self.assertEqual(self.post("/person?n=100"), 409)
        self.assertFalse(self.walked())
        self.assertEqual(self.post("/go?x=0.6&y=0.5&n=102"), 200)

    def test_only_the_last_click_counts(self):
        self.post("/go?x=0.3&y=0.5")
        self.post("/go?x=0.6&y=0.5")
        self.trips.pop(0)()
        self.assertFalse(self.messages(kinds="gp"))

    def test_wrong_points(self):
        for q in ("x=1.5&y=0.1", "x=nan&y=0.5", "x=inf&y=0.5", "x=a&y=0.5", "y=0.5", "", "x"):
            self.assertEqual(self.post("/go?" + q), 400, q)
        self.nav.map.beyond_horizon = np.ones((720, 1280), bool)
        self.assertEqual(self.post("/go?x=0.5&y=0.1"), 400)
        self.assertFalse(self.trips)

    def test_stop_not_confirmed(self):
        self.nav.stop = lambda: False
        self.assertEqual(self.post("/stop"), 503)
        self.assertIn("STOP NOT CONFIRMED", page.HTML)

    def test_other_websites(self):
        self.assertEqual(self.post("/stop", Origin="http://example.com"), 403)
        self.assertEqual(self.post("/stop", Host="example.com"), 403)
        self.assertEqual(self.post("/stop", Origin="http://127.0.0.1:8793"), 200)

    def test_old_picture_is_not_shown(self):
        self.assertEqual(self.ask("GET", "/image")[0], 200)
        self.sim.t += 6
        self.assertEqual(self.ask("GET", "/image")[0], 503)

    def test_robot_forgotten_while_drawing(self):
        self.nav.forget()
        self.nav.route = [np.zeros(2)]
        self.assertEqual(self.ask("GET", "/image")[0], 200)
        self.assertIn(b"do not see the robot", self.ask("GET", "/state")[1])


if __name__ == "__main__":
    unittest.main()
