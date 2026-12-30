"""Takes the robot to a point on the floor by watching it with the webcam.

The PC does all the work; the robot only receives the stick ("g x y"), as it does from the phone.
It walks only while the webcam sees it: every stick is good for 0.5 s after the last picture with
the whole robot in it. The trip ends when the robot is out of sight or cut by the edge of the
picture for 0.6 s, after a fall, when the robot does not answer and on STOP.

Messages: "g x y n" stick, "r" end of the walk (back to standing), "s" STOP (motors off at once).
n is how many STOPs the robot had counted when the trip was ordered: after another STOP, whoever
pressed it, the robot ignores the sticks of that trip.
"""

import os

os.environ.setdefault("OPENBLAS_NUM_THREADS", "1")
import heapq
import json
import threading
import time
import urllib.request

import cv2
import floor_map
import numpy as np
import websocket
from floor_map import PX, RADIUS, SQUARE_CM, FloorMap, Halt, grab
from robot_map import RobotMap

IP = os.environ.get("SESAME_IP", "sesame-robot.local")
CELLS = 10  # cells of the search grid per square, on each side
MEMORY = os.path.expanduser("~/.cache/sesame-navigation/memory.json")
os.makedirs(os.path.dirname(MEMORY), exist_ok=True)
STICK_LASTS = 0.5  # seconds from the last good picture: then the stick is not sent any more
MAX_UNSEEN = 0.6  # seconds without a good picture: then the trip ends
MAX_SILENT = 1.6  # seconds without an answer of the robot: then the trip ends
IN_THE_MIDDLE = "put it in the middle of the picture"
WHICH = "I see more than one thing that could be the robot: click on the robot"


def wrap(angle):
    """The same angle between -180 and 180."""
    return (angle + 180) % 360 - 180


def read(path, timeout=2):
    return json.loads(urllib.request.urlopen(f"http://{IP}{path}", timeout=timeout).read())


def read_boot_time():
    """When the robot was turned on, by the clock of the PC. It changes if the robot restarts."""
    return time.time() - read("/api/status", timeout=3)["uptime_s"]


def stop_by_http():
    """STOP on the way where the robot must answer. False if it did not."""
    for _ in range(3):
        try:
            urllib.request.urlopen(f"http://{IP}/cmd?stop=1", timeout=2).read()
            return True
        except Exception:
            pass
    return False


