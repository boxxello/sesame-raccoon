#!/usr/bin/env python3
"""Speed of the robot from the webcam, in tiles: measure_step.py SECONDS

Looks at the last SECONDS of video saved by navigation/webcam.sh. It is good only for one position
of the webcam: the corners of the tiles below were taken by hand.
"""

import glob
import os
import subprocess
import sys
import time

import numpy as np
from scipy import ndimage

# nine corners of the tiles in the image, and the same corners in tiles
CORNERS = [
    (327, 523),
    (678, 460),
    (927, 412),
    (231, 283),
    (535, 263),
    (768, 246),
    (166, 122),
    (433, 122),
    (650, 121),
]
TILES = [(c, r) for r in range(3) for c in range(3)]
A = []
for (x, y), (u, v) in zip(CORNERS, TILES):
    A += [[x, y, 1, 0, 0, 0, -u * x, -u * y, -u], [0, 0, 0, x, y, 1, -v * x, -v * y, -v]]
H = np.linalg.svd(np.array(A, float))[2][-1].reshape(3, 3)


def to_floor(x, y):
    return (lambda w: w[:2] / w[2])(H @ [x, y, 1])


if __name__ == "__main__":
    error = max(np.hypot(*(to_floor(*p) - np.array(q))) for p, q in zip(CORNERS, TILES))
    print("error at the corners (tiles)", round(error, 3))
    seconds = float(sys.argv[1])
    folder = os.path.expanduser("~/.cache/sesame-navigation/video/")
    files = sorted(glob.glob(folder + "s*.ts"), key=os.path.getmtime)
    files = [f for f in files if os.path.getmtime(f) > time.time() - seconds - 5][:-1]
    video = []
    times = []
    for f in files:
        raw = subprocess.run(
            [
                "ffmpeg",
                "-nostdin",
                "-loglevel",
                "quiet",
                "-i",
                f,
                "-vf",
                "fps=5,scale=320:180,format=gray",
                "-f",
                "rawvideo",
                "-",
            ],
            capture_output=True,
        ).stdout
        frames = np.frombuffer(raw, np.uint8).reshape(-1, 180, 320).astype(np.float32)
        video.append(frames)
        times += [os.path.getmtime(f) - (len(frames) - 1 - j) * 0.2 for j in range(len(frames))]
    if not any(map(len, video)):
        sys.exit("no video in the last seconds: ../navigation/webcam.sh start")
    video = np.concatenate(video)
    times = np.array(times)
    video = video - np.median(video, (1, 2), keepdims=True)
    # background: the robot is darker than the tiles and it moves
    background = np.percentile(video[::3], 92, axis=0)
    p = None
    track = []
    for a, t in zip(video, times):
        dark = ndimage.binary_opening(
            background - ndimage.uniform_filter(a, 3) > 13, np.ones((3, 3))
        )
        labels, n = ndimage.label(ndimage.binary_dilation(dark, iterations=3))
        things = [
            ((labels[z] == j + 1).sum(), (z[1].start + z[1].stop) / 2 * 4, z[0].stop * 4 - 14)
            for j, z in enumerate(ndimage.find_objects(labels))
        ]
        things = [c for c in things if c[0] > 150]
        if not things:
            continue
        c = (
            max(things)
            if p is None
            else min(things, key=lambda c: np.hypot(c[1] - p[0], c[2] - p[1]))
        )
        p = c[1:]
        track.append((t, *to_floor(*p)))
    if len(track) < 2:
        sys.exit("robot not seen in the video")
    track = np.array(track)
    np.save(os.path.expanduser("~/.cache/sesame-navigation/step.npy"), track)
    grid = np.arange(track[0, 0], track[-1, 0], 0.5)
    near = [abs(track[:, 0] - t) < 0.45 for t in grid]
    path = np.array([np.median(track[n, 1:], 0) if n.any() else [np.nan] * 2 for n in near])
    speed = np.r_[0, np.hypot(*np.diff(path, axis=0).T) / 0.5]
    for t, x, v in zip(grid, path, speed):
        bar = "#" * int(v * 40) if v == v else ""
        print(time.strftime("%T", time.localtime(t)), x.round(2), round(float(v), 2), bar)
