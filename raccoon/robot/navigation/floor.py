"""From a tiled floor to coordinates: finds the joints between the tiles, then the perspective.

The unit is 1 tile. Usage: calibrate(list of grey images) -> H (image -> tiles)
"""

import os

os.environ.setdefault("OPENBLAS_NUM_THREADS", "1")
import itertools

import cv2
import numpy as np


def find_joints(grey):
    """The dark lines between the tiles.

    One dict per line: normal, offset, points, length (pixels), angle (degrees).
    """
    smooth = cv2.GaussianBlur(grey, (0, 0), 1.6)
    dark = cv2.morphologyEx(
        smooth, cv2.MORPH_BLACKHAT, cv2.getStructuringElement(cv2.MORPH_ELLIPSE, (17, 17))
    )
    mask = (dark > max(5, np.percentile(dark, 93))).astype(np.uint8) * 255
    mask = cv2.morphologyEx(mask, cv2.MORPH_OPEN, np.ones((2, 2), np.uint8))
    lines = cv2.HoughLinesP(mask, 1, np.pi / 360, 90, minLineLength=170, maxLineGap=22)
    pieces = []
    if lines is None:
        return []
    for x1, y1, x2, y2 in lines.reshape(-1, 4).astype(float):
        angle = np.arctan2(y2 - y1, x2 - x1) % np.pi
        normal = np.array([-np.sin(angle), np.cos(angle)])
        offset = -normal @ [(x1 + x2) / 2, (y1 + y2) / 2]
        pieces.append((np.hypot(x2 - x1, y2 - y1), x1, y1, x2, y2, normal[0], normal[1], offset))
    pieces.sort(reverse=True)
    joints = []
    # join the pieces of the same joint
    for piece in pieces:
        ends = np.array([[piece[1], piece[2]], [piece[3], piece[4]]])
        for joint in joints:
            if np.abs(ends @ joint["normal"] + joint["offset"]).max() < 7:
                joint["points"] = np.vstack([joint["points"], ends])
                break
        else:
            joints.append(dict(normal=np.array(piece[5:7]), offset=piece[7], points=ends))
    for joint in joints:
        middle = joint["points"].mean(0)
        along = np.linalg.svd(joint["points"] - middle)[2][0]
        joint["normal"] = np.array([-along[1], along[0]])
        joint["offset"] = -joint["normal"] @ middle
        joint["length"] = np.ptp((joint["points"] - middle) @ along)
        joint["angle"] = np.degrees(np.arctan2(along[1], along[0])) % 180
    return [joint for joint in joints if joint["length"] > 200]


def calibrate(images):
    """Returns H (or None), the joints found and how many corners of the tiles agree with H."""
    grey = np.median(np.stack(images), 0).astype(np.uint8)
    joints = find_joints(grey)
    if len(joints) < 4:
        return None, joints, 0
    # two families of joints, split by direction
    directions = np.array(
        [
            [np.cos(2 * np.radians(joint["angle"])), np.sin(2 * np.radians(joint["angle"]))]
            for joint in joints
        ],
        np.float32,
    )
    _, labels, _ = cv2.kmeans(directions, 2, None, (3, 50, 1e-4), 8, cv2.KMEANS_PP_CENTERS)
    families = [
        [
            np.append(joint["normal"], joint["offset"])
            for joint, label in zip(joints, labels.ravel())
            if label == i
        ]
        for i in (0, 1)
    ]

    def crossing(a, b):
        return (lambda q: q[:2] / q[2] if abs(q[2]) > 1e-9 else None)(np.cross(a, b))

    h, w = grey.shape
    points = [crossing(a, b) for a in families[0] for b in families[1]]
    points = np.array(
        [p for p in points if p is not None and -200 < p[0] < w + 200 and -100 < p[1] < h + 200]
    )
    if len(points) < 4:
        return None, joints, 0
    best = (0, None)
    # try every four-sided shape made by two joints per family, as 1 or 2 tiles per side; keep the
    # one most crossings agree with
    for (a1, a2), (b1, b2) in itertools.product(
        itertools.combinations(families[0], 2), itertools.combinations(families[1], 2)
    ):
        quad = [crossing(a1, b1), crossing(a1, b2), crossing(a2, b2), crossing(a2, b1)]
        if any(p is None for p in quad):
            continue
        quad = np.array(quad, np.float32)
        if abs(cv2.contourArea(quad)) < 4000 or not cv2.isContourConvex(quad):
            continue
        for da, db in ((1, 1), (1, 2), (2, 1), (2, 2)):
            H = cv2.getPerspectiveTransform(
                quad, np.array([[0, 0], [0, db], [da, db], [da, 0]], np.float32)
            )
            tiles = cv2.perspectiveTransform(points[None].astype(np.float32), H)[0]
            error = np.abs(tiles - np.round(tiles)).max(1)
            ok = error < 0.07
            n = len({tuple(x) for x in np.round(tiles[ok]).astype(int)})
            if n < 4:
                continue
            score = n - 0.35 * (~ok).sum() - 0.3 * (da * db - 1) - error[ok].mean() * 4
            if score > best[0]:
                best = (score, H, ok, np.round(tiles))
    if best[1] is None:
        return None, joints, 0
    _, H, ok, tiles = best
    H, _ = cv2.findHomography(points[ok], tiles[ok])
    if H is None or not np.isfinite(H).all() or np.linalg.matrix_rank(H) < 3:
        return None, joints, 0
    # two joints very close to each other give crossings on the same corner: they count once
    return H, joints, len(np.unique(tiles[ok], axis=0))
