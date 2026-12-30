#!/usr/bin/env python3
"""The phone page (phone-page.h) and the advanced one (captive-portal.h) in a real browser with a
fake robot. Nothing is sent to a real one.

Usage: test_page.py [main|advanced] [phone-page.h]      without main or advanced: both pages
       ONLY=REGEX test_page.py ...      only the tests with that in their name, for example ONLY=pin
Needs playwright and Google Chrome.
"""

import hashlib
import os
import re
import sys
from pathlib import Path

from playwright.sync_api import sync_playwright

HERE = os.path.dirname(os.path.abspath(__file__))
PAGES = [a for a in sys.argv[1:] if a in ("main", "advanced")] or ["main", "advanced"]
SOURCE = next(
    (a for a in sys.argv[1:] if a not in PAGES), os.path.join(HERE, "../sesame-s3zero/phone-page.h")
)
HTML = re.search(r'R"HTML\((.*?)\)HTML"', Path(SOURCE).read_text(), re.S).group(1)
MAP_SOURCE = os.path.join(os.path.dirname(SOURCE), "map-page.h")
MAP_JS = re.search(r'R"MAP\((.*?)\)MAP"', Path(MAP_SOURCE).read_text(), re.S).group(1)
ADVANCED = os.path.join(os.path.dirname(SOURCE), "captive-portal.h")
ADVANCED_HTML = re.search(r"rawliteral\((.*)\)rawliteral", Path(ADVANCED).read_text(), re.S).group(
    1
)
MAIN_PASSWORD = "main password, " + "x" * 48 + " "  # 64 characters, the longest the robot stores
NUMBER = "0123456789abcdef"  # the one that the robot sends with its question
PROOF = "=" + hashlib.sha256(f"{NUMBER}:{MAIN_PASSWORD}".encode()).hexdigest()

# Same rules as onDriveMessage() in drive.h. LOG = messages received by the robot.
FAKE_ROBOT = """<script>
const LOG = [], sockets = [];
const robot = {
  command: '', dbm: -55, gait: 1, light: 2, percent: 80, volts: '0.0', lowPower: 0, theme: 0, language: %d,
  blocked: false,  // somebody else pressed STOP while this phone was driving
  stops: 0,
  place: [0, 0, 0, 1, 1, 1],  // x, y, direction, sure, number of the start, number of the map
  tail: 0, life: 0, pan: 0, roof: 0, front: -1, grip: 0, legs: 0,
  pin: localStorage.pin || '', away: localStorage.away == '1', errors: 0, canSave: true, every: +localStorage.every || 1000,
};
window.WebSocket = class {
  constructor() {
    this.readyState = 0;
    this.bufferedAmount = 0;
    this.verified = false;
    sockets.push(this);
    setTimeout(() => {
      this.readyState = 1;
      this.onopen();
      if (this.locked()) this.answer('#1 %s');
      this.status();
    }, 20);
  }
  locked() { return robot.pin.length == 4 && robot.away && !this.verified }
  answer(data) { if (this.readyState == 1) this.onmessage({ data }) }
  news() {
    const { command, dbm, gait, light, percent, volts, lowPower, theme, language, pin, stops, place, tail, life, pan, roof, front, grip, legs } = robot;
    this.answer([command, dbm, gait, light, percent, volts, lowPower, theme, language, pin ? 1 : 0, stops, ...place, tail, life, pan, 0, roof, front, grip, legs]
      .join('|'));
  }
  status() {
    if (this.readyState != 1) return;
    this.news();
    setTimeout(() => this.status(), robot.every);
  }
  send(message) {
    LOG.push(message);
    if (message[0] == 'n') {
      const key = message.slice(2), right = key == robot.pin || key == '%s';
      this.verified = robot.errors < 5 && right;
      if (!right) robot.errors++;
      return this.answer(!this.locked() ? '#0' : (robot.errors >= 5 ? '#3 ' : '#2 ') + '%s');
    }
    if (this.locked() && message[0] != 's') return this.answer('#1 %s');
    if (message[0] == 'N') return this.answer(robot.canSave ? '#6' : '#7');
    if ('rs'.includes(message[0])) robot.command = '', robot.blocked = false;
    if (message[0] == 's') robot.stops++, this.news();
    const [, x, y, stops] = message.split(' ');
    if (message[0] == 'g' && !robot.blocked && (stops || robot.stops) == robot.stops)
      robot.command = x == 0 && y == 0 ? '' : 'drive';
    if (message[0] == 'w') {
      if (robot.canSave) robot.pin = localStorage.pin = message == 'w -' ? '' : message.slice(2);
      this.verified = robot.canSave;
      this.answer(robot.canSave ? '#4' : '#5');
    }
    if (message[0] == 'i') robot.language = +message[2];
    if (message[0] == 't') robot.theme = +message[2];
    if (message[0] == 'l') robot.light = +message[2];
    if (message[0] == 'm') robot.gait = +message[2];
    if (message[0] == 'u') robot.tail = +message[2];
    if (message[0] == 'j') robot.life = +message[2];
    if (message[0] == 'o') robot.roof = +message[2];
    if (message[0] == 'D') robot.front = +message[2];
    if (message[0] == 'G') robot.grip = +message[2];
    if (message[0] == 'L') robot.legs = +message[2];
    if (/^v -?\\d/.test(message)) robot.pan = +message.slice(2);
  }
  close() {
    this.readyState = 3;
    setTimeout(() => this.onclose(), 0);
  }
};
const socketNow = () => sockets[sockets.length - 1];
</script>"""

failures = []


def check(name, good, detail=""):
    print("ok   " if good else "WRONG", name, "" if good else detail)
    if not good:
        failures.append(name)


class Phone:
    """One phone with the page open."""

    def __init__(self, browser, italian=True, width=375, height=740):
        self.errors = []
        self.requests = []
        self.context = browser.new_context(
            viewport={"width": width, "height": height},
            is_mobile=True,
            has_touch=True,
            locale="it-IT" if italian else "en-US",
        )
        self.context.set_default_timeout(3000)
        self.page = self.context.new_page()
        self.page.on("pageerror", lambda e: self.errors.append(str(e)))
        self.touch = self.context.new_cdp_session(self.page)
        self.map = {"obstacles": [], "trail": [[0, 0]]}  # the answer of /map
        self.map_js = MAP_JS  # None: the script does not arrive
        self.body = {"sensor": True, "tilt": 0}  # the answer of /body
        self.html = HTML.replace(
            "<script>",
            FAKE_ROBOT % (0 if italian else 1, NUMBER, PROOF, NUMBER, NUMBER) + "<script>",
            1,
        )
        self.page.route("**/*", self.serve)
        self.open()

    def serve(self, route):
        url = route.request.url.replace("http://robot.test", "")
        self.requests.append(url)
        if url == "/map.js" and self.map_js is None:
            route.abort()
        elif url == "/map.js":
            route.fulfill(body=self.map_js, content_type="text/javascript; charset=utf-8")
        elif url in ("/map", "/body"):
            route.fulfill(json=self.map if url == "/map" else self.body)
        else:
            route.fulfill(body=self.html, content_type="text/html; charset=utf-8")

    def open(self):
        self.page.goto("http://robot.test/")
        self.wait(100)

    def wait(self, ms):
        self.page.wait_for_timeout(ms)

    def run(self, script):
        return self.page.evaluate(script)

    def log(self, all=False):
        """The messages since the last call; without the number of STOPs, or of the STOP, at their end."""
        log = self.run("LOG.splice(0)")
        return log if all else [re.sub(r"^(g .* .*|p \w+|z|s) .*", r"\1", m) for m in log]

    def text(self, id):
        return self.page.inner_text("#" + id)

    def locked(self):
        return self.page.is_visible("#pinScreen")

    def cookie(self):
        return self.run("document.cookie")

    def away(self, pin="", cookie=""):
        """Opens the page again as on the robot's own network."""
        self.context.clear_cookies()
        self.run(f"localStorage.away = '1'; localStorage.pin = '{pin}'")
        if cookie:
            self.run(f"document.cookie = 'pin={cookie};path=/'")
        self.open()

    def finger(self, kind, id, x=0.5, y=0.5, number=0):
        """One finger on an element, x and y from 0 to 1."""
        box = self.page.locator("#" + id).bounding_box()
        point = {"x": box["x"] + box["width"] * x, "y": box["y"] + box["height"] * y, "id": number}
        self.touch.send("Input.dispatchTouchEvent", {"type": kind, "touchPoints": [point]})

    def hold_stick(self):
        """Finger on the stick, all the way forward."""
        self.finger("touchStart", "joystick", 0.5, 0.05)
        self.wait(300)

    def lift(self):
        self.touch.send("Input.dispatchTouchEvent", {"type": "touchEnd", "touchPoints": []})
        self.wait(300)

    def close(self, name):
        check(name + ": no page errors", not self.errors, self.errors)
        self.context.close()


