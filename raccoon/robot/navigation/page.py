#!/usr/bin/env python3
"""Automatic guide page, only on this PC: http://127.0.0.1:8793

Click on the floor = the robot goes there.

Start: python3 page.py (see README.md for what it needs)
"""

import json
import signal
import sys
import threading
import time
from http.server import BaseHTTPRequestHandler, ThreadingHTTPServer
from urllib.parse import parse_qs

import cv2
from floor_map import SQUARE_CM, Halt
from navigator import WHICH, Navigator, stop_by_http

PORT = 8793
state = dict(err="starting...")  # shown while there is no navigator
nav = None
busy = threading.Lock()  # held by whoever uses the webcam: a trip, or watch() between trips
last_stop = 0  # number of the last STOP click, see clicked_before_stop()


def watch():
    """Creates the navigator, retrying until it works, then keeps the image fresh between trips."""
    global nav
    while True:
        if nav is None:
            try:
                nav = Navigator()
                state.clear()
            except Exception as e:
                state["err"] = (
                    str(e) if isinstance(e, Halt) else "robot off or not on the network: turn it on"
                )
                time.sleep(3)
                continue
        if busy.acquire(blocking=False):
            try:
                nav.look()
                if nav.lost > 8:  # not seen for 3 s
                    nav.forget()
            except Exception as e:
                nav.msg = str(e)[:80]
            finally:
                busy.release()
        time.sleep(0.35)


def start(f, query):
    """Ends the running trip and runs f(trip) in its place, unless another order comes first.

    False if there was already a STOP after this click.
    """
    with nav.lock:
        if clicked_before_stop(query):
            return False
        trip = nav.new_order()

    def run():
        with busy:  # the trip before ends at its next check
            if nav.order != trip:
                return
            try:
                f(trip)
            except Exception as e:
                nav.msg = "error: " + str(e)[:80]

    threading.Thread(target=run, daemon=True).start()
    return True


def go_to(p, trip):
    if nav.sure:
        nav.go(p, trip)
    else:
        nav.choose(p)


def go_to_person(trip):
    p, msg = nav.find_person()
    nav.msg = msg
    if p is not None:
        nav.go(p, trip, limit=90, reach=1.5)


def floor_point(query):
    """The point of the floor under a click, None if there is none.

    x and y go from 0 to 1, from the top left corner of the picture.
    """
    try:
        x, y = float(query["x"][0]), float(query["y"][0])
    except (KeyError, ValueError):
        return None
    if not (0 <= x < 1 and 0 <= y < 1):  # false for nan too
        return None
    x, y = x * nav.map.w, y * nav.map.h
    if nav.map.beyond_horizon[int(y), int(x)]:
        return None
    return nav.map.to_floor((x, y))


def clicked_before_stop(query):
    """The browser sends the clicks on separate connections: one that came before STOP can arrive
    after it. The page numbers them, so an old one is recognised and refused."""
    try:
        return int(query["n"][0]) < last_stop
    except (KeyError, ValueError):
        return False


HTML = """<!doctype html>
<html lang=en>
<meta charset=utf-8>
<meta name=viewport content="width=device-width">
<title>Sesame automatic guide</title>
<style>
body{margin:0;background:#14161a;color:#eee;font:17px system-ui;text-align:center}
img{width:min(100%,1100px);cursor:crosshair;display:block;margin:0 auto}
button{font:600 18px system-ui;padding:14px 22px;margin:10px 6px;border:0;border-radius:10px;
  background:#2f6fed;color:#fff}
#stop{background:#d92d20}
#msg{min-height:26px;padding:8px;font-size:19px}
small{color:#aab}
</style>
<div id=msg></div>
<img id=image alt="floor seen by the webcam">
<small>The yellow frame must be around the robot: only then click where it must go.</small><br>
<button id=person>Come to me</button><button id=stop>STOP</button><br>
<small id=details></small>
<script>
const $ = id => document.getElementById(id);
let clicks = 0, problem = '';
// Every order has a number, higher than the ones before: the program refuses the clicks older than the last STOP.
async function order(url, failed) {
  clicks = Math.max(clicks + 1, Date.now());
  problem = '';
  try {
    const answer = await fetch(url + (url.includes('?') ? '&' : '?') + 'n=' + clicks, {method: 'POST'});
    if (!answer.ok) problem = failed || await answer.text();
  } catch (e) { problem = failed || 'program not running' }
  if (problem) $('msg').textContent = problem;
}
const stop = () => order('/stop', 'STOP NOT CONFIRMED: turn the robot off by hand');
$('image').onclick = e => {
  const b = $('image').getBoundingClientRect();
  order('/go?x=' + (e.clientX - b.left) / b.width + '&y=' + (e.clientY - b.top) / b.height);
};
$('person').onclick = () => order('/person');
$('stop').onclick = stop;
onkeydown = e => { if (e.key == ' ' || e.key == 'Escape') { e.preventDefault(); stop() } };
function refresh() { $('image').src = '/image?' + Date.now() }
$('image').onload = () => setTimeout(refresh, 150);
$('image').onerror = () => setTimeout(refresh, 1000);
refresh();
setInterval(async () => {
  try {
    const s = await (await fetch('/state')).json();
    $('msg').textContent = problem || s.msg;
    $('details').textContent = s.details;
  } catch (e) { $('msg').textContent = 'program not running' }
}, 400);
</script>"""


