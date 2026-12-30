"""Puts what the webcam sees on the map of the robot, the one next to the joystick on its page.

The robot counts its steps from where it started, in centimetres; the webcam sees it in squares
of 40 cm, see floor_map.py. The first time both know where it is, this finds how one plan lies on the other; from
then on it sends corrections ("x") and obstacles ("q"), see ../sesame-s3zero/place.h.
"""

import os
import time
import numpy as np
from floor_map import SQUARE_CM

OBSTACLES = 24  # as in place.h
FIELDS = 17  # of the news: the last six are x, y, direction, sure, start, map


def wrap(angle):
    return (angle + 180) % 360 - 180


def axes(facing):
    """Ahead and right of who looks towards `facing`, on the plan of the webcam (y goes down)."""
    a = np.radians(facing)
    return np.array([np.cos(a), np.sin(a)]), np.array([-np.sin(a), np.cos(a)])


def angle(way):
    """Direction of a way on the robot's map: 0 = ahead, to the left it grows."""
    return float(np.degrees(np.arctan2(-way[0], way[1])))


class RobotMap:
    """send(message) gives False if it could not leave. Positions in squares, facing in degrees.

    start: number of the start on the robot, where it is on the plan of the webcam, and which way
        the robot looked there.
    heard: the last news of the robot: when, x, y, direction, as it believes.
    mark: where both said it was, at the last correction. From there on the two ways are compared:
        the angle between them is what its gyroscope has lost, which drifts while it walks.
    before: the same at the last look.
    face: which way the robot looked at a new start, if the start before was known.
    """

    def __init__(self, send):
        self.send = send
        self.heard = []
        self.sure = False
        self.number = None  # of the start, from the news
        self.start = None
        self.mark = self.before = self.face = None
        # Obstacles on the robot, by number. None = not known, an old program may have left one.
        self.sent = dict.fromkeys(range(OBSTACLES))
        self.jumps = 0  # looks in a row that saw it far from where it believes
        self.last = self.deaf = -1e9

    def hear(self, message, now=None):
        """A line of news from the robot."""
        now = time.monotonic() if now is None else now
        fields = message.split("|")
        if len(fields) < FIELDS or now < self.deaf:  # deaf: news from before the last correction
            return
        x, y, direction, sure, number = (int(f) for f in fields[11:16])
        if number != self.number:
            self.face = None
            if self.start and self.start[0] == self.number == number - 1 and self.sure:
                # "The start is here": its gyroscope, corrected until now, knows better than the
                # guide where it looks. Not if it has restarted, then the number is another one.
                self.face = self.start[2] - self.heard[-1][3]
            self.heard, self.mark, self.before, self.number = [], None, None, number
        self.sure = bool(sure)
        self.heard = self.heard[-20:] + [(now, x, y, direction)]

    def believed(self, t):
        """What the robot believed when a picture was taken: x, y, direction."""
        times = [h[0] for h in self.heard]
        turns = np.unwrap([h[3] for h in self.heard], period=360)
        x, y = (np.interp(t, times, [h[i] for h in self.heard]) for i in (1, 2))
        return np.array([x, y]), float(np.interp(t, times, turns))

    def to_map(self, p):
        """Squares on the plan -> centimetres of the robot: right, ahead."""
        _, origin, facing = self.start
        ahead, right = axes(facing)
        d = (np.asarray(p, float) - origin) * SQUARE_CM
        return float(d @ right), float(d @ ahead)

    def update(self, pos, facing, things, now=None):
        """After every look, at most once a second. now is when the picture was taken.

        facing can be None, it serves only to begin and after a fall.
        things = [((x, y), radius), ...] in squares.
        """
        now = time.monotonic() if now is None else now
        if not self.heard or pos is None or now - self.last < 1:
            return
        place, direction = self.believed(now)
        if self.start is None or self.start[0] != self.number:
            if not self.sure or (facing is None and self.face is None):
                return  # after a fall somebody must say where the start is
            face = facing + direction if self.face is None else self.face
            ahead, right = axes(face)
            origin = np.asarray(pos, float) - (ahead * place[1] + right * place[0]) / SQUARE_CM
            if self.start is not None:
                self.sent = {}  # with a new start the robot forgets them by itself
            self.start = (self.number, origin, face)
        self.last = now
        seen = np.array(self.to_map(pos))
        if self.mark is None:
            self.mark = seen, place
        self.correct(seen, place, direction, facing, now)
        self.show(things)

    def correct(self, seen, place, direction, facing, now):
        turned = 0.0
        if not self.sure:
            if facing is None:
                return
            turned = wrap(self.start[2] - facing - direction)
        else:
            if self.before is not None:
                gone, walked = (np.hypot(*(a - b)) for a, b in zip((seen, place), self.before))
                if gone > 1.5 * walked + 10:  # moved by hand: that is not a turn
                    self.mark = seen, place
            self.before = seen, place
            real, own = seen - self.mark[0], place - self.mark[1]
            road = min(np.hypot(*real), np.hypot(*own))
            if road > 50:  # less is too short: a few centimetres of error would look like a turn
                turned = wrap(angle(real) - angle(own))
                if abs(turned) < 4:
                    turned = 0.0
            if road > 80 and not turned:
                self.mark = seen, place
            wrong = np.hypot(*(seen - place))
            if not turned and wrong < 6:
                self.jumps = 0
                return
            self.jumps = self.jumps + 1 if wrong > 60 else 0
            if 0 < self.jumps < 3:
                return  # somebody has carried it, or for a moment we look at something else
        # The picture is old and the robot has moved on: the same correction where it is now.
        _, x, y, latest = self.heard[-1]
        since, a = np.array([x, y]) - place, np.radians(turned)
        since = np.array([[np.cos(a), -np.sin(a)], [np.sin(a), np.cos(a)]]) @ since
        x, y = seen + since
        # How much to turn, not the direction: while it turns, that changes before this arrives.
        if self.send(f"x {x:.0f} {y:.0f} {turned:.0f} {self.number}") is False:
            return
        self.heard = [(now, x, y, latest + turned)]
        self.deaf = now + 0.6
        # A new comparison, or the old one goes on from the corrected place.
        self.mark = None if turned else (self.mark[0], self.mark[1] + seen - place)
        self.before = None

    def show(self, things):
        """The obstacles, only what has changed."""
        start = self.number
        # The biggest ones first; those already there keep their number.
        wanted = [(*self.to_map(p), r * SQUARE_CM) for p, r in things]
        wanted = sorted((w for w in wanted if w[2] > 2), key=lambda w: -w[2])[:OBSTACLES]
        free = set(range(OBSTACLES))
        new = []
        for w in wanted:
            same = [
                n
                for n in free
                if self.sent.get(n) and np.abs(np.subtract(self.sent[n], w)).max() < 6
            ]
            if same:
                free.remove(same[0])
            else:
                new.append(w)
        gone = sorted(n for n in free if n in self.sent)
        empty = gone + sorted(free - set(gone))
        for n, w in zip(empty, new):
            if self.send(f"q {n} {w[0]:.0f} {w[1]:.0f} {w[2]:.0f} {start}") is not False:
                self.sent[n] = w
        for n in gone[len(new) :]:
            if self.send(f"q {n} 0 0 0 {start}") is not False:
                del self.sent[n]