def on_screen(phone, id):
    """Whether the element is all inside the screen, with nothing on top of it."""
    return phone.run(f"""(() => {{
      const e = document.getElementById('{id}');
      if (!e) return false;
      const b = e.getBoundingClientRect();
      const top = document.elementFromPoint(b.left + b.width / 2, b.top + b.height / 2);
      return b.width > 0 && b.top >= 0 && b.bottom <= innerHeight && b.right <= innerWidth && top === e;
    }})()""")


# Texts at the top that are one on the other.
OVERLAP = """(() => {
  const boxes = ['statusText', 'battery', 'signal'].map(id => {
    const range = document.createRange();
    range.selectNodeContents(document.getElementById(id));
    return range.getBoundingClientRect();
  }).filter(b => b.width);
  const over = (a, b) => a.right > b.left && b.right > a.left && a.bottom > b.top + 1 && b.bottom > a.top + 1;
  return boxes.some((a, i) => boxes.slice(i + 1).some(b => over(a, b)));
})()"""


def test_layout(browser, italian, width):
    name = f"{'Italian' if italian else 'English'} {width} px"
    phone = Phone(browser, italian, width, 568 if width == 320 else 740)
    # The two of the PIN are measured inside their page, which can be swiped away and scrolled.
    places = """JSON.stringify(['joystick', 'stop', 'newPin', 'savePin'].map(id => {
      const b = document.getElementById(id).getBoundingClientRect(), page = document.getElementById('settings');
      const p = id.endsWith('Pin') ? page.getBoundingClientRect() : { left: 0, top: 0 };
      return [b.left - p.left, b.top - p.top + (id.endsWith('Pin') ? page.scrollTop : 0), b.width, b.height].map(Math.round);
    }))"""
    first = phone.run(places)
    jumps = []

    def look(what):
        if phone.run(places) != first:
            jumps.append(what)
        if phone.run("document.documentElement.scrollWidth > innerWidth"):
            jumps.append(what + " (too wide)")

        if phone.run(OVERLAP):
            jumps.append(what + " (texts on top of each other)")

    states = [
        f"robot.command = '{c}'"
        for c in ["drive", "race", "square", "box", "stretch", "bow", "level"]
    ]
    states += ["robot.command = ''; robot.lowPower = 1", "robot.lowPower = 0; robot.percent = 5"]
    states += ["robot.percent = 100; robot.dbm = -65", "robot.dbm = -80", "robot.dbm = 0"]
    states += ["robot.volts = '7.9'", "robot.percent = -1", "robot.pin = '4826'", "robot.pin = ''"]
    states += ["robot.theme = 1", "robot.theme = 0"]
    for state in states:
        phone.run(state + "; socketNow().status()")
        look(state)
    phone.run("robot.canSave = false")
    phone.page.fill("#newPin", "4826")
    phone.page.click("#savePin")
    phone.run("scrollTo(0, 0)")  # down there STOP does not scroll away with the page
    look("PIN not saved")
    phone.run("socketNow().close()")
    phone.wait(50)
    look("not connected")
    check(name + ": nothing jumps", not jumps, jumps)
    cut = "[...document.querySelectorAll('button')].filter(e => e.scrollWidth > e.clientWidth + 1).length"
    check(name + ": every text fits in its button", phone.run(cut) == 0)
    if italian:
        same = """[...document.querySelectorAll('button,h2,a,p,#joystick b')].map(e => e.textContent)
          .filter(text => text && document.body.innerHTML.includes(text) && ITALIAN[text]
                          && ITALIAN[text] != text)"""
        check(name + ": all in Italian", phone.run(same) == [], phone.run(same))

    phone.away("4826")
    check(name + ": asks for the PIN", phone.locked())
    check(name + ": STOP on the PIN screen", on_screen(phone, "pinStop"))
    # With the keyboard open about half of the screen is left.
    phone.page.set_viewport_size({"width": width, "height": 320})
    check(name + ": STOP next to the keyboard", on_screen(phone, "pinStop"))
    check(name + ": the PIN field next to the keyboard", on_screen(phone, "pinInput"))
    phone.close(name)


def test_stick(browser):
    phone = Phone(browser)
    phone.hold_stick()
    log = phone.log()
    check("stick: forward", len(log) > 1 and set(log) == {"g 0.00 1.00"}, log)
    phone.lift()
    check("finger lifted: gentle end, never the emergency STOP", phone.log()[-1:] == ["r"])
    phone.wait(300)
    check("finger lifted: then silence", phone.log() == [])
    phone.finger("touchStart", "joystick")
    phone.wait(300)
    log = phone.log()
    check("finger in the centre: stands, no STOP", log and set(log) == {"g 0.00 0.00"}, log)
    phone.lift()
    phone.log()

    phone.hold_stick()
    phone.log()
    phone.finger("touchStart", "stop", number=1)
    phone.finger("touchEnd", "stop", number=1)
    phone.finger("touchMove", "joystick", 0.6, 0.1)
    phone.wait(400)
    log = phone.log()
    after = log[log.index("s") :] if "s" in log else None
    check("STOP with a second finger", after is not None, log)
    check("STOP: nothing after it, the first finger is still down", after and set(after) == {"s"})
    phone.lift()
    check("STOP: nothing when the first finger is lifted", not set(phone.log()) - {"s"})
    phone.page.tap("#stop")
    check("STOP alone", set(phone.log()) == {"s"})
    box = phone.page.locator("#joystick").bounding_box()
    phone.page.mouse.move(box["x"] + box["width"] / 2, box["y"] + 20)
    for button, moves in {"left": True, "right": False}.items():
        phone.log()
        phone.page.mouse.down(button=button)
        phone.wait(300)
        log = phone.log()
        check(f"{button} mouse button on the stick", bool(log) == moves, log)
        phone.page.mouse.up(button=button)
    phone.close("stick")


def test_sideways(browser):
    """The button in the corner: left and right walk sideways instead of turning."""
    phone = Phone(browser)
    page = phone.page
    phone.finger("touchStart", "joystick", 0.95, 0.5)
    phone.wait(300)
    check("stick to the right: turns", set(phone.log(True)) == {"g 1.00 0.00 0"})
    phone.lift()
    phone.log()
    check("sideways: the stick says turn", page.inner_text("#joystick").split().count("gira") == 2)
    check(
        "sideways: the button is in view",
        phone.run("""(() => {
      const b = document.getElementById('across').getBoundingClientRect();
      return document.elementFromPoint(b.left + b.width / 2, b.top + b.height / 2).closest('#across') !== null })()"""),
    )
    page.tap("#across")
    check("sideways: it moves nothing", phone.log() == [])
    check("sideways: the stick says so", page.inner_text("#joystick").split().count("lato") == 2)
    phone.finger("touchStart", "joystick", 0.95, 0.5)
    phone.wait(300)
    check("sideways: to the right without turning", set(phone.log(True)) == {"g 0.00 0.00 0 1.00"})
    phone.lift()
    phone.log()
    phone.hold_stick()
    check("sideways: straight ahead as always", set(phone.log(True)) == {"g 0.00 1.00 0"})
    phone.lift()
    page.tap("#across")
    phone.finger("touchStart", "joystick", 0.05, 0.5)
    phone.wait(300)
    check("sideways off: turns again", phone.log(True)[-1:] == ["g -1.00 0.00 0"])
    phone.lift()
    phone.close("sideways")


def test_thighs(browser):
    phone = Phone(browser)
    page = phone.page
    page.tap("nav button:text-is('Opzioni')")
    phone.wait(600)
    page.tap("[data-legs='1']")
    check("thighs: the robot is told", phone.log() == ["L 1"])
    phone.wait(1200)
    check("thighs: marked", page.get_attribute("[data-legs='1']", "class") == "on")
    phone.close("thighs")


