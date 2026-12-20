#!/usr/bin/env python3
"""Eight flickering analogue-TV static frames for the final Slender reveal."""

from pathlib import Path
import numpy as np
from PIL import Image, ImageFilter


ROOT = Path(__file__).resolve().parents[3]
OUT = ROOT / "Saved" / "story_work" / "forest" / "static_frames"
OUT.mkdir(parents=True, exist_ok=True)
W, H = 640, 360


def frame(seed):
    rng = np.random.default_rng(seed)
    noise = rng.normal(0.0, 1.0, (H, W)).astype(np.float32)
    fine = noise
    coarse = np.repeat(np.repeat(rng.normal(0.0, 1.0, (H // 4, W // 4)).astype(np.float32), 4, 0), 4, 1)
    g = 0.5 + 0.24 * fine + 0.42 * coarse
    # tearing bands: roll and brighten narrow horizontal strips
    for _ in range(rng.integers(6, 13)):
        y0 = int(rng.integers(0, H - 1))
        hh = int(rng.integers(2, 18))
        shift = int(rng.integers(-80, 81))
        g[y0:y0 + hh] = np.roll(g[y0:y0 + hh], shift, axis=1)
        if rng.random() < 0.6:
            g[y0:y0 + hh] += rng.uniform(-0.28, 0.34)
    # bright snow grains
    grains = rng.random((H, W)) < 0.035
    g[grains] = rng.uniform(0.84, 1.0, int(grains.sum()))
    dark = rng.random((H, W)) < 0.025
    g[dark] = rng.uniform(0.0, 0.10, int(dark.sum()))
    # horizontal TV scanning lines
    g[::2] *= 0.84
    g[1::2] *= 1.06
    # occasional wide bright tracking bar
    yb = int(rng.integers(20, H - 30))
    g[yb:yb + 5] = np.clip(g[yb:yb + 5] * 1.3 + 0.14, 0, 1)
    # soft CRT glow, then back to crisp-ish noise
    img = Image.fromarray(np.uint8(np.clip(g, 0, 1) * 255), "L").filter(ImageFilter.GaussianBlur(0.32))
    return img


for i in range(8):
    f = frame(202701 + i * 17)
    f.save(OUT / ("T_ForestStatic%02d.png" % i))
print("WROTE", 8, "frames to", OUT)
