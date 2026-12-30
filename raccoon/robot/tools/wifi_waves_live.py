#!/usr/bin/env python3
"""Live window: the webcam above, the Wi-Fi waves felt by the robot below.

Usage: wifi_waves_live.py [seconds] [file.npz]

It closes by itself and saves everything, to look at it again later. The motors are not involved.
"""

import io
import os
import subprocess
import sys
import time
from collections import deque

import numpy as np
import wifi_waves
from PIL import Image, ImageDraw, ImageFont

DURATION = float(sys.argv[1]) if len(sys.argv) > 1 else 180
OUT = sys.argv[2] if len(sys.argv) > 2 else "/tmp/waves.npz"
LIVE = os.environ.get("LIVE", os.path.expanduser("~/.cache/sesame-navigation/video/live.jpg"))
W, H = 1280, 900
HISTORY = int(os.environ.get("HISTORY", "60"))  # seconds shown in the window


def font(size):
    return ImageFont.truetype("/usr/share/fonts/truetype/dejavu/DejaVuSans-Bold.ttf", size)


big, medium, small = font(44), font(24), font(18)


def score(a, s, t, window=1.5, step=0.25):
    """How much the shape of the signal changes in 1.5 s, minus the noise of single packets."""
    means = []
    noise = []
    for k in range(int(window / step)):
        m = (s > t - window + k * step) & (s <= t - window + (k + 1) * step)
        if m.sum() > 4:
            means.append(a[m].mean(0))
            noise.append(a[m].var(0) / m.sum())
    if len(means) < 4:
        return np.nan
    return float(np.sqrt(max((np.var(means, 0, ddof=1) - np.mean(noise, 0)).mean(), 0)) * 100)


packets = []
shapes = deque(maxlen=3000)  # amplitudes of the last packets
times = deque(maxlen=3000)  # and when they arrived
silent_since = time.time()
wave_scores = deque()  # (time, how much the waves change)
image_scores = deque()  # (time, how much the image changes)
clock_offset = None  # clock of the PC minus clock of the robot
last_image = None
image = None
drawing = deque(maxlen=HISTORY * 4)
viewer = subprocess.Popen(
    [
        "ffplay",
        "-loglevel",
        "quiet",
        "-fflags",
        "nobuffer",
        "-f",
        "mjpeg",
        "-framerate",
        "4",
        "-window_title",
        "Wi-Fi waves from the robot",
        "-i",
        "-",
    ],
    stdin=subprocess.PIPE,
    env={"DISPLAY": ":0", **os.environ},
)
try:
    listener = wifi_waves.Listener(wifi_waves.IP)  # after the window: without it nothing starts
except BaseException:
    viewer.terminate()
    raise
t0 = time.time()
saved = 0


def save():
    np.savez_compressed(
        OUT,
        b=np.concatenate(packets),
        clock_offset=clock_offset,
        wave_scores=np.array(wave_scores),
        image_scores=np.array(image_scores),
    )