def test_stop_both_ways(browser):
    """Each STOP leaves once on the WebSocket and once over HTTP, with the same number."""
    phone = Phone(browser)

    def stops(press):
        phone.log()
        phone.requests.clear()
        press()
        phone.wait(100)
        return phone.log(all=True), [r.split("stop=")[1] for r in phone.requests if "stop=" in r]

    numbers = set()
    for name, press in {
        "touch": lambda: phone.page.tap("#stop"),
        "mouse": lambda: phone.page.click("#stop"),
        "keyboard": lambda: phone.page.press("#stop", "Enter"),
    }.items():
        sent, asked = stops(press)
        good = len(sent) == len(asked) == 1 and sent == ["s " + asked[0]] and asked[0].isdigit()
        check(f"STOP, {name}: once on both ways, same number", good, (sent, asked))
        numbers |= set(asked)
    check("STOP: every time another number", len(numbers) == 3, numbers)
    # The network is so slow that the WebSocket is full, or it looks open but the robot is not there any more.
    phone.run("socketNow().bufferedAmount = 500")
    sent, asked = stops(lambda: phone.page.tap("#stop"))
    check(
        "STOP on a WebSocket that is stuck: both ways", len(sent) == len(asked) == 1, (sent, asked)
    )
    phone.close("STOP on both ways")


def test_stop_always(browser):
    """STOP with the other hand busy, with a thumb that slides onto it, twice in a row."""
    phone = Phone(browser, False, 390, 844)
    page = phone.page
    page.tap("nav button:text-is('Moves')")
    phone.wait(600)
    phone.run("""window.canceled = 0;
      document.getElementById('moves').addEventListener('pointercancel', () => canceled++)""")
    points = [{"x": 100, "y": 400, "id": 0}]
    phone.touch.send("Input.dispatchTouchEvent", {"type": "touchStart", "touchPoints": points})
    for y in range(390, 320, -10):
        points = [{"x": 100, "y": y, "id": 0}]
        phone.touch.send("Input.dispatchTouchEvent", {"type": "touchMove", "touchPoints": points})
        phone.wait(20)
    phone.log()
    points += [{"x": 200, "y": 815, "id": 1}]
    phone.touch.send("Input.dispatchTouchEvent", {"type": "touchStart", "touchPoints": points})
    phone.wait(100)
    check("STOP always: while a list scrolls", phone.run("canceled") and phone.log() == ["s"])
    phone.lift()

    phone.requests.clear()
    phone.hold_stick()
    phone.finger("touchMove", "stop")
    phone.wait(300)
    log = phone.log()
    check("STOP always: the thumb slides onto it", log[-1:] == ["s"] and log.count("s") == 1, log)
    check(
        "STOP always: also over HTTP",
        sum("/cmd?stop=" in r for r in phone.requests) == 1,
        phone.requests,
    )
    phone.lift()

    phone.log()
    phone.hold_stick()
    page.set_viewport_size({"width": 844, "height": 390})
    phone.wait(300)
    log = phone.log()
    check(
        "STOP always: phone turned, the stick is let go",
        log[-1:] == ["r"] and log.count("r") == 1,
        log,
    )
    phone.lift()
    page.set_viewport_size({"width": 390, "height": 844})

    phone.run("robot.stops++; robot.stops++")  # as if the first answer came between two presses
    page.tap("#stop")
    phone.wait(100)
    phone.run("robot.stops++; socketNow().news()")
    phone.wait(300)
    check(
        "STOP always: two presses are both mine",
        "motors off" in phone.text("statusText"),
        phone.text("statusText"),
    )
    phone.close("STOP always")

    phone = Phone(browser, False)
    phone.context.add_init_script("""Object.defineProperty(window, 'localStorage',
      { get() { if (window.LOG_READY) throw new DOMException('no', 'SecurityError'); return {} } })""")
    phone.html = phone.html.replace(
        "const socketNow", "window.LOG_READY = true;\nconst socketNow", 1
    )
    phone.open()
    phone.log()
    phone.hold_stick()
    check("no site data: it drives", "g 0.00 1.00" in phone.log())
    phone.lift()
    phone.close("no site data")


def test_stopped_elsewhere(browser):
    """STOP from another phone, or a fall: the page lets the stick go, only a new touch counts."""
    phone = Phone(browser)
    phone.finger("touchStart", "joystick")
    phone.wait(2500)
    phone.finger("touchMove", "joystick", 0.5, 0.05)
    phone.wait(1000)
    log = phone.log()
    check("finger still in the centre, then pushed: walks", log[-1:] == ["g 0.00 1.00"], log[-3:])
    phone.wait(1500)
    check("held for a while: goes on walking", phone.log()[-1:] == ["g 0.00 1.00"])
    phone.run("robot.command = ''; robot.blocked = true; socketNow().status()")
    log = phone.log()
    check("stopped by somebody else: lets the stick go", log[-1:] == ["r"], log[-3:])
    phone.finger("touchMove", "joystick", 0.6, 0.1)
    phone.wait(1500)
    log = phone.log()
    check("stopped by somebody else: then silence", log == [], log)
    phone.lift()
    phone.hold_stick()
    check("a new touch: walks again", "g 0.00 1.00" in phone.log())
    # A STOP in the first moments of a touch: noticed with the news after that.
    phone.lift()
    phone.hold_stick()
    phone.run("robot.command = ''; robot.blocked = true; socketNow().status()")
    phone.wait(2300)
    phone.log()
    phone.wait(400)
    log = phone.log()
    check("stopped right after the touch: lets the stick go", log == [], log)
    phone.close("stopped elsewhere")


def test_number_of_stops(browser):
    """The stick carries the number of STOPs known when the finger went down: the robot ignores an old one."""
    phone = Phone(browser)
    phone.hold_stick()
    phone.run("robot.stops = 7; socketNow().status()")
    phone.wait(300)
    log = phone.log(all=True)
    check("a held finger keeps the number of its touch", set(log) == {"g 0.00 1.00 0"}, log)
    phone.lift()
    phone.hold_stick()
    log = phone.log(all=True)
    check("a new touch has the new number", log[-1:] == ["g 0.00 1.00 7"], log)
    phone.lift()
    phone.log()

    def press_all():
        for command in ("p up", "p dance", "z", "f happy"):
            phone.page.tap(f"[data-command='{command}']")
        return phone.log(all=True)

    log = press_all()
    check(
        "the moves have it too, the faces do not",
        log == ["p up 7", "p dance 7", "z 7", "f happy"],
        log,
    )
    phone.page.tap("#stop")
    phone.log()
    log = press_all()
    check(
        "after a STOP the moves have the new number", log[:3] == ["p up 8", "p dance 8", "z 8"], log
    )
    # a new connection, no news yet
    phone.run("WebSocket.prototype.status = () => {}; socketNow().close()")
    phone.wait(900)
    phone.hold_stick()
    phone.lift()
    log = phone.log(all=True)
    check("no news from this connection yet: the stick does nothing", log == [], log)
    log = press_all()
    check("no news from this connection yet: no moves", log == ["f happy"], log)
    phone.close("number of stops")


def test_stop_in_view(browser):
    """STOP is on the screen wherever the page has been scrolled, also with the phone on its side."""
    sizes = ((390, 664), (375, 548), (360, 640), (320, 454), (750, 342), (844, 390), (568, 232))
    for width, height in sizes:
        name = f"STOP on the screen, {width}x{height}: "
        phone = Phone(browser, False, width, height)
        check(name + "just opened", on_screen(phone, "stop"))
        stick = """(() => {
          const s = document.getElementById('stop').getBoundingClientRect();
          const j = document.getElementById('joystick').getBoundingClientRect();
          const wide = Math.min(s.right, j.right) - Math.max(s.left, j.left);
          const high = Math.min(s.bottom, j.bottom) - Math.max(s.top, j.top);
          return wide > 0 && high > 0 ? Math.round(high / j.height * 100) : 0;
        })()"""
        covered = phone.run(stick)
        check(name + "does not cover the stick", covered == 0, f"{covered}% of it")
        for command in ("p race", "p dance", "p crab", "f normal"):
            button = f"[data-command='{command}']"
            phone.run(f"document.querySelector(`{button}`).scrollIntoView({{ block: 'center' }})")
            phone.page.tap(button)
            check(name + "after " + command, on_screen(phone, "stop") and command in phone.log())
        phone.run("scrollTo(0, document.body.scrollHeight + 9999)")
        check(name + "at the end of the page", on_screen(phone, "stop"))
        phone.page.tap("#stop")
        check(name + "works from there", "s" in phone.log())
        phone.close(name)


# What can be ordered with a button: nothing gets lost when the page changes.
ORDERS = """p up|p down|p home|h|z|c|p turns|d|p level|p race|p box|p wag|p stretch|p spin|p square|p sleep|p wave|p dance
|p bow|p point|p pushup|p shake|p cute|p shrug|p swim|p worm|p crab|f happy|f love|f surprised|f sad|f angry|f sleepy
|f curious|f wink|f confused|f normal|p something|p demo|p getup|v s|v 0|p pick|p place|K o|K c|N|N -""".replace(
    "\n", ""
).split("|")


