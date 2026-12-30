"""Finds people in the image, on the CPU with OpenCV.

The model is YOLOv10n in ~/.cache/sesame-navigation/people.onnx: README.md tells where to get it.
"""

import os

import cv2
import numpy as np

MODEL = os.path.expanduser("~/.cache/sesame-navigation/people.onnx")
_net = None


def find_people(image, threshold=0.3):
    """List of (score, x1, y1, x2, y2), best first."""
    global _net
    if _net is None:
        _net = cv2.dnn.readNetFromONNX(MODEL)
    h, w = image.shape[:2]
    k = 640 / max(h, w)
    square = np.full((640, 640, 3), 114, np.uint8)
    small = cv2.resize(image, (int(w * k), int(h * k)))
    square[: small.shape[0], : small.shape[1]] = small
    _net.setInput(cv2.dnn.blobFromImage(square, 1 / 255.0, swapRB=True))
    out = _net.forward()
    out = out[0] if out.ndim == 3 else out
    out = out.T if out.shape[0] < out.shape[1] and out.shape[0] < 100 else out
    found = []
    if out.shape[1] == 6:
        for x1, y1, x2, y2, score, kind in out:
            if int(kind) == 0 and score > threshold:
                found.append((float(score), x1 / k, y1 / k, x2 / k, y2 / k))
    return sorted(found, reverse=True)


if __name__ == "__main__":
    import sys
    import time

    for name in sys.argv[1:]:
        image = cv2.imread(name)
        t = time.time()
        people = find_people(cv2.convertScaleAbs(image, alpha=1.6), 0.1)
        print(
            name[-14:],
            "%.2f s" % (time.time() - t),
            [
                [round(float(v), 2) if i == 0 else int(v) for i, v in enumerate(p)]
                for p in people[:4]
            ],
        )