class Navigator:
    """Positions are in squares of 40 cm, boxes are (x, y, w, h) in image pixels, angles are in degrees.

    stick: what the robot is told now, (x, y) or None; it is sent until `expires`.
    order: number of the last order (a click or STOP); trip: the order the running trip obeys.
        A trip goes on only while the two are the same, and only a new order changes them.
    lock: whoever checks the order and then sends something holds it from the check to the send.
    stops: how many STOPs the robot had counted at the last order. If it counts more, somebody else
        has stopped it and the trip ends.
    looked, seen, whole: when the last picture was taken, when one last showed the robot, and when
        one last showed it not cut by the edge.
    candidates, sure: the things that could be the robot when it was last looked for, and whether
        it is clear which one it is. If it is not, the user must show it, see choose().
    offset: facing + heading of the robot's own sensor, None until known.
    mask: what is not floor nor robot, specks too; things: only the pieces of some size.
    fixed: mask of the things that do not move.
    lost: how many looks in a row did not find the robot.
    """

    def __init__(self):
        self.map = FloorMap()
        self.lock = threading.RLock()
        self.stick = None
        self.expires = 0
        self.order = self.trip = 0
        self.why = "stop"
        self.travelling = self.sure = False
        self.stops = None
        self.candidates = []
        self.seen = self.whole = self.looked = -1e9
        self.pos = None
        self.box = None
        self.offset = None
        self.heading = 0.0
        self.body_time = -1e9
        self.sensor = True
        self.body = {}
        self.route = []
        self.goal = None
        self.msg = "ready: the yellow frame must be around the robot"
        self.image = self.map.median
        self.mask = np.zeros((self.map.h, self.map.w), np.uint8)
        self.fallen = False
        self.alive = True
        self.lost = 0
        self.log = []
        self.fixed = np.zeros_like(self.mask)
        self.area = self.contrast = 0
        self.expected = None
        self.corrections = 0
        self.obstacles = []  # what the robot's own map shows: ((x, y), radius)
        self.robot_map = RobotMap(self.send)
        self.load_memory()
        if "stops" not in read("/body"):
            raise Halt("the program on the robot is too old for this one: update it")
        self.learn_fixed()
        self.connect()
        threading.Thread(target=self._talk, daemon=True).start()
        threading.Thread(target=self._poll_body, daemon=True).start()

    # ---- link with the robot

    def connect(self):
        ws = websocket.create_connection(f"ws://{IP}:81/", timeout=3)
        ws.settimeout(0.02)
        with self.lock:
            self.ws = ws
            self.online = True
            self.heard = time.monotonic()

    def _lost_link(self, why):
        """The connection is not good any more: ends the trip. _talk makes a new connection."""
        with self.lock:
            self.order += 1
            self.stick = None
            self.online = False
            self.msg = self.why = "connection lost: " + str(why)[:60]
            self.ws.shutdown()

    def send(self, m):
        """False if the message could not leave."""
        with self.lock:
            if not self.online:
                return False
            try:
                self.ws.send(m)
                return True
            except Exception as e:
                self._lost_link(e)
                return False

    def _talk(self):
        while self.alive:
            time.sleep(0.1)
            if self.online:
                self.talk_once()
                continue
            time.sleep(2)
            try:
                boot_time = read_boot_time()
                if abs(boot_time - self.boot_time) > 3:
                    self.boot_time = boot_time
                    self.offset = None  # the robot restarted: its heading starts again from zero
                self.connect()
                self.msg = "connected again"
            except Exception:
                pass

    def talk_once(self):
        """Repeats the stick, every 0.1 s, and reads what the robot says.

        The robot drops who does not read (the answers to its pings leave from recv).
        """
        with self.lock:
            if self.stick is not None:
                if time.monotonic() > self.expires:
                    self.release()
                else:
                    x, y = self.stick
                    self.send(f"g {x:.2f} {y:.2f} {self.stops}")
            if not self.online:
                return
            try:
                message = self.ws.recv()
                if not message:
                    raise ConnectionError("closed by the robot")
                if message == "#1":
                    raise ConnectionError("the robot asks for its PIN, use the home Wi-Fi")
                self.heard = time.monotonic()
                self.robot_map.hear(message)
                # its news start with the running move: with the stick pushed it must be "drive"
                if (
                    self.stick is not None
                    and "|" in message
                    and not message.startswith("drive|")
                    and self.heard - self.driving_since > 1.2
                ):
                    self.release()
                    self.order += 1
                    self.why = "somebody else stopped the robot"
            except websocket.WebSocketTimeoutException:
                # it says something every second, every 5 seconds in low power
                if time.monotonic() - self.heard > 12:
                    self._lost_link("the robot is silent")
            except Exception as e:
                self._lost_link(e)

    def _poll_body(self):
        while self.alive:
            self.poll_once()
            time.sleep(0.1)

    def poll_once(self):
        asked = time.monotonic()
        try:
            body = read("/body")
            if asked < self.body_time:
                return  # stop() has asked after us and already knows more
            self.sensor = body["sensor"] and bool(
                np.isfinite([body["heading"], body["tilt"]]).all()
            )
            self.fallen = self.sensor and abs(body["tilt"]) > 50
            if self.fallen or not self.sensor:
                self.offset = None  # the heading is not good any more
            self.heading = body["heading"]
            self.body = body
            self.body_time = asked
        except Exception:
            pass  # check() sees that body_time is old

    # ---- orders

    def new_order(self):
        """Ends the running trip and gives the number for the next one, see go()."""
        with self.lock:
            self.release()
            self.order += 1
            self.why = "new order"
            self.stops = self.body.get("stops")
            return self.order

    def stop(self):
        """STOP: motors off at once. False if the robot did not confirm."""
        with self.lock:
            self.order += 1
            self.why = "STOP"
            self.cut()
        if stop_by_http():  # the WebSocket gives no receipt
            self.poll_once()  # the next order must know that the robot has counted this STOP
            return True
        print("STOP NOT CONFIRMED: turn the robot off by hand", flush=True)
        return False

    def cut(self):
        with self.lock:
            self.stick = None
            self.send("s")

    def drive(self, stick, edge=False, until=np.inf):
        """Moves the stick, unless there was a STOP or the robot is out of sight.

        edge: the robot may be cut by the edge of the picture. until: when to let the stick go.
        """
        with self.lock:
            self.check(edge)
            if self.stick is None:
                self.driving_since = time.monotonic()
            self.stick = stick
            self.expires = min(until, (self.seen if edge else self.whole) + STICK_LASTS)

    def release(self):
        """End of a walk: the robot goes back to standing and stays up."""
        with self.lock:
            if self.stick is not None:
                self.stick = None
                self.send("r")

    def close(self):
        """Ends everything, with STOP if a trip is running."""
        with self.lock:
            self.order += 1  # a trip that is about to start must not
        if self.travelling:
            self.stop()
        self.alive = False
        time.sleep(0.25)
        self.ws.close()

    # ---- what the webcam sees

    def facing(self):
        """Where the robot looks, on the plan; None if not known yet."""
        return None if self.offset is None else wrap(self.offset - self.heading)

    def look(self):
        """Updates robot position and obstacles.

        Things already known as fixed (self.fixed) cannot become the robot.
        """
        image = grab()
        now = time.monotonic() - floor_map.age
        if image.shape[:2] != (self.map.h, self.map.w):
            raise Halt("the webcam changed the size of the picture")
        self.image, self.looked = image, now
        mask = self.map.find_things(self.image)
        mask = self.add_background(mask)
        labels, objects = self.map.objects(mask)
        robot = None

        def width(k):
            return k["box"][2]

        def height(k):
            return k["box"][3]

        for k in objects:
            x, y, w, h = k["box"]
            own = labels[y : y + h, x : x + w] == k["i"]
            k["fixed"] = float(self.fixed[y : y + h, x : x + w][own].mean())
        if self.box is None or not self.sure:
            self.area = 0
            candidates = [k for k in objects if 0.025 < k["rel"] < 0.6 and k["fixed"] < 0.3]
            robot = max(candidates, key=lambda k: k["box"][1] + height(k), default=None)
            sure = len(candidates) == 1
            for k in candidates:  # one is where the robot was when the program ended
                if self.expected and np.abs(np.subtract(k["box"], self.expected)).max() < 30:
                    robot, sure = k, True
            self.candidates, self.sure = candidates, sure
        else:
            x, y, w, h = self.box
            q = (x + w / 2, y + h / 2)
            limit = max(90, 0.8 * max(w, h)) * (1 + min(self.lost, 4) * 0.2)
            smallest = 0.45 * self.area if self.fully_visible() else 0
            candidates = []
            for k in objects:
                away = np.hypot(
                    k["box"][0] + width(k) / 2 - q[0], k["box"][1] + height(k) / 2 - q[1]
                )
                # nearby, about as big and as dark as before: another thing must not take its place
                if (
                    away < limit
                    and k["fixed"] < 0.5
                    and 0.015 < k["rel"] < 0.7
                    and smallest < k["area"] < 2.2 * self.area
                    and k["contrast"] > 0.5 * self.contrast
                ):
                    unlike = abs(np.log(k["contrast"] / self.contrast))
                    candidates.append((away / limit + unlike, k["i"], k))
            robot = min(candidates)[2] if candidates else None
        if robot is None:
            self.lost += 1
            self.mask = mask
            return False
        self.lost = 0
        self.box = robot["box"]
        self.visible_area = robot["area"]
        if self.area == 0:
            self.area, self.contrast = robot["area"], robot["contrast"]
        self.area += 0.2 * (robot["area"] - self.area)
        self.contrast += 0.2 * (robot["contrast"] - self.contrast)
        self.pos = robot["floor"]
        self.seen = now
        if self.fully_visible():
            self.whole = now
        # the robot and the bits around it are not obstacles, a thing that sticks out from there is
        x, y, w, h = self.box
        x0, y0, x1, y1 = max(0, x - 15), max(0, y - 15), x + w + 15, y + h + 15
        is_thing = np.zeros(labels.max() + 1, np.uint8)
        for k in objects:
            a, b, c, d = k["box"]
            is_thing[k["i"]] = k is not robot and (a < x0 or b < y0 or a + c > x1 or b + d > y1)
        self.things = is_thing[labels]
        self.mask = mask.copy()
        self.mask[y0:y1, x0:x1] = self.things[y0:y1, x0:x1]
        self.obstacles = [self.as_obstacle(k["box"]) for k in objects if is_thing[k["i"]]]
        # With a facing it is the robot for sure: it has walked as it was told.
        if self.fully_visible() and self.sure and self.offset is not None:
            whole = [o for o in self.obstacles if o[1] < 1.5]  # not what is seen in part
            self.robot_map.update(self.pos, self.facing(), whole, now)
        return True

    def as_obstacle(self, box):
        """Middle and radius, in squares, of what stands on the floor."""
        x, y, w, h = box
        foot = min(y + h * 0.85, self.map.h - 1)
        a, b = self.map.to_floor((x, foot)), self.map.to_floor((x + w, foot))
        return (a + b) / 2, float(np.hypot(*(b - a)) / 2)

    def add_background(self, mask):
        """Near the last position adds what differs from the floor seen empty.

        This finds the robot even where it is dark.
        """
        size = (self.map.w // 4, self.map.h // 4)
        now = cv2.GaussianBlur(
            cv2.resize(self.image, size, interpolation=cv2.INTER_AREA), (0, 0), 0.9
        ).astype(np.float32)
        small = cv2.resize(mask, size, interpolation=cv2.INTER_NEAREST)
        away = np.ones_like(small)  # 1 = far from the robot
        if self.box is not None:
            x, y, w, h = [v // 4 for v in self.box]
            g = int(max(w, h) * 0.7) + 4 + 3 * min(self.lost, 6)
            away[max(0, y - g) : y + h + g, max(0, x - g) : x + w + g] = 0
        if not hasattr(self, "background"):
            self.background = now.copy()
            self.known = (small == 0) & (away > 0)
            return mask
        self.background[~self.known] = np.where(
            ((small == 0) & (away > 0))[~self.known][:, None],
            now[~self.known],
            self.background[~self.known],
        )
        self.known |= (small == 0) & (away > 0)
        # light: change of light on the whole image
        light = np.median((now - self.background)[::7, ::7].reshape(-1, 3), 0)
        new = (np.abs(now - self.background - light).max(2) > 8) & self.known & (away == 0)
        new = cv2.morphologyEx(new.astype(np.uint8), cv2.MORPH_OPEN, np.ones((2, 2), np.uint8))
        new = cv2.morphologyEx(new, cv2.MORPH_CLOSE, np.ones((7, 7), np.uint8))
        free = (away > 0) & (small == 0)
        self.background[free] += 0.1 * (now - self.background)[free]
        small[(away == 0) & self.known] = new[(away == 0) & self.known]
        return cv2.resize(small, (self.map.w, self.map.h), interpolation=cv2.INTER_NEAREST)

    def learn_fixed(self):
        """Remembers the things that do not move, left out the robot, or all that could be it."""
        mask = self.map.find_things(self.map.median)
        labels, objects = self.map.objects(mask)
        self.look()
        for x, y, w, h in [self.box] if self.sure else [k["box"] for k in self.candidates]:
            cx, cy = x + w / 2, y + h / 2
            for k in objects:
                a, b, c, d = k["box"]
                if abs(a + c / 2 - cx) < 40 and abs(b + d / 2 - cy) < 40:
                    mask[labels == k["i"]] = 0
        self.fixed = mask

    def choose(self, p):
        """The user has clicked on the point p of the floor to show which thing is the robot."""
        u, v = self.map.to_image(p)
        for k in self.candidates:
            x, y, w, h = k["box"]
            if x <= u <= x + w and y <= v <= y + h:
                self.box, self.area, self.contrast = k["box"], k["area"], k["contrast"]
                self.sure = True
                self.msg = "good, that is the robot: now click where it must go"

    def reject(self):
        """What we followed was not the robot: it is a fixed thing."""
        x, y, w, h = self.box
        self.fixed[y : y + h, x : x + w] = 1
        self.forget()

    def forget(self):
        """The next thing we see may not be the robot: only its walk will tell (find_facing)."""
        self.box = None
        self.sure = False
        self.candidates = []
        self.pos = None
        self.area = 0
        self.expected = None
        self.offset = None

    def edges(self):
        """Which edges of the image the robot touches: (left or right, top or bottom)."""
        x, y, w, h = self.box
        return x <= 3 or x + w >= self.map.w - 3, y <= 3 or y + h >= self.map.h - 3

    def fully_visible(self):
        """All inside the image, or cut by a hair: only then the position is good.

        The robot looks about as wide as it is tall, so the sides tell how much is missing.
        """
        if self.box is None or self.lost:
            return False
        side, end = self.edges()
        w, h = self.box[2:]
        return not ((side and end) or (side and w < 0.9 * h) or (end and h < 0.9 * w))

    # ---- route

    def plan(self, mask):
        """A mask of the image seen from above, PX pixels per square."""
        return cv2.warpPerspective(
            mask, self.map.M, (self.map.plan_w, self.map.plan_h), flags=cv2.INTER_NEAREST
        )

    def room(self):
        """Squares from the centre of the robot to the nearest thing, specks left out."""
        plan = self.plan(self.things)
        x, y = np.clip(
            (self.pos - self.map.origin) * PX, 0, [self.map.plan_w - 1, self.map.plan_h - 1]
        ).astype(int)
        return cv2.distanceTransform((plan == 0).astype(np.uint8), cv2.DIST_L2, 5)[y, x] / PX

    def free_cells(self):
        """Grid of CELLS x CELLS per square.

        True where the robot can stand without touching anything and the webcam sees all of it, not
        covered by other things.
        """
        k = PX // CELLS
        ny, nx = self.map.plan_h // k, self.map.plan_w // k
        if not hasattr(self, "robot_boxes"):
            # for every cell, the box the robot would fill in the image if it stood there
            y, x = np.mgrid[0:ny, 0:nx]
            cells = (
                np.stack([x.ravel() + 0.5, y.ravel() + 0.5], 1) / CELLS + self.map.origin
            ).astype(np.float32)

            def seen(d):
                return cv2.perspectiveTransform(
                    (cells + np.array(d, np.float32))[None], np.linalg.inv(self.map.H)
                )[0]

            c, a, b = seen((0, 0)), seen((0.5, 0)), seen((0, 0.5))
            u, v = a - c, b - c
            square = 2 * np.hypot(u[:, 0], u[:, 1])  # one square there, in pixels
            area = 4 * np.abs(u[:, 0] * v[:, 1] - u[:, 1] * v[:, 0])
            self.robot_boxes = np.stack(
                [
                    c[:, 0] - 0.27 * square,
                    c[:, 1] - 0.4 * square,
                    c[:, 0] + 0.27 * square,
                    c[:, 1] + 0.17 * square,
                ],
                1,
            )
            self.robot_boxes_ok = (
                (area > 10000)
                & (square < 900)
                & (self.robot_boxes[:, 0] > 8)
                & (self.robot_boxes[:, 1] > 4)
                & (self.robot_boxes[:, 2] < self.map.w - 8)
                & (self.robot_boxes[:, 3] < self.map.h - 4)
            )
        total = cv2.integral((self.mask > 0).astype(np.uint8))
        z = np.clip(self.robot_boxes, 0, [self.map.w, self.map.h, self.map.w, self.map.h]).astype(
            int
        )
        n = (
            total[z[:, 3], z[:, 2]]
            - total[z[:, 1], z[:, 2]]
            - total[z[:, 3], z[:, 0]]
            + total[z[:, 1], z[:, 0]]
        )
        r = int(np.ceil(RADIUS * PX))
        plan = cv2.dilate(
            self.plan(self.mask),
            cv2.getStructuringElement(cv2.MORPH_ELLIPSE, (2 * r + 1, 2 * r + 1)),
        )
        return (self.robot_boxes_ok & (n <= 30)).reshape(ny, nx) & (
            plan[k // 2 :: k, k // 2 :: k][:ny, :nx] == 0
        )

    def find_path(self, start, end, reach=0.0):
        """The points to go through: A* on the free cells, a little away from the obstacles.

        reach: if the end is not free, how far from it (in squares) the path may finish.
        Raises Halt if there is no way.
        """
        free = self.free_cells()
        h, w = free.shape
        Y, X = np.nonzero(free)

        def cell(p):
            x, y = np.floor((np.array(p) - self.map.origin) * CELLS).astype(int)
            return y, x

        def nearest(c, within):
            """The free cell nearest to c, None if it is farther than `within` squares."""
            away = np.hypot(Y - c[0], X - c[1]) / CELLS
            if not len(away) or away.min() > within:
                return None
            i = np.argmin(away)
            return int(Y[i]), int(X[i])

        # the robot itself can be close to a thing or to the edge: it first goes to a free cell
        first, last = nearest(cell(start), 0.5), nearest(cell(end), reach)
        if last is None:
            raise Halt("I cannot go there: click on free floor, away from things and edges")
        if first is None:
            raise Halt("no free floor around the robot: " + IN_THE_MIDDLE)

        def centre(c):
            return np.array([c[1] + 0.5, c[0] + 0.5]) / CELLS + self.map.origin

        room = cv2.distanceTransform(free.astype(np.uint8), cv2.DIST_L2, 3)
        queue = [(0, first)]
        cost = {first: 0}
        came_from = {}
        while queue:
            _, c = heapq.heappop(queue)
            if c == last:
                break
            for dy, dx in ((0, 1), (1, 0), (0, -1), (-1, 0), (1, 1), (1, -1), (-1, 1), (-1, -1)):
                n = (c[0] + dy, c[1] + dx)
                if not (0 <= n[0] < h and 0 <= n[1] < w and free[n]):
                    continue
                if not (free[c[0], n[1]] and free[n[0], c[1]]):
                    continue  # a diagonal step would brush against a corner
                g = cost[c] + np.hypot(dy, dx) * (1 + 0.6 * max(0, 3 - room[n]) / 3)
                if g < cost.get(n, 1e9):
                    cost[n] = g
                    came_from[n] = c
                    heapq.heappush(queue, (g + np.hypot(n[0] - last[0], n[1] - last[1]), n))
        if last not in cost:
            raise Halt("no free way to that point")
        cells = [last]
        while cells[-1] != first:
            cells.append(came_from[cells[-1]])
        cells = cells[::-1]

        def in_sight(u, v):
            """True if every cell touched by the straight line from u to v is free."""
            y0, y1 = sorted((u[0], v[0]))
            x0, x1 = sorted((u[1], v[1]))
            y, x = np.mgrid[y0 : y1 + 1, x0 : x1 + 1]
            dy, dx = v[0] - u[0], v[1] - u[1]
            touched = np.abs((y - u[0]) * dx - (x - u[1]) * dy) <= (abs(dy) + abs(dx)) / 2
            return free[y0 : y1 + 1, x0 : x1 + 1][touched].all()

        corners = [cells[0]]
        i = 0
        while i < len(cells) - 1:
            j = len(cells) - 1
            while j > i + 1 and not in_sight(cells[i], cells[j]):
                j -= 1
            corners.append(cells[j])
            i = j
        if len(corners) > 1 and corners[0] == cell(start):
            corners.pop(0)  # it is already there
        points = [centre(c) for c in corners]
        if last == cell(end):
            points[-1] = np.array(end, float)
        return points

    # ---- trip

    def check(self, edge=False):
        """Raises Halt when the trip must end. edge: the robot may be cut by the edge."""
        now = time.monotonic()
        if self.order != self.trip:
            raise Halt(self.why)
        if self.fallen:
            raise Halt("the robot fell, put it back on its feet")
        if not self.sensor:
            raise Halt("the balance sensor of the robot does not work")
        if now - self.body_time > MAX_SILENT:
            raise Halt("the robot does not answer")
        if self.body["stops"] != self.stops:
            raise Halt("somebody else stopped the robot, its motors are off")
        if now > self.end:
            raise Halt("time is up")
        if now - self.seen > MAX_UNSEEN:
            raise Halt("I do not see the robot, " + IN_THE_MIDDLE)
        if now - self.whole > MAX_UNSEEN and not edge:
            raise Halt("the robot is at the edge, " + IN_THE_MIDDLE)

    def stand_up(self):
        """Up on its feet before the walk: then it is soon clear if what we follow moves."""
        if not self.body["motors_on"]:
            with self.lock:
                self.check(edge=True)
                self.send(f"p up {self.stops}")  # after another STOP the robot ignores it
            t = time.monotonic()
            while time.monotonic() - t < 1.8:
                self.look()
                self.check(edge=True)

    def step_in(self):
        """The robot is cut by the edge of the picture: one slow step forward, 1 s at most.

        After it the robot must be all in the picture. No second try, not even backwards.
        """
        end = time.monotonic() + 1.0
        while time.monotonic() < end and any(self.edges()):
            self.drive((0, 0.7), edge=True, until=end)
            self.look()
        self.release()
        time.sleep(0.4)
        self.look()
        self.check(edge=True)
        if not self.fully_visible():
            raise Halt("the robot is at the edge, " + IN_THE_MIDDLE)

    def find_facing(self):
        """Walks straight and watches which way it moves: that tells where it points.

        It turns back near the edge of the picture and near a thing, but only if what we follow has
        moved: otherwise it is not the robot. 0.3 squares are enough.
        """
        not_the_robot = "what I followed does not move, it was not the robot: click again"

        def spare():
            """Pixels from the robot to the edge of the picture."""
            x, y, w, h = self.box
            return min(x, y, self.map.w - x - w, self.map.h - y - h)

        def centre():
            x, y, w, h = self.box
            return np.array([x + w / 2, y + h / 2])

        start = centre()
        for i, way in enumerate((1, -1, 1, -1)):
            seen = []
            moved = np.zeros(2)
            room, edge = self.room(), spare()
            t = time.monotonic()
            while time.monotonic() - t < 6.5:
                self.drive((0, way))
                if not self.look() or not self.fully_visible():
                    continue
                seen.append((self.pos.copy(), self.heading))
                moved = np.median([q[0] for q in seen[-3:]], 0) - np.median(
                    [q[0] for q in seen[:3]], 0
                )
                if len(seen) > 5 and np.hypot(*moved) > 0.3:
                    break
                if len(seen) > 12 and np.hypot(*moved) < 0.08:
                    self.reject()
                    raise Halt(not_the_robot)
                if self.room() < min(0.4, room - 0.05) or spare() < min(40, edge - 5):
                    break
            self.release()
            time.sleep(0.4)
            self.look()
            if len(seen) > 5 and np.hypot(*moved) > 0.2:
                d = moved * way
                self.offset = float(
                    np.degrees(np.arctan2(d[1], d[0])) + np.mean([q[1] for q in seen[2:]])
                )
                self.save_memory()
                return
            if i == 0 and np.hypot(*(centre() - start)) < 4:  # pixels
                self.reject()
                raise Halt(not_the_robot)
        raise Halt("I cannot tell where the robot points, " + IN_THE_MIDDLE)

    def save_memory(self):
        """Keeps the facing between one start and the next.

        It is good if the robot did not restart and the webcam did not move.
        """
        memory = dict(
            offset=self.offset,
            boot_time=self.boot_time,
            H=(self.map.H / self.map.H[2, 2]).tolist(),
            box=[int(k) for k in self.box] if self.box else None,
        )
        with open(MEMORY, "w") as f:
            json.dump(memory, f)

    def load_memory(self):
        self.boot_time = read_boot_time()
        try:
            with open(MEMORY) as f:
                memory = json.load(f)
        except Exception:
            return
        if abs(memory["boot_time"] - self.boot_time) > 3:
            return
        points = [(200, 200), (1000, 300), (600, 650)]

        def project(H):
            return cv2.perspectiveTransform(np.array([points], np.float32), np.array(H))[0]

        if np.abs(project(memory["H"]) - project(self.map.H)).max() < 0.12:
            self.expected = memory["box"]
            self.offset = memory["offset"]
            self.boot_time = memory["boot_time"]

    def find_person(self):
        """Point on the floor where a person stands, or None, and what to tell the user.

        It never picks something only because it moves: that could be anything.
        """
        from people import MODEL, find_people

        if not os.path.exists(MODEL):
            return (
                None,
                "the model that recognises people is missing (see README.md): click on the floor",
            )
        people = find_people(cv2.convertScaleAbs(grab(), alpha=1.5), 0.35)
        if not people:
            return None, "I recognise nobody: click on the floor where the robot must go"
        _, x1, _y1, x2, y2 = people[0]
        return self.map.to_floor(((x1 + x2) / 2, min(y2, self.map.h - 1))), "person recognised"

    def go(self, goal, trip=None, arrive=0.15, limit=60, reach=0.0):
        """Walks to goal; True if it got within `arrive` squares before `limit` seconds.

        The reason is in self.msg.

        trip: the number new_order() gave when the click arrived; without it, the order is given now.
        reach: if the goal is not free (the feet of a person), how far from it the trip may end.
        """
        self.trip = self.new_order() if trip is None else trip
        self.goal = np.array(goal, float)
        t0 = time.monotonic()
        self.end = t0 + limit
        self.route = []
        straight = []  # last 1.6 s, to correct the facing
        progress = []  # last 3.2 s, to notice when it is stuck
        self.log = []
        self.travelling = True
        try:
            any(self.look() for _ in range(5))
            self.check(edge=True)
            if not self.sure:
                raise Halt(WHICH)
            # before moving: can it go there?
            end = self.find_path(self.pos, self.goal, reach)[-1]
            if self.fully_visible() and np.hypot(*(end - self.pos)) < arrive:
                self.msg = "it is already there"
                return True
            self.send("m 1")  # walking pace, whatever the phone chose before
            self.stand_up()
            if any(self.edges()):
                self.step_in()
            if self.offset is None:
                self.msg = "checking where it points"
                self.find_facing()
            self.msg = "on the way"
            planned = time.monotonic()  # when there was last a free way
            while True:
                self.look()
                self.check()
                facing = self.facing()
                if not self.fully_visible() or facing is None:
                    continue  # the last stick goes on, for STICK_LASTS at most
                now = time.monotonic()
                try:
                    self.route = self.find_path(self.pos, self.goal, reach)
                    planned = now
                except Halt:
                    # a shadow can close the way for a moment: waits standing still
                    self.release()
                    progress = []
                    if now - planned > 2:
                        raise
                    continue
                d = self.route[0] - self.pos
                distance = np.hypot(*d)
                if len(self.route) == 1 and distance < arrive:
                    self.release()
                    time.sleep(0.8)
                    self.look()
                    self.check()
                    if np.hypot(*(self.route[0] - self.pos)) < arrive:
                        self.msg = "arrived, %.0f cm from the point" % (
                            np.hypot(*(self.goal - self.pos)) * SQUARE_CM
                        )
                        return True
                    progress = []
                    continue  # it slid away while it was stopping
                error = wrap(np.degrees(np.arctan2(d[1], d[0])) - facing)
                # far off: turn on the spot; otherwise walk and steer
                turning = self.stick is not None and self.stick[1] == 0
                if abs(error) > (20 if turning else 38):
                    stick = (float(np.sign(error) * np.clip(abs(error) / 70, 0.45, 1)), 0)
                elif abs(error) < 8:
                    stick = (0.0, 1.0)
                else:
                    # below 0.35 the robot takes it for a straight walk and keeps its heading
                    stick = (float(np.sign(error) * np.clip(abs(error) * 0.018, 0.35, 0.6)), 1.0)
                self.drive(stick)
                progress.append((now, self.pos.copy(), self.heading))
                progress = [q for q in progress if now - q[0] < 3.2]
                if (
                    now - progress[0][0] > 2.9
                    and np.hypot(*(progress[-1][1] - progress[0][1])) < 0.1
                    and max(abs(wrap(q[2] - progress[0][2])) for q in progress) < 12
                ):
                    raise Halt("it walks but does not move on: stuck, or not the robot")
                self.log.append(
                    (
                        round(now - t0, 2),
                        *self.pos.round(2).tolist(),
                        round(facing),
                        round(error),
                        *[round(v, 2) for v in stick],
                    )
                )
                # while it walks straight, correct the facing we believe in
                straight.append((now, self.pos.copy(), self.heading))
                straight = [q for q in straight if now - q[0] < 1.6]
                if (
                    stick[1] == 1
                    and len(straight) > 4
                    and np.hypot(*(straight[-1][1] - straight[0][1])) > 0.22
                    and max(abs(q[2] - self.heading) for q in straight) < 8
                ):
                    v = straight[-1][1] - straight[0][1]
                    self.corrections += 1
                    wrong = wrap(float(np.degrees(np.arctan2(v[1], v[0]))) - facing)
                    self.offset += (0.3 if self.corrections < 8 else 0.1) * wrong
        except Halt as x:
            self.msg = "stopped: " + str(x)
            if self.fallen:
                self.stop()
            elif self.order == self.trip and self.body.get("stops") != self.stops:
                self.cut()  # its STOP may have come just before our "stand up"
            return False
        except BaseException:
            self.stop()
            raise
        finally:
            self.release()
            self.travelling = False
            self.save_memory()

    def draw(self):
        """The webcam image with what the navigator knows.

        Obstacles in red, route in green, goal in orange, robot in yellow, its facing in blue.
        """
        image = cv2.convertScaleAbs(self.image, alpha=1.45, beta=6)
        red = image.copy()
        red[self.mask > 0] = (60, 60, 230)
        image = cv2.addWeighted(image, 0.7, red, 0.3, 0)

        def pixel(p):
            return tuple(int(v) for v in np.clip(self.map.to_image(p), -3000, 3000))

        # copies: another thread can forget the robot while we draw
        route, pos, box, facing = self.route, self.pos, self.box, self.facing()
        if route and pos is not None:
            cv2.polylines(
                image,
                [np.array([pixel(pos)] + [pixel(v) for v in route], np.int32)],
                False,
                (0, 190, 0),
                5,
            )
        if self.goal is not None:
            cv2.circle(image, pixel(self.goal), 15, (0, 140, 255), 4)
        # not clear which one is the robot: all the things that could be it
        boxes = [box] if self.sure and box is not None else [k["box"] for k in self.candidates]
        for frame in boxes:
            x, y, w, h = [int(v) for v in frame]
            cv2.rectangle(image, (x, y), (x + w, y + h), (0, 220, 255), 3)
        if facing is not None and pos is not None:
            a = np.radians(facing)
            tip = pixel(pos + np.array([np.cos(a), np.sin(a)]) * 0.6)
            cv2.arrowedLine(image, pixel(pos), tip, (255, 90, 0), 5, tipLength=0.3)
        return image