def test_pages(browser):
    """Four pages above, stick and STOP always below."""
    phone = Phone(browser, False)
    page = phone.page
    orders = phone.run(
        "[...document.querySelectorAll('[data-command]')].map(b => b.dataset.command)"
    )
    check(
        "pages: every order has its button",
        sorted(orders) == sorted(ORDERS),
        set(orders) ^ set(ORDERS),
    )
    for number, title in enumerate(("Map", "Moves", "Faces", "Settings")):
        page.tap(f"nav button:text-is('{title}')")
        phone.wait(600)
        shown = phone.run(
            "[...document.querySelectorAll('section')].map(s => Math.round(s.getBoundingClientRect().left))"
        )
        check(f"pages: {title}", shown[number] == 0, shown)
        check(
            f"pages: {title}, stick and STOP",
            on_screen(phone, "stop") and on_screen(phone, "joystick"),
        )
    phone.log()
    page.tap("nav button:text-is('Moves')")
    phone.wait(600)
    phone.hold_stick()
    check(
        "pages: only the floor while driving",
        not page.is_visible("nav") and phone.log()[-1:] == ["g 0.00 1.00"],
    )
    phone.lift()
    phone.wait(500)
    check("pages: back after driving", page.is_visible("nav") and phone.log()[-1:] == ["r"])
    left = "document.getElementById('joystick').getBoundingClientRect().left < 100"
    check("pages: stick on the left", phone.run(left))
    page.tap("nav button:text-is('Settings')")
    page.tap("[data-hand='1']")
    check("pages: stick on the right", not phone.run(left) and phone.log() == [])
    phone.open()
    check("pages: the phone remembers the side", not phone.run(left))
    phone.close("pages")


def test_what_it_does(browser):
    """The page says what the robot is doing, whether it has heard and what is wrong."""
    phone = Phone(browser, False)
    page = phone.page
    phone.run("robot.command = 'race'; socketNow().news()")
    check(
        "says: the move",
        phone.text("statusText").lower() == "ready, set, go!",
        phone.text("statusText"),
    )
    check("says: the time left", re.search(r"\d s left", phone.text("time")), phone.text("time"))
    phone.run("robot.command = ''; socketNow().news()")
    check(
        "says: the move is over",
        phone.text("statusText") == "Connected" and not page.is_visible("#time"),
    )

    phone.run("document.querySelector(`[data-command='p wave']`).click()")
    phone.wait(100)
    check("says: asking", phone.text("statusText").startswith("Asking"), phone.text("statusText"))
    phone.wait(2600)
    check(
        "says: it did not start",
        "did not start" in phone.text("statusText"),
        phone.text("statusText"),
    )

    phone.body = {"sensor": True, "tilt": 90}
    phone.run("robot.stops++; socketNow().news()")
    phone.wait(500)
    check(
        "says: it fell",
        phone.text("statusText") == "I fell" and "Put me upright" in phone.text("notice"),
    )
    phone.body = {"sensor": True, "tilt": 2}
    phone.wait(2000)
    check("says: upright again", not page.is_visible("#notice"))

    phone.run("socketNow().send = () => {}")  # looks open, but nothing arrives any more
    page.tap("#stop")
    phone.wait(300)
    check(
        "says: sending STOP", "Sending STOP" in phone.text("statusText"), phone.text("statusText")
    )
    phone.wait(1700)
    check("says: STOP not confirmed", "not confirmed" in phone.text("notice"))
    phone.run("robot.stops++; socketNow().news()")
    phone.wait(300)
    check(
        "says: STOP confirmed",
        not page.is_visible("#notice") and "Stopped" in phone.text("statusText"),
    )
    phone.close("says")


def test_new_parts(browser):
    """The camera that turns, the tail, what it does alone, the show."""
    phone = Phone(browser, False)
    page = phone.page
    page.tap("nav button:text-is('Moves')")
    phone.wait(600)
    check("camera: hidden until there is one", not page.is_visible("#pan"))
    page.tap("nav button:text-is('Settings')")
    phone.wait(600)
    page.tap("[data-camera='1']")
    check("camera: the robot is told", phone.log() == ["o 1"])
    phone.wait(1200)
    page.tap("nav button:text-is('Moves')")
    phone.wait(600)
    check("camera: slider and STOP", page.is_visible("#pan") and on_screen(phone, "stop"))
    box = page.locator("#pan").bounding_box()
    middle = box["y"] + box["height"] / 2
    page.touchscreen.tap(box["x"] + 12, middle)
    phone.wait(250)
    orders = [m for m in phone.log() if m[0] == "v"]
    check(
        "camera: on the left it looks left", len(orders) == 1 and int(orders[0][2:]) >= 70, orders
    )
    check(
        "camera: the page has not moved",
        phone.run("document.getElementById('pan').getBoundingClientRect().left") == box["x"],
    )
    phone.run("""for (let i = 0; i < 50; i++) setTimeout(() => {
      document.getElementById('pan').value = i; document.getElementById('pan').oninput() }, i * 10)""")
    phone.wait(900)
    orders = [m for m in phone.log() if m[0] == "v"]
    check(
        "camera: not too many orders, and the last one",
        3 <= len(orders) <= 8 and orders[-1] == "v -50",
        orders,
    )
    phone.run("robot.pan = 40")
    phone.wait(2800)
    check("camera: follows the robot", phone.run("document.getElementById('pan').value") == "-40")
    page.tap("[data-command='v s']")
    page.tap("[data-command='v 0']")
    check("camera: around and ahead", phone.log()[-2:] == ["v s", "v 0"])

    page.tap("[data-command='p something']")
    phone.run("robot.command = 'wag'; socketNow().news()")
    phone.wait(2700)
    check(
        "something: it has started",
        "did not" not in phone.text("statusText") and "wagging" in phone.text("statusText").lower(),
        phone.text("statusText"),
    )
    phone.run("robot.command = 'demo'; socketNow().news()")
    check(
        "show: says so",
        phone.text("statusText").lower() == "doing my show",
        phone.text("statusText"),
    )
    phone.run("robot.command = ''; socketNow().news()")

    phone.body = {"sensor": True, "tilt": 170}
    phone.run("robot.stops++; socketNow().news()")
    phone.wait(500)
    check(
        "tail: no button without a tail",
        page.is_visible("#notice") and not page.is_visible("#getUp"),
    )
    page.tap("nav button:text-is('Settings')")
    phone.wait(600)
    page.tap("[data-tail='1']")
    page.tap("[data-life='2']")
    check("tail and alone: the robot is told", phone.log()[-2:] == ["u 1", "j 2"])
    phone.wait(1300)
    check("tail: the button after a fall", page.is_visible("#getUp") and on_screen(phone, "stop"))
    page.tap("#getUp")
    orders = phone.log()
    check("tail: the order goes out", orders[-1:] == ["p getup"], orders)
    phone.body = {"sensor": True, "tilt": 2}
    phone.wait(2000)
    check("tail: standing, the button goes away", not page.is_visible("#getUp"))
    phone.open()
    check(
        "camera: the robot remembers it",
        phone.run("robot.roof = 1; socketNow().news(); !document.getElementById('camera').hidden"),
    )
    check("camera: not the move that would tip it over", phone.run("buttonOf('worm').hidden"))
    check(
        "obstacles: no choice without the sensor",
        phone.run("document.getElementById('frontSet').hidden"),
    )
    phone.run("robot.front = 2; robot.command = 'drive'; socketNow().news()")
    check(
        "obstacles: it says why it stands still",
        "in front" in phone.text("statusText"),
        phone.text("statusText"),
    )
    check(
        "obstacles: the choice with the sensor",
        phone.run("!document.getElementById('frontSet').hidden"),
    )
    phone.run("document.querySelector('[data-front=\"0\"]').click()")
    check("obstacles: the robot is told", phone.log()[-1:] == ["D 0"])
    check(
        "gripper: not there from the factory",
        phone.run("document.getElementById('gripper').hidden"),
    )
    phone.run("robot.command = ''; document.querySelector('[data-gripper=\"1\"]').click()")
    check("gripper: the robot is told", phone.log()[-1:] == ["G 1"])
    phone.run("socketNow().news()")
    check("gripper: its buttons", phone.run("!document.getElementById('gripper').hidden"))
    check(
        "gripper: no move that pushes it into the floor",
        phone.run(
            "['bow', 'pushup', 'shake', 'worm'].every(m => buttonOf(m).hidden) && !buttonOf('race').hidden"
        ),
    )
    for order in ("K o", "K c"):
        phone.run(f"document.querySelector('[data-command=\"{order}\"]').click()")
        check(f"gripper: {order}", phone.log()[-1:] == [order])
    phone.run("document.querySelector('[data-command=\"p pick\"]').click()")
    check("gripper: pick up", phone.log()[-1:][0].startswith("p pick"))
    phone.close("new parts")