class Handler(BaseHTTPRequestHandler):
    def log_message(self, *a):
        pass

    def reply(self, code, body, kind="text/html; charset=utf-8"):
        self.send_response(code)
        self.send_header("Content-Type", kind)
        self.send_header("Content-Length", str(len(body)))
        self.send_header("Cache-Control", "no-store")
        # no other page may show this one inside itself and steer the clicks
        self.send_header("X-Frame-Options", "DENY")
        self.send_header("Cross-Origin-Resource-Policy", "same-origin")
        self.end_headers()
        self.wfile.write(body)

    def ok(self):
        """Only this page may give orders, not other websites open in the browser."""
        return self.headers.get("Host") in (
            f"127.0.0.1:{PORT}",
            f"localhost:{PORT}",
        ) and self.headers.get("Origin") in (
            None,
            f"http://127.0.0.1:{PORT}",
            f"http://localhost:{PORT}",
        )

    def do_GET(self):
        if not self.ok():
            return self.reply(403, b"no")
        url = self.path.split("?")[0]
        if url == "/":
            return self.reply(200, HTML.encode())
        if url == "/image":
            if nav is None or time.monotonic() - nav.looked > 5:  # never an old picture
                return self.reply(503, b"")
            jpg = cv2.imencode(".jpg", cv2.resize(nav.draw(), (1100, 619)), [1, 80])[1]
            return self.reply(200, jpg.tobytes(), "image/jpeg")
        if url == "/state":
            if nav is None:
                answer = dict(msg=state.get("err", "starting..."), details="")
            else:
                pos = nav.pos  # a copy: another thread can forget it
                if pos is None and not nav.travelling:
                    msg = "I do not see the robot: put it inside the image"
                else:
                    msg = nav.msg if nav.sure else WHICH
                details = ""
                if nav.body:
                    where = (
                        "-"
                        if pos is None
                        else f"{pos[0] * SQUARE_CM:.0f} ; {pos[1] * SQUARE_CM:.0f} cm"
                    )
                    details = (
                        f"gyroscope {nav.heading:.0f} degrees, tilt {nav.body['tilt']:.0f}, "
                        f"position {where}"
                    )
                answer = dict(msg=msg, details=details)
            return self.reply(200, json.dumps(answer).encode(), "application/json")
        self.reply(404, b"")

    def do_POST(self):
        global last_stop
        if not self.ok():
            return self.reply(403, b"no")
        url, _, query = self.path.partition("?")
        query = parse_qs(query)
        if url == "/stop":
            if nav is None:
                stopped = stop_by_http()
            else:
                with nav.lock:
                    if query.get("n", [""])[0].isdecimal():
                        last_stop = max(last_stop, int(query["n"][0]))
                stopped = nav.stop()
            if not stopped:
                return self.reply(503, b"STOP not confirmed by the robot")
        elif nav is None:
            return self.reply(503, b"not ready yet")
        elif url in ("/go", "/person"):
            if url == "/go":
                p = floor_point(query)
                if p is None:
                    return self.reply(400, b"click on the floor")

                def trip(order):
                    return go_to(p, order)
            else:
                trip = go_to_person
            if not start(trip, query):
                return self.reply(409, b"STOP came after this click")
        else:
            return self.reply(404, b"")
        self.reply(200, b"ok")


def main():
    # Ctrl+C, the end of the session and a closed terminal: the robot must not go on
    signals = (signal.SIGINT, signal.SIGTERM, signal.SIGHUP)
    for name in signals:
        signal.signal(name, lambda *a: sys.exit())
    server = ThreadingHTTPServer(("127.0.0.1", PORT), Handler)
    threading.Thread(target=watch, daemon=True).start()
    print(f"http://127.0.0.1:{PORT}", flush=True)
    try:
        server.serve_forever()
    finally:
        for name in signals:
            signal.signal(name, signal.SIG_IGN)  # a second Ctrl+C must not cut the STOP
        if nav is not None:
            nav.close()


if __name__ == "__main__":
    main()