try:
    while time.time() - t0 < DURATION and viewer.poll() is None:
        loop_start = time.time()
        try:
            b = listener.new_packets()
        except Exception as e:
            b = None
            print("reading skipped", e)
        now = time.time()
        if b is not None and len(b):
            silent_since = now
        elif now - silent_since > 2:
            silent_since = now
            try:
                listener.turn_on_again()
            except Exception:
                pass
        if b is not None and len(b):
            if clock_offset is None:
                clock_offset = now - b["ms"][-1] / 1000
            packets.append(b.copy())
            shapes.extend(wifi_waves.amplitudes(b))
            times.extend(b["ms"] / 1000 + clock_offset)
            dbm = int(np.median(b["dbm"]))
        s = np.fromiter(times, float)
        n = int(np.searchsorted(s, now - 3)) if len(s) else 0
        recent = np.array(list(shapes)[n:]) if len(s) else np.zeros((0, 50))
        fresh = len(recent) > 20 and now - silent_since < 1.5
        p = score(recent, s[n:], s[-1]) if fresh else np.nan
        wave_scores.append((now, p))
        if len(recent):
            drawing.append((now, recent[-20:].mean(0)))
        try:
            if now - os.stat(LIVE).st_mtime < 4:
                image = Image.open(LIVE).convert("RGB").resize((720, 405))
                x = np.asarray(image.convert("L").resize((240, 135)), float)
                c = (
                    np.nan
                    if last_image is None
                    else float((np.abs(x - last_image) > 14).mean() * 100)
                )
                last_image = x
                image_scores.append((now, c))
            else:
                image = last_image = None
        except Exception:
            image = last_image = None
        for scores in (wave_scores, image_scores):
            while scores and scores[0][0] < now - HISTORY:
                scores.popleft()
        q = [y for _, y in wave_scores if y == y]
        still = max(np.percentile(q, 20), 1.0) if len(q) > 12 else 3.0
        moving = p == p and p > max(2.2 * still, 5)

        # ---- draw the window
        window = Image.new("RGB", (W, H), "#10151c")
        d = ImageDraw.Draw(window)
        if image is not None:
            window.paste(image, (20, 20))
        else:
            d.rectangle([20, 20, 740, 425], outline="#555")
            d.text((250, 210), "webcam not running", font=medium, fill="#888")
        d.text((770, 20), "THE ROBOT FEELS:", font=medium, fill="#9fb3c8")
        label, colour = ("MOVEMENT", "#c0392b") if moving else ("ALL STILL", "#1e7d46")
        if p != p:
            label, colour = "NO DATA", "#555555"
        d.rounded_rectangle([770, 60, 1260, 160], 14, fill=colour)
        d.text((1015, 110), label, font=big, fill="white", anchor="mm")
        d.text(
            (770, 180),
            f"router signal: {dbm if packets else '?'} dBm\npackets: {sum(map(len, packets))}",
            font=small,
            fill="#9fb3c8",
            spacing=8,
        )
        d.text(
            (770, 238),
            (
                f"drawing of the waves, last {HISTORY // 60} minutes"
                if HISTORY > 60
                else "drawing of the waves, last minute"
            ),
            font=small,
            fill="#9fb3c8",
        )
        if len(drawing) > 3:
            M = np.array([y for _, y in drawing])
            Z = (M - np.median(M, 0)) * 3.2
            colours = np.zeros((*Z.T.shape, 3), np.uint8)
            z = np.clip(Z.T, -1, 1)
            colours[..., 0] = np.clip(30 + 225 * z, 20, 255)
            colours[..., 2] = np.clip(30 - 225 * z, 20, 255)
            colours[..., 1] = 30
            window.paste(Image.fromarray(colours).resize((490, 160), Image.NEAREST), (770, 265))

        def chart(scores, y0, y1, top, colour, title, threshold=None):
            d.rectangle([20, y0, 1260, y1], outline="#33404f")

            def X(t):
                return 20 + 1240 * (1 - (now - t) / HISTORY)

            def Y(y):
                return y1 - 4 - (y1 - y0 - 10) * min(y / top, 1)

            line = [(X(t), Y(y)) for t, y in scores if y == y]
            for k in range(1, HISTORY // 30):
                d.line([X(now - 30 * k), y0, X(now - 30 * k), y1], fill="#26303c")
            if threshold:
                d.line([20, Y(threshold), 1260, Y(threshold)], fill="#7a5a20", width=2)
            if len(line) > 1:
                d.line(line, fill=colour, width=4)
            d.text((32, y0 + 6), title, font=medium, fill=colour)

        chart(
            wave_scores,
            450,
            660,
            25,
            "#4fc3f7",
            "Wi-Fi waves: how much they change",
            max(2.2 * still, 5),
        )
        chart(image_scores, 680, 860, 20, "#ffd54f", "webcam: how much the image changes")
        d.text(
            (20, 868),
            f"{HISTORY // 60} minutes ago" if HISTORY > 60 else "one minute ago",
            font=small,
            fill="#667",
        )
        d.text((1260, 868), "now", font=small, fill="#667", anchor="ra")
        jpg = io.BytesIO()
        window.save(jpg, "JPEG", quality=85)
        try:
            viewer.stdin.write(jpg.getvalue())
            viewer.stdin.flush()
        except BrokenPipeError:
            break

        if int(now - t0) % 5 == 0:
            window.save(OUT.replace(".npz", ".png"))
        if len(packets) and now - saved > 10:
            saved = now
            save()
        time.sleep(max(0, 0.25 - (time.time() - loop_start)))
finally:
    listener.close()
    if packets:
        save()
    try:
        viewer.stdin.close()
        viewer.terminate()
    except Exception:
        pass
    print("saved" if packets else "nothing to save in", OUT, sum(map(len, packets)))