def test_keys(browser):
    """The PIN on the keys of the page, without a keyboard that covers STOP."""
    phone = Phone(browser, False)
    phone.away("4826")

    def press(keys):
        return [phone.page.tap(f"#keys button:text-is('{key}')") for key in keys]

    press("1234")
    phone.wait(100)
    check("keys: wrong PIN", phone.locked() and "Wrong" in phone.text("pinError"))
    press("99")
    phone.page.tap("#keys button:text-is('Clear')")
    check("keys: clear", phone.page.input_value("#pinInput") == "")
    press("4826")
    phone.wait(100)
    check("keys: right PIN", not phone.locked() and phone.cookie() == "pin=4826")
    phone.close("keys")


def test_tiles(browser):
    """The phone remembers the size of the tiles; what it does not know becomes 40."""
    phone = Phone(browser, False)
    phone.page.tap("nav button:text-is('Settings')")
    phone.wait(600)
    phone.page.tap("[data-tile='30']")
    phone.open()
    check("tiles: remembered", phone.run("TILE") == 30, phone.run("TILE"))
    check(
        "tiles: the choice is lit",
        phone.run("document.querySelector(`[data-tile='30']`).className") == "on",
    )
    for wrong in ("0", "-5", "abc", "1e9"):
        phone.run(f"localStorage.tile = '{wrong}'")
        phone.open()
        check(f"tiles: {wrong} becomes 40", phone.run("TILE") == 40, phone.run("TILE"))
    phone.close("tiles")


def test_map(browser):
    """The map next to the joystick: it follows the news, turns with a finger, never touches stick and STOP."""
    phone = Phone(browser)
    picture = "document.getElementById('mapView').toDataURL()"
    colours = """(() => {  // how many dots of the canvas have this colour, within a few steps
      const v = document.getElementById('mapView'), d = v.getContext('2d').getImageData(0, 0, v.width, v.height).data;
      const count = (r, g, b) => { let n = 0; for (let i = 0; i < d.length; i += 4)
        n += Math.abs(d[i] - r) + Math.abs(d[i + 1] - g) + Math.abs(d[i + 2] - b) < 12 && d[i + 3] > 200; return n };
      return { robot: count(206, 210, 214), flag: count(0x3f, 0xbf, 0x6f), box: count(0xa0, 0x6a, 0x64) };
    })()"""
    phone.wait(300)
    seen = phone.run(colours)
    check("map: robot and start", seen["robot"] > 5 and seen["flag"] > 5 and not seen["box"], seen)
    check("map: no distance yet", "0,0 m" in phone.text("mapText"), phone.text("mapText"))
    phone.map = {"obstacles": [[60, 40, 15]], "trail": [[0, 0], [10, 40], [30, 90]]}
    before = phone.run(picture)
    phone.run("robot.place = [80, 120, -40, 1, 1, 2]; socketNow().news()")
    phone.wait(1500)
    seen = phone.run(colours)
    check("map: an obstacle put by the PC", seen["box"] > 5, seen)
    check("map: the robot moves", phone.run(picture) != before and "1,4 m" in phone.text("mapText"))
    still = phone.run(picture)
    phone.wait(300)
    check("map: then it stands still", phone.run(picture) == still)
    phone.run("document.querySelector(`[data-tile='60']`).click()")
    phone.wait(300)
    check("map: tiles of another size", phone.run(picture) != still and phone.run("TILE") == 60)
    check("map: their size is not for the robot", not [k for k in phone.log() if "60" in k])
    phone.run("document.querySelector(`[data-tile='40']`).click()")
    phone.wait(300)
    check("map: and back", phone.run(picture) == still)
    asked = phone.requests.count("/map")
    phone.run("socketNow().news(); socketNow().news()")
    phone.wait(100)
    check("map: asked again only when it changes", phone.requests.count("/map") == asked, asked)
    phone.log()

    # A finger turns it, also while another one holds the stick; STOP and stick go on as always.
    phone.finger("touchStart", "mapView", 0.3, 0.5)
    for x in (0.4, 0.5, 0.6):
        phone.finger("touchMove", "mapView", x, 0.5)
    phone.lift()
    check("map: a finger turns it", phone.run(picture) != still)
    check("map: turning it sends nothing", phone.log() == [])
    turned = phone.run("mapTurn")
    phone.hold_stick()
    box = phone.page.locator("#mapView").bounding_box()
    stick = phone.page.locator("#joystick").bounding_box()
    held = {"x": stick["x"] + stick["width"] / 2, "y": stick["y"] + stick["height"] * 0.05, "id": 0}
    for kind, x in (("touchStart", 0.3), ("touchMove", 0.4), ("touchMove", 0.6)):
        second = {"x": box["x"] + box["width"] * x, "y": box["y"] + 60, "id": 1}
        phone.touch.send("Input.dispatchTouchEvent", {"type": kind, "touchPoints": [held, second]})
    phone.wait(400)
    log = phone.log()
    check("map: turned while the stick is held", phone.run("mapTurn") != turned)
    check("map: the stick goes on meanwhile", set(log) == {"g 0.00 1.00"}, log)
    phone.lift()
    check("map: the stick is let go as always", phone.log()[-1:] == ["r"])

    phone.run("robot.stops = 3; socketNow().news()")
    phone.page.tap("#goHome")
    log = phone.log(all=True)
    check("map: back to the start, with the number of STOPs", log == ["p home 3"], log)
    phone.page.tap("text=La partenza è qui")
    check("map: start from here", phone.log(all=True) == ["h"])
    phone.run("robot.place = [80, 120, -40, 0, 1, 2]; socketNow().news()")
    lost = phone.page.is_disabled("#goHome") and "Non so" in phone.text("mapText")
    check("map: lost after a fall, no way back until a new start", lost, phone.text("mapText"))
    phone.run("robot.place = [0, 0, 0, 1, 2, 3]; socketNow().news()")
    phone.wait(100)
    check("map: a new start", phone.page.is_enabled("#goHome") and "0,0 m" in phone.text("mapText"))
    phone.close("map")

    # The script of the map does not arrive, or the robot program has no map: all the rest works.
    phone = Phone(browser)
    phone.map_js = None
    phone.open()
    phone.hold_stick()
    phone.lift()
    phone.page.tap("#stop")
    log = phone.log()
    check("without the map: stick and STOP work", "g 0.00 1.00" in log and "s" in log, log)
    phone.map_js = MAP_JS
    phone.open()
    phone.run("robot.place = []; socketNow().news()")
    phone.wait(100)
    phone.close("without the map")


def test_robot_drawing(browser):
    """The robot on the map is a solid thing: its eyes are seen from the front, never through its back."""
    phone = Phone(browser, False)
    white = """(() => {
      const all = mapView.getContext('2d').getImageData(0, 0, mapView.width, mapView.height).data;
      let sum = 0;
      for (let i = 0; i < all.length; i += 4) sum += [0, 1, 2, 3].every(k => all[i + k] == 255);
      return sum;
    })()"""
    seen = {}
    for direction in range(-180, 180, 30):
        phone.run(f"robot.place = [0, 0, {direction}, 1, 1, 1]; socketNow().news()")
        phone.run(f"drawn.direction = {direction}; drawSoon()")
        phone.wait(150)
        # How much it looks at us: 1 straight, 0 from the side, -1 it shows its back.
        towards = phone.run(f"-Math.cos({direction} * Math.PI / 180 - mapTurn)")
        seen[round(towards, 2)] = phone.run(white)
    check("drawing: eyes from the front", all(n > 8 for t, n in seen.items() if t > 0.5), seen)
    check(
        "drawing: no eyes through the back", all(n == 0 for t, n in seen.items() if t < -0.2), seen
    )
    phone.close("drawing")


