#!/usr/bin/env python3
"""Validate real on-screen GL diagnostic output, not headless import or GPU speed."""
import math
from pathlib import Path
import sys
from PIL import Image, ImageStat, ImageChops

report = Path(sys.argv[1])
lines = report.read_text().splitlines()
assert lines[0] == "opengl3" and lines[2] == "gl_compatibility", lines[:5]
assert lines[1] and int(lines[3]) > 0, "No rendered draws/adapter"
samples = list(map(float, lines[5:]))
assert len(samples) >= 5 and all(math.isfinite(x) and x > 0 for x in samples), "Missing frame measurements"

def image(suffix):
    im = Image.open(str(report) + suffix).convert("RGB")
    assert im.size == (640, 360), im.size
    # Exclude HUD; require detail/contrast across the visible scene.
    im = im.crop((0, 132, 640, 360))
    assert max(ImageStat.Stat(im).stddev) > 7, "Blank or nearly flat render"
    assert len(im.getcolors(640 * 360)) > 128, "Insufficient color variation"
    return im

mid = image(".mid.png")
last = image(".png")
assert max(ImageStat.Stat(ImageChops.difference(mid, last)).mean) > 2, "No visible camera movement"
print("PASS real OpenGL render:", report, lines[1], len(samples), "frame intervals")