def test_page_left(browser):
    """Page hidden, closed or without focus: STOP if a finger is on the stick, otherwise nothing."""
    hide = """Object.defineProperty(document, 'hidden', { value: true, configurable: true });
      document.dispatchEvent(new Event('visibilitychange')); delete document.hidden"""
    events = {
        "hidden": hide,
        "closed": "window.dispatchEvent(new Event('pagehide'))",
        "without focus": "window.dispatchEvent(new Event('blur'))",
    }
    for name, event in events.items():
        phone = Phone(browser)
        phone.run(event)
        check(f"page {name}, no finger: nothing", phone.log() == [])
        phone.hold_stick()
        phone.run("LOG.length = 0; " + event)
        phone.wait(400)
        log = phone.log()
        check(f"page {name}, finger on the stick: STOP", set(log) == {"s"}, log)
        phone.lift()
        phone.close("page " + name)


def test_reconnect(browser):
    phone = Phone(browser)
    phone.hold_stick()
    phone.run("LOG.length = 0; socketNow().close()")
    phone.wait(1200)
    phone.finger("touchMove", "joystick", 0.6, 0.1)
    phone.wait(400)
    log = phone.log()
    check("connection back, finger never lifted: does not walk", log == [], log)
    phone.lift()
    phone.hold_stick()
    check("a new touch: walks", "g 0.00 1.00" in phone.log())
    phone.lift()
    phone.log()

    phone.run("socketNow().close()")
    phone.wait(100)
    phone.hold_stick()
    phone.wait(1000)
    log = phone.log()
    check("finger down while not connected: does not walk later", log == [], log)
    phone.lift()
    phone.run("socketNow().close()")
    phone.wait(50)
    phone.requests.clear()
    phone.page.tap("#stop")
    phone.wait(100)
    check(
        "STOP while not connected: over HTTP",
        any("/cmd?stop=" in r for r in phone.requests),
        phone.requests,
    )
    phone.close("reconnect")


def test_low_power(browser):
    """In low power the news comes every 5 s: the first touch must not look like a lost robot."""
    phone = Phone(browser)
    phone.run("localStorage.every = 5000")
    phone.page.clock.install(time=0)
    phone.open()
    phone.page.clock.pause_at(1)  # seconds
    # The last news is now more than 4 s old, the next one is not here yet.
    phone.page.clock.run_for(3700)
    phone.log()
    phone.finger("touchStart", "joystick", 0.5, 0.05)
    phone.page.clock.run_for(1500)
    check("low power: the first touch does not disconnect", phone.run("sockets.length") == 1)
    check("low power: the first touch walks", "g 0.00 1.00" in phone.log())
    phone.run("robot.every = 1e9")  # the robot has gone
    phone.page.clock.run_for(9000)
    check("robot silent while driving: connects again", phone.run("sockets.length") > 1)
    phone.close("low power")


def test_pin(browser, italian):
    name = "PIN, " + ("Italian: " if italian else "English: ")
    phone = Phone(browser, italian)
    page = phone.page

    def save(pin):
        page.fill("#newPin", pin)
        page.click("#savePin")
        phone.wait(50)

    remove, failed = ("Togli il PIN", "Non salvato") if italian else ("Remove PIN", "Not saved")
    phone.run("robot.canSave = false")
    save("4826")
    check(name + "robot cannot store it: no cookie", phone.cookie() == "", phone.cookie())
    check(name + "robot cannot store it: the page says so", phone.text("savePin") == failed)
    phone.run("robot.canSave = true; socketNow().bufferedAmount = 500")
    save("4826")
    check(name + "not sent: no cookie", phone.cookie() == "" and phone.text("savePin") == failed)
    phone.run("socketNow().bufferedAmount = 0")
    save("4826")
    check(name + "stored: cookie", phone.cookie() == "pin=4826", phone.cookie())
    check(name + "stored: the page says so", phone.text("savePin") == remove)
    save("")
    check(name + "removed", phone.run("robot.pin") == "" and phone.cookie() == "")

    phone.run("socketNow().send = message => LOG.push(message); 0")  # the robot is slow to answer
    phone.log()
    save("1234")
    save("5678")
    log = phone.log()
    phone.run("onPinReply('4')")
    check(name + "the second one waits for the answer", log == ["w 1234"], log)
    check(name + "the answer is for the first one", phone.cookie() == "pin=1234", phone.cookie())

    phone.away("4826", "4826")
    check(name + "this phone remembers it", not phone.locked() and "n 4826" in phone.log())
    phone.away("4826", "48261")
    check(name + "a longer cookie is not the PIN", phone.locked() and "n 4826" not in phone.log())
    page.tap("#pinStop") if page.query_selector("#pinStop") else None
    check(name + "STOP works from the PIN screen", "s" in phone.log() and phone.locked())
    page.fill("#pinInput", "1111")
    page.click("#pinEnter")
    wrong = "Sbagliato, riprova" if italian else "Wrong, try again"
    check(name + "wrong", phone.locked() and phone.text("pinError") == wrong)
    page.click("#pinForgot")
    page.fill("#pinInput", "")
    page.locator("#pinInput").press_sequentially(MAIN_PASSWORD)
    page.click("#pinEnter")
    phone.wait(50)
    log = phone.log()
    check(name + "a main password of 64 characters opens", not phone.locked(), log)
    check(
        name + "only its proof travels",
        f"n {PROOF}" in log and not any("main" in m for m in log),
        log,
    )
    check(name + "the main password is not kept", "main" not in phone.cookie())
    for text in ("", "a", "è" * 40, "x" * 55, "x" * 56, "x" * 64, "x" * 200):
        right = hashlib.sha256(text.encode()).hexdigest()
        check(name + f"sha256 of {len(text)} letters", phone.run(f"sha256({text!r})") == right)

    # The robot makes the password of its own Wi-Fi.
    phone.away()
    for stored, says in (
        (True, "Fatto" if italian else "Done"),
        (False, "Non" if italian else "Not"),
    ):
        phone.log()
        phone.run(
            f"robot.canSave = {str(stored).lower()}; document.querySelector('[data-command=\"N\"]').click()"
        )
        log = [m for m in phone.log() if m[0] == "N"]
        check(
            name + f"own Wi-Fi: {says}",
            log == ["N"] and phone.text("ownWifiText").startswith(says),
            log,
        )

    phone.away("4826")
    phone.run("robot.away = false; socketNow().close()")
    phone.wait(1000)
    check(name + "back on the home Wi-Fi: the PIN screen closes", not phone.locked())
    phone.away("4826")
    page.fill("#pinInput", "48")
    phone.run("socketNow().close()")
    phone.wait(1000)
    typed = page.input_value("#pinInput")
    check(name + "reconnected while typing: still there", phone.locked() and typed == "48")
    phone.close(name + "end")


# The robot as the advanced page meets it. LOG: what is sent.
FAKE_WEB = """<script>
const LOG = [], sockets = [];
const web = { status: 200, text: 'OK', slow: 0, stops: 7, news: true, waiting: 0, together: 0 };
window.fetch = (url, options) => {
  LOG.push(url + (options && options.keepalive ? ' keepalive' : ''));
  const answer = url == '/api/wifi/status' ? '{"connected":false}' : url == '/getSettings' ? '{"frameDelay":100}' : web.text;
  web.together = Math.max(web.together, ++web.waiting);
  return new Promise(resolve => setTimeout(() => {
    web.waiting--;
    resolve(new Response(answer, { status: web.status }));
  }, url.includes('motor=') ? web.slow : 0));
};
window.WebSocket = class {
  constructor() {
    this.readyState = 0;
    this.bufferedAmount = 0;
    sockets.push(this);
    setTimeout(() => {
      this.readyState = 1;
      this.onopen();
      this.news();
    });
    setInterval(() => this.news(), 1000);
  }
  news() {
    if (this.readyState == 1 && web.news) this.onmessage({ data: '|-55|1|2|-1|0.00|0|0|1|0|' + web.stops });
  }
  send(message) {
    LOG.push('socket ' + message);
    if (message[0] == 's') {
      web.stops++;
      this.news();
    }
  }
  close() {
    this.readyState = 3;
    setTimeout(() => this.onclose());
  }
};
</script>"""
STOP = {"socket s N", "/cmd?stop=N keepalive"}


class AdvancedPage(Phone):
    def serve(self, route):
        body = ADVANCED_HTML.replace("<script>", FAKE_WEB + "<script>", 1)
        route.fulfill(body=body, content_type="text/html; charset=utf-8")

    def arrow(self, kind, name="\u25b2"):
        box = self.page.locator(f"button:text-is('{name}')").bounding_box()
        point = {"x": box["x"] + box["width"] / 2, "y": box["y"] + box["height"] / 2}
        points = [point] if kind == "touchStart" else []
        self.touch.send("Input.dispatchTouchEvent", {"type": kind, "touchPoints": points})

    def log(self):
        """What was sent since the last call. The number of a STOP must be the same on both ways."""
        self.wait(100)
        log = self.run("LOG.splice(0)")
        numbers = [re.sub(r"\D", "", m) for m in log if re.search(r"stop=|socket s ", m)]
        if numbers[::2] != numbers[1::2] or not all(numbers):
            check("STOP: the same number on both ways", False, log)
        return [re.sub(r"(stop=|socket s )\d+", r"\1N", m) for m in log]


def ends_released(log, message="socket a 0 1 7"):
    return log[-1:] == ["socket r"] and set(log[:-1]) <= {message}


def test_advanced_arrows(browser):
    """An arrow must never leave the robot walking with no finger on it."""
    page = AdvancedPage(browser)
    for name, way in {"\u25b2": "0 1", "\u25bc": "0 -1", "\u25c0": "-1 0", "\u25b6": "1 0"}.items():
        page.arrow("touchStart", name)
        page.wait(400)
        log = page.log()
        good = len(log) > 3 and set(log) == {f"socket a {way} 7"}
        check(f"arrow {way}: sent again and again", good, log)
        page.arrow("touchEnd", name)
        log = page.log()
        check(f"arrow {way} lifted: back to standing", ends_released(log, f"socket a {way} 7"), log)
    page.wait(300)
    check("arrow lifted: then silence", page.log() == [])
    page.arrow("touchStart")
    page.log()
    page.arrow("touchCancel")
    log = page.log()
    check("the phone takes the touch away: back to standing", ends_released(log), log)
    page.arrow("touchStart")
    page.arrow("touchEnd")
    page.wait(500)
    log = page.log()
    good = log[:1] == ["socket a 0 1 7"] and ends_released(log)
    check("quick tap: first the arrow, then the release", good, log)

    page.arrow("touchStart")
    page.log()
    box = page.page.locator(".dpad-container .btn-stop-all").bounding_box()
    point = {"x": box["x"] + 20, "y": box["y"] + 20, "id": 1}
    page.touch.send("Input.dispatchTouchEvent", {"type": "touchStart", "touchPoints": [point]})
    page.wait(300)
    log = page.log()
    after = log[log.index("socket s N") :] if "socket s N" in log else []
    check("STOP with a second finger: at once, then nothing", sorted(after) == sorted(STOP), log)
    page.arrow("touchEnd")
    check("lifted after a STOP: nothing", page.log() == [])
    page.page.press(".dpad-container .btn-stop-all", "Enter")
    log = page.log()
    check("STOP from the keyboard: once on both ways", sorted(log) == sorted(STOP), log)

    page.arrow("touchStart")
    page.log()
    page.run("web.stops++; sockets.at(-1).news()")
    log = page.log()
    check("STOP from another phone: lets the arrow go", log[-1:] == ["socket r"], log)
    page.wait(300)
    check("STOP from another phone: then silence", page.log() == [])
    page.arrow("touchEnd")
    page.arrow("touchStart")
    log = page.log()
    check("a new touch has the new number", log and set(log) == {"socket a 0 1 10"}, log)

    page.run("sockets.at(-1).close(); web.stops = 0")
    page.wait(50)
    line = page.text("queueStatus")
    check("not connected: says so", line == "Robot not connected", line)
    page.log()
    page.wait(1000)
    log = page.log()
    check("connection back, finger never lifted: does not walk", log == [], log)
    page.arrow("touchEnd")
    page.arrow("touchStart")
    log = page.log()
    check("connection back, a new touch: walks", log and set(log) == {"socket a 0 1 0"}, log)
    page.run("web.news = false")
    page.wait(3500)
    log = page.log()
    check("robot silent for 3 s: STOP", set(log[-2:]) == STOP and log.count("socket s N") == 1, log)
    page.arrow("touchEnd")
    page.run("lastNews = Date.now() - 14000")
    page.wait(1000)
    check("robot silent for long: connects again", page.run("sockets.length") == 3)
    page.run("web.news = true")
    page.log()

    page.run("web.stops = 7; sockets.at(-1).news()")
    hide = """Object.defineProperty(document, 'hidden', { value: true, configurable: true });
      document.dispatchEvent(new Event('visibilitychange')); delete document.hidden"""
    for name, event in {
        "hidden": hide,
        "closed": "window.dispatchEvent(new Event('pagehide'))",
        "without focus": "window.dispatchEvent(new Event('blur'))",
    }.items():
        page.run(event)
        log = page.log()
        check(f"advanced page {name}, no finger: nothing", log == [], log)
        page.arrow("touchStart")
        page.log()
        page.run(event)
        log = page.log()
        check(f"advanced page {name}, finger on an arrow: STOP", set(log[-2:]) == STOP, log)
        page.arrow("touchEnd")
        page.log()

    page.run("web.stops = 7; sockets.at(-1).news()")
    button = page.page.locator("button:text-is('\u25b2')").bounding_box()
    page.page.mouse.move(button["x"] + 5, button["y"] + 5)
    page.page.mouse.down()
    page.log()
    page.page.mouse.move(2, 2)
    page.page.mouse.up()
    log = page.log()
    check("mouse button lifted away from the arrow: back to standing", ends_released(log), log)
    page.page.mouse.move(button["x"] + 5, button["y"] + 5)
    page.page.mouse.down(button="right")
    page.wait(300)
    log = page.log()
    check("right mouse button on an arrow: nothing, its menu would hide the lift", log == [], log)
    page.page.mouse.up(button="right")
    page.close("advanced arrows")


def test_advanced_gamepad(browser):
    page = AdvancedPage(browser)
    page.run("""window.pad = { index: 0, axes: [0, -1],
        buttons: Array.from({ length: 17 }, () => ({ pressed: false })) };
      window.pads = [pad];
      navigator.getGamepads = () => pads; 0""")
    page.wait(1300)
    log = page.log()
    check("gamepad that arrives with the stick pushed: nothing", log == [], log)
    page.run("pad.axes = [0, 0]")
    page.log()
    page.run("pad.axes = [0, -1]")
    page.wait(200)
    log = page.log()
    check("gamepad, stick up: forward", len(log) > 1 and set(log) == {"socket a 0 1 7"}, log)
    page.run("pad.buttons[8].pressed = true")
    page.wait(200)
    page.log()
    page.run("pad.buttons[8].pressed = false")
    page.wait(300)
    log = page.log()
    check("gamepad, STOP: the stick still pushed does not count", log == [], log)
    page.run("pad.axes = [0.8, -0.6]")
    page.wait(200)
    log = page.log()
    check("gamepad, STOP: nor when it slides to the side", log == [], log)
    page.run("pad.axes = [0, 0]")
    page.log()
    page.run("pad.axes = [1, 0]")
    log = page.log()
    check("gamepad, STOP: from the centre it counts again", set(log) == {"socket a 1 0 8"}, log)
    page.run("pad.axes = [0.6, -0.8]")
    page.wait(200)
    log = page.log()
    check("gamepad, the stick slides while it walks: it turns", log[-1:] == ["socket a 0 1 8"], log)
    page.run("web.stops++; sockets.at(-1).news()")
    page.log()
    page.run("pad.axes = [0.8, -0.6]")
    page.wait(200)
    log = page.log()
    check("gamepad, STOP from another phone, the stick slides: nothing", log == [], log)
    page.run("pad.axes = [0, 0]")
    page.log()
    page.run("pad.buttons[14].pressed = true")
    log = page.log()
    check("gamepad, cross: left", log and set(log) == {"socket a -1 0 9"}, log)
    page.run("pads = [null]")
    log = page.log()
    check("gamepad gone: back to standing", log[-1:] == ["socket r"], log)
    page.wait(300)
    check("gamepad gone: then silence", page.log() == [])
    page.close("gamepad")

    page = AdvancedPage(browser)
    page.run("""window.pad = { index: 0, axes: [0, 0],
        buttons: Array.from({ length: 17 }, (_, i) => ({ pressed: i == 16 })) };
      navigator.getGamepads = () => [pad]; 0""")
    page.wait(1300)
    log = page.log()
    check("gamepad, STOP as the very first button", sorted(log) == sorted(STOP), log)
    page.close("gamepad, first button")


def test_advanced_sliders(browser):
    """A slider sends its last position, one request at a time, and nothing after a STOP."""
    page = AdvancedPage(browser)
    page.run("openMotorControl(); web.slow = 150; web.together = 0")
    box = page.page.locator("#motor3").bounding_box()

    def drag(start, end, steps=20):
        """The finger stays down."""
        y = box["y"] + box["height"] / 2
        page.page.mouse.move(box["x"] + box["width"] * start, y)
        page.page.mouse.down()
        for i in range(steps):
            x = start + (end - start) * (i + 1) / steps
            page.page.mouse.move(box["x"] + box["width"] * x, y)
            page.wait(20)

    drag(0.5, 0.9)
    page.wait(400)
    page.page.mouse.up()
    log = page.log()
    value = page.page.input_value("#motor3")
    check(
        "slider: the last position arrives",
        log[-1:] == [f"/cmd?motor=3&value={value}&stops=7"],
        log,
    )
    together = page.run("web.together")
    check("slider: one request at a time", len(log) >= 2 and together == 1, (together, log))
    check(
        "slider: shows the accepted angle",
        page.text("m3val") == value + "\u00b0",
        page.text("m3val"),
    )

    page.run("web.status = 409; web.text = 'make it sit down first'")
    drag(0.9, 0.8, 2)
    page.page.mouse.up()
    page.wait(400)
    check(
        "slider refused: says why",
        page.text("m3val") == "make it sit down first",
        page.text("m3val"),
    )
    page.run("web.status = 200; web.text = 'OK'")
    page.log()

    drag(0.8, 0.6, 4)
    page.run("web.stops++; sockets.at(-1).news()")  # STOP from another phone
    page.wait(200)
    page.log()
    page.page.mouse.move(box["x"] + box["width"] * 0.3, box["y"] + 3, steps=5)
    page.page.mouse.up()
    page.wait(300)
    log = page.log()
    check("slider after a STOP: the finger still down does not count", log == [], log)
    drag(0.3, 0.4, 3)
    page.page.mouse.up()
    page.wait(400)
    log = page.log()
    check("slider after a STOP: a new touch works", log and log[-1].endswith("&stops=8"), log)
    page.page.focus("#motor3")
    for _ in range(3):  # a key that stays down: after the first time the browser says "repeat"
        page.page.keyboard.down("ArrowRight")
        page.wait(200)
    log = page.log()
    check("slider with the keyboard", log and log[-1].endswith("&stops=8"), log)
    page.run("web.stops++; sockets.at(-1).news()")
    page.log()
    for _ in range(3):
        page.page.keyboard.down("ArrowRight")
        page.wait(200)
    log = page.log()
    check("slider after a STOP: a key still held does not count", log == [], log)
    page.page.keyboard.up("ArrowRight")
    page.page.keyboard.down("ArrowRight")
    page.wait(200)
    log = page.log()
    check("slider after a STOP: a key pressed again works", log and log[-1].endswith("=9"), log)
    page.page.keyboard.up("ArrowRight")
    page.close("sliders")


def test_advanced_stop_in_panels(browser):
    """The two panels cover the page: each one has its STOP, wherever it is scrolled."""
    for width, height in ((390, 664), (320, 454), (844, 390)):
        for panel, open_it in (
            ("settingsPanel", "openSettings()"),
            ("motorControlPanel", "openMotorControl()"),
        ):
            page = AdvancedPage(browser, False, width, height)
            page.run(open_it)
            page.wait(100)
            page.log()
            for place in (0, 0.5, 1):
                page.run(f"""(() => {{ const p = document.getElementById('{panel}');
                    p.scrollTop = p.scrollHeight * {place}; }})()""")
                name = f"{panel} {width}x{height}, scrolled to {place}: "
                where = page.page.locator(f"#{panel} .btn-stop-all")
                if not where.count():
                    check(name + "STOP", False)
                    continue
                box = where.bounding_box()
                x, y = box["x"] + box["width"] / 2, box["y"] + box["height"] / 2
                page.page.touchscreen.tap(x, y)
                log = page.log()
                good = box["y"] >= 0 and box["y"] + box["height"] <= height
                check(name + "STOP", good and sorted(log) == sorted(STOP), (box, log))
            page.close(f"{panel} {width}x{height}")


def test_advanced_orders(browser):
    page = AdvancedPage(browser)
    page.page.click("text=Wave")
    log = page.log()
    check("a move carries the number of STOPs", log == ["/cmd?pose=wave&stops=7"], log)
    page.run("document.cookie = 'pin=4826;path=/'; sockets.at(-1).onmessage({ data: '#1' })")
    log = page.log()
    check("the phone remembers the PIN: it gives it", log == ["socket n 4826"], log)
    page.run("sockets.at(-1).onmessage({ data: '#2' })")
    line = page.text("queueStatus")
    check(
        "wrong PIN: says so",
        line == "PIN needed: enter it, or set a new one, on the main page",
        line,
    )
    page.run("openSettings()")
    page.log()
    page.run("saveSettings()")
    log = page.log()
    check("settings", log == ["/setSettings?frameDelay=100&motorCurrentDelay=20"], log)
    page.run("web.news = false; sockets.at(-1).close()")
    page.wait(900)
    page.log()
    page.run("pose('dance')")
    page.arrow("touchStart")
    page.arrow("touchEnd")
    log = page.log()
    check("no news from this connection yet: no orders", log == [], log)
    page.close("advanced orders")


def test_advanced_refused(browser):
    """Without the PIN the robot answers 401 with a sentence: the page must show it."""
    page = AdvancedPage(browser)
    refusal = "PIN needed: enter it, or set a new one, on the main page"
    page.run(f"web.status = 401; web.text = '{refusal}'")
    page.page.click("text=Wave")
    page.wait(1300)
    check(
        "a move without the PIN: says so",
        page.text("queueStatus") == refusal,
        page.text("queueStatus"),
    )
    page.run("web.status = 200; web.text = 'OK'")
    page.page.click("text=Wave")
    page.wait(1300)
    line = page.text("queueStatus")
    check("then with the PIN: the sentence goes away", line == "Command Queue: 0/3", line)
    page.run(f"web.status = 401; web.text = '{refusal}'; openSettings()")
    page.log()
    page.run("scanWifi()")
    page.wait(2500)
    log = page.log()
    check("scan without the PIN: asked once", log == ["/api/wifi/scan"], log)
    check(
        "scan without the PIN: says so", page.text("wifiResult") == refusal, page.text("wifiResult")
    )
    page.run("""document.getElementById('wifiManual').checked = true;
      document.getElementById('wifiSsidManual').value = 'home'; connectWifi()""")
    page.wait(2000)
    result = page.text("wifiResult")
    check("joining a Wi-Fi without the PIN: says so", result == f"Failed: {refusal}.", result)
    page.close("advanced refused")


def test_signal(browser):
    phone = Phone(browser, italian=False)
    phone.run("robot.dbm = 0; socketNow().status()")
    check("only the robot's own network: no invented signal", phone.text("signal") == "Wi-Fi")
    phone.run("robot.dbm = -55; socketNow().status()")
    check("home network: signal", phone.text("signal") == "Wi-Fi strong")
    phone.close("signal")


def run(test, *args):
    if not re.search(os.environ.get("ONLY", ""), test.__name__):
        return
    try:
        test(*args)
    except Exception as e:
        check(f"{test.__name__} {args[1:]}: gets to the end", False, str(e).split("\n")[0])


with sync_playwright() as p:
    chrome = p.chromium.launch(
        executable_path=os.environ.get("CHROME", "/usr/bin/google-chrome"),
        headless=True,
        args=["--remote-debugging-port=0"],
    )
    for italian in (True, False) if "main" in PAGES else ():
        for width in (320, 375, 393):
            run(test_layout, chrome, italian, width)
        run(test_pin, chrome, italian)
    for test in (
        test_stick,
        test_sideways,
        test_thighs,
        test_stop_both_ways,
        test_stop_always,
        test_stopped_elsewhere,
        test_number_of_stops,
        test_stop_in_view,
        test_pages,
        test_what_it_does,
        test_new_parts,
        test_keys,
        test_tiles,
        test_map,
        test_robot_drawing,
        test_page_left,
        test_reconnect,
        test_low_power,
        test_signal,
        test_advanced_arrows,
        test_advanced_gamepad,
        test_advanced_sliders,
        test_advanced_stop_in_panels,
        test_advanced_orders,
        test_advanced_refused,
    ):
        if ("advanced" if "advanced" in test.__name__ else "main") in PAGES:
            run(test, chrome)
    chrome.close()
print("WRONG:" if failures else "all ok", *failures, sep="\n  " if failures else "")
sys.exit(bool(failures))
