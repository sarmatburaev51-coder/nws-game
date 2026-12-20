#!/usr/bin/env python3
"""Black-and-white ink illustrations for the school cutscene.

Original, procedurally hand-drawn artwork in the spirit of a scratched pen-and-ink
storybook (thick crooked outlines, cross-hatching, paper grain, ink splatters).
The ten full-screen pictures are exported as 1600x900 PNG textures for the HUD.
"""

from pathlib import Path
import math
import sys

import numpy as np
from PIL import Image, ImageChops, ImageDraw, ImageFont
from scipy.ndimage import gaussian_filter


ROOT = Path(__file__).resolve().parents[3]
OUT = ROOT / "Saved" / "story_work" / "cutscene_art"
OUT.mkdir(parents=True, exist_ok=True)
W, H = 1600, 900
S = 2
FONT_DIR = Path("C:/Windows/Fonts")
INK = 9
DARK = 34
CHAR = 58
MID = 96
GRAY = 142
LIGHT = 192
PAPER = 252


def font(name, size):
    return ImageFont.truetype(str(FONT_DIR / name), int(round(size * S)))


class Ink:
    def __init__(self, seed=1):
        self.rng = np.random.default_rng(seed)
        self.im = Image.new("L", (W * S, H * S), 255)
        self.d = ImageDraw.Draw(self.im)

    def _dense(self, pts, closed, step):
        p = [tuple(map(float, q)) for q in pts]
        if closed:
            p.append(p[0])
        out = []
        for a, b in zip(p[:-1], p[1:]):
            dx, dy = b[0] - a[0], b[1] - a[1]
            length = math.hypot(dx, dy)
            n = max(1, int(length / step))
            for k in range(n):
                t = k / n
                out.append((a[0] + dx * t, a[1] + dy * t))
        out.append(p[-1])
        return np.array(out, dtype=float)

    def _wobble(self, pts, closed=False, amp=0.9, step=17, smooth=True):
        d = self._dense(pts, closed, step)
        n = len(d)
        if n < 2:
            return d
        tangent = np.zeros_like(d)
        tangent[1:-1] = d[2:] - d[:-2]
        tangent[0] = d[1] - d[0]
        tangent[-1] = d[-1] - d[-2]
        norm = np.hypot(tangent[:, 0], tangent[:, 1])
        norm[norm < 1e-4] = 1.0
        nx = -tangent[:, 1] / norm
        ny = tangent[:, 0] / norm
        a = self.rng.normal(0.0, amp, n)
        if smooth and n > 6:
            k = np.array([1, 2, 3, 4, 3, 2, 1], dtype=float)
            k /= k.sum()
            a = np.convolve(np.pad(a, 3, mode="edge"), k, mode="valid")
        b = self.rng.normal(0.0, amp * 0.25, n)
        return d + np.column_stack((nx * a + tangent[:, 0] / norm * b, ny * a + tangent[:, 1] / norm * b))

    def stroke(self, pts, width=2.4, color=INK, closed=False, jitter=0.9, passes=2, step=17):
        for p in range(passes):
            w = self._wobble(pts, closed, jitter, step)
            w *= S
            lw = max(1, int(round(width * S * (0.9 if p == 0 else 0.72))))
            self.d.line([tuple(q) for q in w], fill=int(color + (p * 10)), width=lw, joint="curve")

    def poly(self, pts, fill=None, outline=None, width=2.4, jitter=1.0, passes=1, outline_jitter=0.8):
        if fill is not None:
            w = self._wobble(pts, True, jitter, step=22)
            self.d.polygon([tuple(q * S) for q in w], fill=int(fill))
        if outline is not None:
            self.stroke(pts, width, outline, True, outline_jitter, passes)

    def ellipse(self, cx, cy, rx, ry, fill=None, outline=None, width=2.4, rot=0.0, n=56,
                jitter=0.7, passes=1, outline_jitter=0.55):
        pts = []
        cr, sr = math.cos(math.radians(rot)), math.sin(math.radians(rot))
        for i in range(n):
            a = i * 2.0 * math.pi / n
            x, y = rx * math.cos(a), ry * math.sin(a)
            pts.append((cx + x * cr - y * sr, cy + x * sr + y * cr))
        self.poly(pts, fill, outline, width, jitter, passes, outline_jitter)

    def arc(self, cx, cy, rx, ry, a0, a1, color=INK, width=2.2, jitter=0.7, passes=1, n=30):
        pts = []
        for i in range(n + 1):
            a = math.radians(a0 + (a1 - a0) * i / n)
            pts.append((cx + rx * math.cos(a), cy + ry * math.sin(a)))
        self.stroke(pts, width, color, False, jitter, passes, step=10)

    def hatch(self, poly, angle=45.0, spacing=11.0, width=1.25, color=95, jitter=0.5):
        mask = Image.new("L", self.im.size, 0)
        ImageDraw.Draw(mask).polygon([(x * S, y * S) for x, y in poly], fill=255)
        layer = Image.new("L", self.im.size, 255)
        ld = ImageDraw.Draw(layer)
        a = math.radians(angle)
        dx, dy = math.cos(a), math.sin(a)
        nx, ny = -dy, dx
        xs = [p[0] for p in poly]
        ys = [p[1] for p in poly]
        cx, cy = (min(xs) + max(xs)) / 2.0, (min(ys) + max(ys)) / 2.0
        ext = math.hypot(max(xs) - min(xs), max(ys) - min(ys)) / 2.0 + 20
        c = -ext
        while c <= ext:
            jx = self.rng.normal(0.0, jitter)
            jy = self.rng.normal(0.0, jitter)
            x0 = cx + nx * c - dx * ext + jx
            y0 = cy + ny * c - dy * ext + jy
            x1 = cx + nx * c + dx * ext - jx
            y1 = cy + ny * c + dy * ext - jy
            ld.line([(x0 * S, y0 * S), (x1 * S, y1 * S)], fill=int(color), width=max(1, int(round(width * S))))
            c += spacing * self.rng.uniform(0.82, 1.15)
        darker = ImageChops.darker(self.im, layer)
        self.im.paste(darker, (0, 0), mask)
        self.d = ImageDraw.Draw(self.im)

    def scribble(self, cx, cy, rx, ry, color=25, lines=18, width=1.7, turns=7.0, jitter=0.3):
        pts = []
        for i in range(lines * 20):
            t = i / (lines * 20 - 1)
            a = t * turns * 2.0 * math.pi
            r = (0.25 + 0.75 * abs(math.sin(a * 0.5 + 0.7))) * (0.45 + 0.55 * t)
            pts.append((cx + rx * r * math.cos(a) + self.rng.normal(0, jitter),
                        cy + ry * r * math.sin(a) + self.rng.normal(0, jitter)))
        self.d.line([(x * S, y * S) for x, y in pts], fill=int(color), width=max(1, int(round(width * S))), joint="curve")

    def text(self, xy, txt, size, fill=INK, fname="Inkfree.ttf", anchor="mm", angle=0.0, spacing=0):
        fnt = font(fname, size)
        if angle == 0.0:
            self.d.text((xy[0] * S, xy[1] * S), txt, font=fnt, fill=int(fill), anchor=anchor, spacing=spacing)
            return
        tmp = Image.new("L", (1800, 500), 255)
        td = ImageDraw.Draw(tmp)
        td.text((900, 250), txt, font=fnt, fill=int(fill), anchor="mm")
        # A separate opacity mask: paste only the letter strokes, never the white card.
        mask = Image.new("L", (1800, 500), 0)
        md = ImageDraw.Draw(mask)
        md.text((900, 250), txt, font=fnt, fill=255, anchor="mm")
        tmp = tmp.rotate(angle, resample=Image.BICUBIC, expand=False, fillcolor=255)
        mask = mask.rotate(angle, resample=Image.BICUBIC, expand=False, fillcolor=0)
        self.im.paste(tmp, (int(xy[0] * S - 900), int(xy[1] * S - 250)), mask)
        self.d = ImageDraw.Draw(self.im)

    def blot(self, cx, cy, r, color=INK, n=20):
        pts = []
        for i in range(n):
            a = i * 2 * math.pi / n
            rr = r * (0.55 + 0.55 * self.rng.random())
            pts.append((cx + rr * math.cos(a), cy + rr * math.sin(a)))
        self.poly(pts, color, None, 0, 0.2)

    def splatter(self, cx, cy, spread, count=30, rmin=1.0, rmax=4.5, color=INK):
        for _ in range(count):
            r = self.rng.uniform(0, spread)
            a = self.rng.uniform(0, 2 * math.pi)
            rr = rmin + (rmax - rmin) * (self.rng.random() ** 2.2)
            self.blot(cx + r * math.cos(a), cy + r * math.sin(a) * 0.7, rr, color, 12)

    def finish(self, path, seed=0, paper_base=237.0, vignette=0.15, grain=3.2, warm=1.0):
        ink = np.asarray(self.im.resize((W, H), Image.Resampling.LANCZOS), dtype=np.float32) / 255.0
        rng = np.random.default_rng(seed + 9001)
        fine = rng.normal(0, 1, (H, W)).astype(np.float32)
        fine = gaussian_filter(fine, 0.55)
        coarse = gaussian_filter(rng.normal(0, 1, (H, W)).astype(np.float32), 55.0)
        coarse /= max(1e-5, coarse.std())
        mid = gaussian_filter(rng.normal(0, 1, (H, W)).astype(np.float32), 4.0)
        mid /= max(1e-5, mid.std())
        yy, xx = np.mgrid[0:H, 0:W]
        rr = np.sqrt(((xx - W * 0.5) / (W * 0.55)) ** 2 + ((yy - H * 0.5) / (H * 0.62)) ** 2)
        vig = 1.0 - vignette * np.clip(rr, 0, 1.5) ** 2.3
        paper = paper_base + 3.4 * coarse + 2.1 * mid + grain * fine
        img = np.clip(ink * paper * vig, 0, 255)
        rgb = np.stack((img * 1.0, img * 0.988, img * 0.955), axis=-1)
        Image.fromarray(np.clip(rgb, 0, 255).astype(np.uint8), "RGB").save(path)
        print("WROTE", path.name)


# ---------------------------------------------------------------------------
# Shared ink motifs
# ---------------------------------------------------------------------------

def branch(ink, x, y, angle, length, width, depth, seed_rng, color=INK, droop=0.0):
    """A crooked bare branch with a few twigs."""
    if depth <= 0 or length < 5:
        return
    pts = [(x, y)]
    ang = angle
    cx, cy = x, y
    for i in range(3):
        ang += seed_rng.normal(0, 0.23) + droop * 0.02
        cx += math.cos(ang) * length / 3.0
        cy += math.sin(ang) * length / 3.0
        pts.append((cx, cy))
    ink.stroke(pts, max(1.0, width), color, False, 0.6, 1, 12)
    for _ in range(2 if depth > 1 else 1):
        branch(ink, cx, cy, ang + seed_rng.choice([-1, 1]) * seed_rng.uniform(0.35, 0.95),
               length * seed_rng.uniform(0.52, 0.72), width * 0.64, depth - 1, seed_rng, color, droop)


def bare_tree(ink, x, ground, height, width, seed=1, color=INK, twigs=3, crown=0.35):
    rng = np.random.default_rng(seed)
    # trunk with roots
    top = ground - height * (1.0 - crown)
    side = width * rng.uniform(0.7, 1.3)
    trunk = [(x - width * 0.62, ground), (x - width * 0.42, ground - height * 0.20),
             (x - width * 0.34, ground - height * 0.48), (x - width * 0.25, top),
             (x + width * 0.18, top - 8), (x + width * 0.28, ground - height * 0.50),
             (x + width * 0.45, ground - height * 0.22), (x + width * 0.75, ground)]
    ink.poly(trunk, CHAR, INK, 2.6, 1.0)
    ink.hatch(trunk, 72, 7.5, 1.0, 110, 0.3)
    # trunk highlights: a few pale bark scratches
    for _ in range(7):
        yy = ground - rng.uniform(0.08, 0.68) * height
        ink.stroke([(x + side * rng.uniform(-0.18, 0.1), yy), (x + side * rng.uniform(-0.1, 0.2), yy - rng.uniform(8, 24))],
                   1.1, LIGHT, False, 0.3, 1, 11)
    # roots
    for sign in (-1, 1):
        ink.stroke([(x + sign * width * 0.25, ground - height * 0.035),
                    (x + sign * width * rng.uniform(1.0, 1.7), ground + rng.uniform(2, 10))], 2.2, INK, False, 0.5, 1, 15)
    # main limbs
    for i in range(twigs):
        a = -math.pi / 2 + rng.uniform(-1.0, 1.0)
        bx = x + rng.uniform(-width * 0.25, width * 0.25)
        by = top + rng.uniform(0, height * 0.10)
        branch(ink, bx, by, a, height * rng.uniform(0.24, 0.39), width * 0.34, 3, rng, INK, droop=rng.uniform(-1, 1))
    # dark scribbled crown/fog
    ink.scribble(x + width * rng.uniform(-0.7, 0.8), top - height * 0.10, width * rng.uniform(4.0, 6.5),
                 width * rng.uniform(2.3, 3.3), color=CHAR, lines=10, width=1.6, turns=5.0, jitter=2.0)
    ink.splatter(x + width * rng.uniform(-1.3, 1.3), top - height * 0.12, width * 4.0, 40, 0.8, 3.0, CHAR)


def slender_man(ink, x, ground, height, color=INK, highlight=70, face=PAPER):
    """Tall, unnaturally thin suited figure with a blank oval head."""
    h = height
    head_rx, head_ry = h * 0.055, h * 0.068
    head_cy = ground - h + head_ry
    torso_top = head_cy + head_ry + h * 0.055
    torso_bot = ground - h * 0.46
    hip = ground - h * 0.45
    # legs (very long and straight)
    for side in (-1, 1):
        leg = [(x + side * h * 0.045, hip + h * 0.01), (x + side * h * 0.06, ground - h * 0.17),
               (x + side * h * 0.075, ground - h * 0.025), (x + side * h * 0.03, ground),
               (x + side * h * 0.01, ground - h * 0.04), (x + side * h * 0.025, hip + h * 0.04)]
        ink.poly(leg, color, INK, 1.9, 0.55)
    # shoes
    for side in (-1, 1):
        ink.ellipse(x + side * h * 0.06, ground - h * 0.012, h * 0.06, h * 0.018, INK, INK, 1.0, jitter=0.4)
    # jacket torso: narrow waist, slightly broader shoulders
    sh_y = torso_top + h * 0.04
    waist_y = hip + h * 0.015
    torso = [(x, torso_top - h * 0.015),
             (x - h * 0.115, sh_y), (x - h * 0.090, torso_top + h * 0.16),
             (x - h * 0.060, waist_y - h * 0.02), (x - h * 0.068, waist_y + h * 0.055),
             (x, waist_y + h * 0.075), (x + h * 0.068, waist_y + h * 0.055),
             (x + h * 0.060, waist_y - h * 0.02), (x + h * 0.090, torso_top + h * 0.16),
             (x + h * 0.115, sh_y)]
    ink.poly(torso, color, INK, 2.1, 0.8)
    ink.hatch(torso, 76, h * 0.020, 0.95, highlight, 0.25)
    # white shirt front and tie
    shirt = [(x - h * 0.028, torso_top + h * 0.005), (x + h * 0.028, torso_top + h * 0.005),
             (x + h * 0.010, torso_top + h * 0.18), (x - h * 0.010, torso_top + h * 0.18)]
    ink.poly(shirt, face, INK, 1.35, 0.35, outline_jitter=0.35)
    tie = [(x - h * 0.008, torso_top + h * 0.035), (x + h * 0.008, torso_top + h * 0.035),
           (x + h * 0.020, torso_top + h * 0.155), (x, torso_top + h * 0.205), (x - h * 0.020, torso_top + h * 0.155)]
    ink.poly(tie, INK, INK, 1.0, 0.25)
    ink.stroke([(x - h * 0.028, torso_top + h * 0.005), (x - h * 0.040, torso_top + h * 0.095)], 1.5, highlight, False, 0.35, 1)
    ink.stroke([(x + h * 0.028, torso_top + h * 0.005), (x + h * 0.040, torso_top + h * 0.095)], 1.5, highlight, False, 0.35, 1)
    # absurdly long arms with long fingers, sleeves tapering to wrists at knee height
    for side in (-1, 1):
        sx, sy = x + side * h * 0.105, sh_y + h * 0.015
        ex, ey = x + side * h * 0.16, ground - h * 0.245
        wx, wy = x + side * h * 0.135, ground - h * 0.20
        arm = [(sx, sy), (ex, ey), (wx, wy), (wx - side * h * 0.028, wy - h * 0.03),
               (sx - side * h * 0.024, sy + h * 0.032)]
        ink.poly(arm, color, INK, 1.8, 0.6)
        # white cuff then long pale fingers
        ink.stroke([(wx - side * h * 0.012, wy - h * 0.01), (wx - side * h * 0.018, wy + h * 0.02)], 2.2, face, False, 0.2, 1)
        for k in range(3):
            fx = wx - side * h * 0.020 + side * k * h * 0.012
            ink.stroke([(fx, wy + h * 0.01), (fx + side * h * 0.006, wy + h * 0.036 + k * h * 0.005),
                        (fx + side * h * 0.002, wy + h * 0.066 + k * h * 0.004)], 1.35, face, False, 0.25, 1, step=8)
    # neck, collar and blank white head (no face at all)
    ink.poly([(x - h * 0.018, torso_top - h * 0.01), (x + h * 0.018, torso_top - h * 0.01),
              (x + h * 0.022, head_cy + head_ry * 0.8), (x - h * 0.022, head_cy + head_ry * 0.8)], face, INK, 1.35, 0.3)
    ink.ellipse(x, head_cy, head_rx, head_ry, face, INK, 2.5, rot=-2, jitter=0.6, outline_jitter=0.6)
    # a slight gray crescent on the blank head to make it look hollow/moon-like
    ink.hatch([(x - head_rx * 0.8, head_cy + head_ry * 0.3), (x + head_rx * 0.15, head_cy + head_ry * 0.3),
               (x + head_rx * 0.55, head_cy + head_ry * 0.86), (x - head_rx * 0.4, head_cy + head_ry * 0.80)], 30, 3.6, 0.9, 160, 0.2)
    ink.stroke([(x - head_rx * 0.86, head_cy + head_ry * 0.3), (x - head_rx * 0.55, head_cy + head_ry * 0.75),
                (x + head_rx * 0.05, head_cy + head_ry * 0.91)], 1.3, 140, False, 0.4, 1)


def sarmat_bust(ink, cx, cy, r, look=0.0, wide=0.0, hood=True, seed=5):
    """Front-facing Sarmat head with messy ink hair, round glasses and black hoodie.

    r is the head half-height in final pixels. wide=1 raises the brows / opens the mouth.
    """
    rng = np.random.default_rng(seed)
    lw = max(2.0, r * 0.030)
    jt = min(1.0, r * 0.006)
    # ears
    for side in (-1, 1):
        ink.ellipse(cx + side * r * 0.89, cy + r * 0.07, r * 0.12, r * 0.21, PAPER, INK, lw * 0.8, jitter=jt)
        ink.stroke([(cx + side * r * 0.89, cy + r * 0.00), (cx + side * r * 0.88, cy + r * 0.04),
                    (cx + side * r * 0.86, cy + r * 0.10)], lw * 0.45, 100, False, jt, 1)
    # neck
    ink.poly([(cx - r * 0.30, cy + r * 0.72), (cx + r * 0.30, cy + r * 0.72),
              (cx + r * 0.38, cy + r * 1.18), (cx - r * 0.38, cy + r * 1.18)], 213, INK, lw * 0.85, jt)
    ink.hatch([(cx - r * 0.30, cy + r * 0.79), (cx + r * 0.16, cy + r * 0.79),
               (cx + r * 0.28, cy + r * 1.14), (cx - r * 0.30, cy + r * 1.14)], 66, max(4.0, r * 0.055), lw * 0.30, 155, 0.3)
    if hood:
        torso = [(cx - r * 0.43, cy + r * 0.95), (cx - r * 1.22, cy + r * 1.24),
                 (cx - r * 1.65, cy + r * 1.62), (cx - r * 1.82, cy + r * 2.65),
                 (cx + r * 1.82, cy + r * 2.65), (cx + r * 1.65, cy + r * 1.62),
                 (cx + r * 1.22, cy + r * 1.24), (cx + r * 0.43, cy + r * 0.95),
                 (cx + r * 0.35, cy + r * 1.22), (cx - r * 0.35, cy + r * 1.22)]
        ink.poly(torso, 19, INK, lw * 1.05, jt * 1.2)
        # hood folds & highlights
        ink.stroke([(cx - r * 0.55, cy + r * 1.10), (cx - r * 0.98, cy + r * 1.50), (cx - r * 1.20, cy + r * 2.14)], lw * 0.42, 100, False, jt, 1)
        ink.stroke([(cx + r * 0.55, cy + r * 1.10), (cx + r * 0.98, cy + r * 1.50), (cx + r * 1.20, cy + r * 2.14)], lw * 0.42, 100, False, jt, 1)
        ink.stroke([(cx - r * 0.35, cy + r * 1.20), (cx - r * 0.75, cy + r * 1.75), (cx - r * 0.82, cy + r * 2.25)], lw * 0.35, 78, False, jt, 1)
        ink.stroke([(cx + r * 0.35, cy + r * 1.20), (cx + r * 0.75, cy + r * 1.75), (cx + r * 0.82, cy + r * 2.25)], lw * 0.35, 78, False, jt, 1)
        ink.hatch([(cx + r * 0.95, cy + r * 1.55), (cx + r * 1.6, cy + r * 1.65), (cx + r * 1.75, cy + r * 2.58),
                   (cx + r * 1.1, cy + r * 2.58)], 66, max(5.0, r * 0.07), lw * 0.30, 85, 0.35)
        # white drawstrings
        for side in (-1, 1):
            pts = [(cx + side * r * 0.24, cy + r * 1.21), (cx + side * r * 0.27, cy + r * 1.55),
                   (cx + side * r * 0.22, cy + r * 1.95), (cx + side * r * 0.27, cy + r * 2.17)]
            ink.stroke(pts, lw * 0.55, 245, False, jt * 1.1, 1, 16)
            ink.ellipse(cx + side * r * 0.27, cy + r * 2.22, lw * 0.55, lw * 1.1, 235, INK, lw * 0.25, jitter=jt)
    # face silhouette with a slightly pointed chin
    face = [(cx - r * 0.67, cy - r * 0.58), (cx - r * 0.84, cy - r * 0.14), (cx - r * 0.82, cy + r * 0.25),
            (cx - r * 0.61, cy + r * 0.66), (cx - r * 0.27, cy + r * 0.87), (cx, cy + r * 0.93),
            (cx + r * 0.27, cy + r * 0.87), (cx + r * 0.61, cy + r * 0.66), (cx + r * 0.82, cy + r * 0.25),
            (cx + r * 0.84, cy - r * 0.14), (cx + r * 0.67, cy - r * 0.58), (cx, cy - r * 0.72)]
    ink.poly(face, PAPER, INK, lw, jt)
    # cheek and jaw shadows (cross-hatched)
    ink.hatch([(cx - r * 0.82, cy + r * 0.12), (cx - r * 0.55, cy + r * 0.05),
               (cx - r * 0.42, cy + r * 0.56), (cx - r * 0.62, cy + r * 0.66)], 66, max(5.0, r * 0.06), lw * 0.32, 160, 0.3)
    ink.hatch([(cx - r * 0.44, cy + r * 0.69), (cx + r * 0.30, cy + r * 0.82),
               (cx + r * 0.20, cy + r * 0.90), (cx - r * 0.25, cy + r * 0.86)], 22, max(4.0, r * 0.045), lw * 0.28, 150, 0.25)
    ink.hatch([(cx + r * 0.55, cy + r * 0.0), (cx + r * 0.80, cy - r * 0.14),
               (cx + r * 0.80, cy + r * 0.25), (cx + r * 0.60, cy + r * 0.61)], 114, max(5.0, r * 0.06), lw * 0.30, 168, 0.3)
    # a few freckles / ink flecks
    for side in (-1, 1):
        for _ in range(4):
            ink.blot(cx + side * r * rng.uniform(0.25, 0.52), cy + r * rng.uniform(0.20, 0.33),
                     rng.uniform(lw * 0.10, lw * 0.18), 75, 8)
    # hair: shaggy black cap with white scratch highlights
    hair = [(cx - r * 0.96, cy - r * 0.10), (cx - r * 0.96, cy - r * 0.58), (cx - r * 0.78, cy - r * 0.95),
            (cx - r * 0.58, cy - r * 1.11), (cx - r * 0.40, cy - r * 0.96), (cx - r * 0.18, cy - r * 1.16),
            (cx + r * 0.04, cy - r * 0.99), (cx + r * 0.28, cy - r * 1.17), (cx + r * 0.45, cy - r * 0.94),
            (cx + r * 0.70, cy - r * 1.06), (cx + r * 0.86, cy - r * 0.82), (cx + r * 0.96, cy - r * 0.46),
            (cx + r * 0.91, cy - r * 0.07), (cx + r * 0.78, cy - r * 0.38), (cx + r * 0.58, cy - r * 0.51),
            (cx + r * 0.28, cy - r * 0.56), (cx - r * 0.08, cy - r * 0.50), (cx - r * 0.38, cy - r * 0.59),
            (cx - r * 0.66, cy - r * 0.44)]
    ink.poly(hair, 13, INK, lw * 0.95, jt * 1.5)
    for _ in range(6):
        a = rng.uniform(-0.68, 0.55)
        bx = cx + a * r
        ink.stroke([(bx, cy - r * rng.uniform(0.50, 0.78)), (bx + r * rng.uniform(0.05, 0.16), cy - r * rng.uniform(0.82, 1.03))],
                   lw * 0.28, rng.choice([95, 130]), False, jt, 1, 12)
    # glasses: two big round black rims with pale lenses
    lens_cx = [cx - r * 0.355, cx + r * 0.355]
    lens_cy = cy - r * 0.02
    lens_r = r * 0.305
    for lc in lens_cx:
        ink.ellipse(lc, lens_cy, lens_r, lens_r, 13, INK, lw * 0.7, rot=0, jitter=jt * 0.9, outline_jitter=jt)
        ink.ellipse(lc, lens_cy, lens_r * 0.80, lens_r * 0.80, 238, INK, lw * 0.38, rot=0, jitter=jt * 0.6, outline_jitter=jt * 0.7)
        # diagonal glass glare
        ink.stroke([(lc - lens_r * 0.50, lens_cy - lens_r * 0.08), (lc - lens_r * 0.10, lens_cy - lens_r * 0.48)],
                   lw * 0.50, 250, False, jt * 0.5, 1, 14)
        ink.stroke([(lc + lens_r * 0.16, lens_cy + lens_r * 0.30), (lc + lens_r * 0.52, lens_cy - lens_r * 0.05)],
                   lw * 0.28, 248, False, jt * 0.5, 1, 14)
    # bridge and temples
    ink.stroke([(lens_cx[0] + lens_r * 0.82, lens_cy - r * 0.02), (cx - r * 0.07, lens_cy - r * 0.06),
                (cx, lens_cy - r * 0.085), (cx + r * 0.07, lens_cy - r * 0.06),
                (lens_cx[1] - lens_r * 0.82, lens_cy - r * 0.02)], lw * 0.95, 12, False, jt, 1, 13)
    for side, lc in zip((-1, 1), lens_cx):
        ink.stroke([(lc + side * lens_r * 0.93, lens_cy - r * 0.03), (cx + side * r * 0.89, cy - r * 0.04)], lw * 0.85, 12, False, jt, 1, 15)
    # eyes behind the lenses: wide and disbelieving as wide -> 1
    iris_r = lens_r * (0.37 - 0.04 * wide)
    pupil_r = iris_r * (0.50 - 0.06 * wide)
    ey = lens_cy + r * 0.015
    for i, lc in enumerate(lens_cx):
        ex = lc + r * (0.03 + look * 0.085)
        ink.ellipse(ex, ey, iris_r, iris_r, 120, 12, lw * 0.55, jitter=jt * 0.4)
        ink.hatch([(ex - iris_r * 0.7, ey - iris_r * 0.3), (ex + iris_r * 0.1, ey - iris_r * 0.72),
                   (ex + iris_r * 0.6, ey + iris_r * 0.3), (ex - iris_r * 0.2, ey + iris_r * 0.72)],
                  35, max(2.6, r * 0.028), lw * 0.25, 68, 0.25)
        ink.ellipse(ex, ey, pupil_r, pupil_r, 7, 7, lw * 0.25, jitter=jt * 0.35)
        ink.ellipse(ex - pupil_r * 0.28, ey - pupil_r * 0.32, pupil_r * 0.28, pupil_r * 0.24, 250, None, 0, jitter=jt * 0.5)
        # upper eyelid arc and lower lid
        ink.arc(lc, lens_cy, lens_r * 0.68, lens_r * 0.66, 205 - 10 * wide, 335 + 10 * wide,
                8, lw * 0.42, jt * 0.7, 1, 16)
    # eyebrows: raised for disbelief
    for side in (-1, 1):
        bx = cx + side * r * 0.355
        by = cy - r * (0.455 + 0.035 * wide)
        ink.stroke([(bx - side * r * 0.22, by + r * 0.055 - wide * r * 0.02), (bx - side * r * 0.06, by + r * 0.005),
                    (bx + side * r * 0.12, by - r * 0.005 - wide * r * 0.025), (bx + side * r * 0.25, by + r * 0.035 - wide * r * 0.02)],
                   lw * 0.66, 12, False, jt * 0.8, 1, 12)
    # nose: tiny crooked line
    ink.stroke([(cx + r * 0.005, cy + r * 0.04), (cx - r * 0.02, cy + r * 0.23), (cx + r * 0.02, cy + r * 0.30),
                (cx + r * 0.065, cy + r * 0.285)], lw * 0.50, 18, False, jt, 1, 10)
    ink.stroke([(cx - r * 0.02, cy + r * 0.31), (cx + r * 0.035, cy + r * 0.325)], lw * 0.30, 70, False, jt, 1, 9)
    # mouth
    my = cy + r * 0.54
    if wide > 0.45:
        ink.ellipse(cx + r * 0.01, my, r * 0.13, r * (0.045 + 0.025 * wide), 35, 12, lw * 0.55, jitter=jt * 0.5)
        ink.stroke([(cx - r * 0.11, my - r * 0.02), (cx - r * 0.03, my - r * 0.055), (cx + r * 0.06, my - r * 0.045)],
                   lw * 0.35, 230, False, jt * 0.5, 1, 9)
    else:
        ink.stroke([(cx - r * 0.15, my + r * 0.005), (cx - r * 0.04, my - r * 0.012),
                    (cx + r * 0.07, my + r * 0.003), (cx + r * 0.16, my - r * 0.012)], lw * 0.55, 15, False, jt, 1, 11)
    ink.stroke([(cx - r * 0.04, my + r * 0.085), (cx + r * 0.02, my + r * 0.092), (cx + r * 0.07, my + r * 0.083)],
               lw * 0.25, 120, False, jt, 1, 9)
    return


def faceless_student(ink, cx, cy, r, hair_style=0, coat=24, seed=1, shoulders=True, tilt=0.0):
    """A classmate: blank pale head with no eyes, nose or mouth; only hair and a dark uniform."""
    rng = np.random.default_rng(seed)
    lw = max(1.8, r * 0.030)
    # shoulders and collar behind the head
    if shoulders:
        ink.poly([(cx - r * 0.42, cy + r * 0.84), (cx - r * 1.30, cy + r * 1.17),
                  (cx - r * 1.75, cy + r * 1.60), (cx - r * 1.8, cy + r * 2.45),
                  (cx + r * 1.8, cy + r * 2.45), (cx + r * 1.75, cy + r * 1.60),
                  (cx + r * 1.30, cy + r * 1.17), (cx + r * 0.42, cy + r * 0.84)], coat, INK, lw, 0.8)
        ink.hatch([(cx + r * 0.55, cy + r * 1.25), (cx + r * 1.6, cy + r * 1.35), (cx + r * 1.78, cy + r * 2.38),
                   (cx + r * 0.72, cy + r * 2.38)], 66, max(5.0, r * 0.075), lw * 0.3, max(35, coat + 45), 0.3)
        # white collar
        ink.poly([(cx - r * 0.43, cy + r * 0.88), (cx - r * 0.05, cy + r * 1.38), (cx - r * 0.22, cy + r * 1.54),
                  (cx - r * 0.62, cy + r * 1.02)], 235, INK, lw * 0.55, 0.4)
        ink.poly([(cx + r * 0.43, cy + r * 0.88), (cx + r * 0.05, cy + r * 1.38), (cx + r * 0.22, cy + r * 1.54),
                  (cx + r * 0.62, cy + r * 1.02)], 225, INK, lw * 0.55, 0.4)
    # neck
    ink.poly([(cx - r * 0.28, cy + r * 0.68), (cx + r * 0.28, cy + r * 0.68),
              (cx + r * 0.39, cy + r * 1.03), (cx - r * 0.39, cy + r * 1.03)], 220, INK, lw * 0.8, 0.5)
    # head: a completely featureless blank oval
    ink.ellipse(cx, cy, r * 0.81, r, 245, INK, lw * 1.05, rot=tilt, jitter=0.05 * r, outline_jitter=min(1.1, r * 0.005))
    # soft rim shading, no facial marks
    ink.hatch([(cx + r * 0.46, cy - r * 0.55), (cx + r * 0.82, cy - r * 0.20), (cx + r * 0.61, cy + r * 0.58),
               (cx + r * 0.28, cy + r * 0.87), (cx + r * 0.37, cy + r * 0.12)], 76, max(4.0, r * 0.07), lw * 0.28, 178, 0.3)
    ink.hatch([(cx - r * 0.73, cy + r * 0.25), (cx - r * 0.48, cy + r * 0.42), (cx - r * 0.22, cy + r * 0.85),
               (cx - r * 0.50, cy + r * 0.74)], 28, max(4.0, r * 0.08), lw * 0.26, 190, 0.3)
    # ears
    for side in (-1, 1):
        ink.ellipse(cx + side * r * 0.83, cy + r * 0.05, r * 0.105, r * 0.17, 235, INK, lw * 0.7, jitter=0.4)
    # hair only
    if hair_style == 0:  # messy short hair
        pts = [(cx - r * 0.88, cy - r * 0.15), (cx - r * 0.92, cy - r * 0.60), (cx - r * 0.67, cy - r * 0.95),
               (cx - r * 0.42, cy - r * 1.10), (cx - r * 0.18, cy - r * 0.96), (cx + r * 0.06, cy - r * 1.16),
               (cx + r * 0.30, cy - r * 0.98), (cx + r * 0.55, cy - r * 1.10), (cx + r * 0.76, cy - r * 0.88),
               (cx + r * 0.93, cy - r * 0.47), (cx + r * 0.89, cy - r * 0.08), (cx + r * 0.63, cy - r * 0.46),
               (cx + r * 0.2, cy - r * 0.48), (cx - r * 0.18, cy - r * 0.42), (cx - r * 0.55, cy - r * 0.54)]
        ink.poly(pts, 26, INK, lw * 0.9, 0.9)
        ink.hatch(pts, 76, max(5, r * 0.08), lw * 0.26, 80, 0.3)
    elif hair_style == 1:  # long straight hair / bob around the face
        hair = [(cx - r * 1.0, cy - r * 0.20), (cx - r * 0.97, cy - r * 0.66), (cx - r * 0.68, cy - r * 0.99),
                (cx - r * 0.15, cy - r * 1.15), (cx + r * 0.38, cy - r * 1.04), (cx + r * 0.78, cy - r * 0.76),
                (cx + r * 0.98, cy - r * 0.33), (cx + r * 1.03, cy + r * 0.62), (cx + r * 0.82, cy + r * 0.94),
                (cx + r * 0.71, cy + r * 0.30), (cx + r * 0.72, cy - r * 0.24), (cx + r * 0.44, cy - r * 0.53),
                (cx - r * 0.42, cy - r * 0.54), (cx - r * 0.72, cy - r * 0.23), (cx - r * 0.72, cy + r * 0.30),
                (cx - r * 0.82, cy + r * 0.96), (cx - r * 1.04, cy + r * 0.58)]
        ink.poly(hair, 22, INK, lw * 0.9, 1.0)
        for k in range(8):
            xx = cx - r * 0.85 + k * r * 0.25
            ink.stroke([(xx, cy - r * 0.85 + abs(k - 4) * r * 0.05), (xx + rng.normal(0, r * 0.02), cy + r * 0.82)],
                       lw * 0.25, 100, False, 0.5, 1, 18)
    elif hair_style == 2:  # side-parted hair, neat
        hair = [(cx - r * 0.86, cy - r * 0.15), (cx - r * 0.90, cy - r * 0.58), (cx - r * 0.64, cy - r * 0.94),
                (cx - r * 0.20, cy - r * 1.11), (cx + r * 0.24, cy - r * 1.08), (cx + r * 0.62, cy - r * 0.86),
                (cx + r * 0.84, cy - r * 0.52), (cx + r * 0.84, cy - r * 0.18), (cx + r * 0.38, cy - r * 0.46),
                (cx - r * 0.04, cy - r * 0.68), (cx - r * 0.42, cy - r * 0.45), (cx - r * 0.70, cy - r * 0.35)]
        ink.poly(hair, 34, INK, lw * 0.9, 0.8)
        ink.hatch(hair, 62, max(5, r * 0.07), lw * 0.25, 102, 0.3)
    else:  # curly / round hair
        for (dx, dy, rr) in [(-0.55, -0.68, 0.43), (-0.15, -0.84, 0.46), (0.28, -0.80, 0.45), (0.60, -0.52, 0.38)]:
            ink.ellipse(cx + r * dx, cy + r * dy, r * rr, r * rr, 30, INK, lw * 0.8, jitter=0.8)
        ink.hatch([(cx - r * 0.85, cy - r * 0.82), (cx + r * 0.85, cy - r * 0.7), (cx + r * 0.82, cy - r * 0.38),
                   (cx - r * 0.85, cy - r * 0.38)], 70, max(5, r * 0.075), lw * 0.3, 86, 0.3)


def sarmat_walking_back(ink, cx, base, height, stride=1.0, seed=9):
    """Sarmat from behind, walking, with his big school backpack."""
    rng = np.random.default_rng(seed)

    def P(dx, dy):
        return (cx + dx * height, base + dy * height)

    lw = max(2.2, height * 0.012)
    step = 0.035 * height * stride
    step_n = step / height
    # legs: left planted, right stepping
    leg_l = [P(-0.090, -0.455), P(-0.022, -0.455), P(-0.028, -0.245), P(-0.052, -0.070),
             P(-0.130, -0.036), P(-0.128, -0.255)]
    leg_r = [P(0.028, -0.455), P(0.096, -0.455), P(0.100, -0.245), P(0.135 + step / height, -0.085),
             P(0.060 + step / height, -0.052), P(0.042, -0.250)]
    for leg in (leg_l, leg_r):
        ink.poly(leg, 23, INK, lw, 0.8)
        ink.hatch(leg, 82, max(4.0, height * 0.022), lw * 0.28, 72, 0.3)
    # shoes
    ink.ellipse(cx - height * 0.085, base - height * 0.014, height * 0.070, height * 0.030, 18, INK, lw, rot=2, jitter=0.6)
    ink.ellipse(cx + height * 0.095 + step, base - height * 0.023, height * 0.075, height * 0.031, 18, INK, lw, rot=-6, jitter=0.6)
    ink.stroke([(cx - height * 0.10, base - height * 0.004), (cx - height * 0.055, base - height * 0.001)], lw * 0.55, 240, False, 0.6, 1)
    # left and right arms (right swings slightly)
    arm_l = [P(-0.150, -0.750), P(-0.190, -0.745), P(-0.225, -0.575), P(-0.158, -0.480),
             P(-0.118, -0.487), P(-0.128, -0.590)]
    arm_r = [P(0.150, -0.750), P(0.192, -0.745), P(0.236 + step_n * 0.2, -0.580), P(0.185 + step_n * 0.2, -0.475),
             P(0.145 + step_n * 0.2, -0.485), P(0.128, -0.590)]
    ink.poly(arm_l, 20, INK, lw, 0.8)
    ink.poly(arm_r, 20, INK, lw, 0.8)
    ink.stroke([P(-0.185, -0.70), P(-0.20, -0.58)], lw * 0.35, 105, False, 0.6, 1)
    ink.stroke([P(0.19, -0.70), P(0.21 + step_n * 0.1, -0.57)], lw * 0.35, 105, False, 0.6, 1)
    # small pale hands
    ink.ellipse(cx - height * 0.142, base - height * 0.477, height * 0.026, height * 0.035, 225, INK, lw * 0.85, jitter=0.4)
    ink.ellipse(cx + height * 0.168 + step * 0.2, base - height * 0.472, height * 0.026, height * 0.035, 225, INK, lw * 0.85, jitter=0.4)
    # hoodie torso
    torso = [P(-0.148, -0.765), P(-0.175, -0.72), P(-0.125, -0.510), P(-0.108, -0.435),
             P(0.108, -0.435), P(0.125, -0.510), P(0.175, -0.72), P(0.148, -0.765),
             P(0.075, -0.805), P(-0.075, -0.805)]
    ink.poly(torso, 18, INK, lw, 0.9)
    # hood bunched behind the neck
    hood = [P(-0.115, -0.810), P(-0.13, -0.770), P(-0.078, -0.735), P(0.0, -0.748), P(0.078, -0.735),
            P(0.13, -0.770), P(0.115, -0.810), P(0.035, -0.831), P(-0.035, -0.831)]
    ink.poly(hood, 27, INK, lw, 0.8)
    ink.stroke([P(-0.095, -0.787), P(0.0, -0.764), P(0.095, -0.787)], lw * 0.42, 110, False, 0.6, 1)
    # head from behind: dark hair, pale ears
    for side in (-1, 1):
        ink.ellipse(cx + side * height * 0.091, base - height * 0.874, height * 0.022, height * 0.036, 218, INK, lw * 0.85, jitter=0.4)
    hair = [P(-0.087, -0.843), P(-0.096, -0.886), P(-0.083, -0.925), P(-0.052, -0.946), P(-0.036, -0.925),
            P(-0.018, -0.959), P(0.008, -0.930), P(0.036, -0.953), P(0.058, -0.922), P(0.086, -0.917),
            P(0.096, -0.871), P(0.085, -0.832), P(0.055, -0.812), P(0.0, -0.805), P(-0.055, -0.812)]
    ink.poly(hair, 14, INK, lw, 0.9)
    for _ in range(4):
        xx = -0.06 + _ * 0.04
        ink.stroke([P(xx, -0.925), P(xx + rng.uniform(-0.015, 0.015), -0.845)], lw * 0.25, 100, False, 0.5, 1)
    # pale neck strip below the hair
    ink.poly([P(-0.045, -0.832), P(0.045, -0.832), P(0.055, -0.807), P(-0.055, -0.807)], 212, INK, lw * 0.7, 0.4)
    # backpack over the hoodie: large, rectangular, leather shades and stitch marks
    bag = [P(-0.170, -0.735), P(-0.160, -0.755), P(-0.105, -0.770), P(0.105, -0.770), P(0.160, -0.755),
           P(0.175, -0.730), P(0.182, -0.500), P(0.160, -0.470), P(0.11, -0.458), P(-0.11, -0.458),
           P(-0.160, -0.470), P(-0.182, -0.500)]
    ink.poly(bag, 108, INK, lw * 1.12, 0.9)
    ink.hatch(bag, 70, max(4.5, height * 0.026), lw * 0.28, 55, 0.35)
    # flap
    flap = [P(-0.168, -0.739), P(-0.152, -0.760), P(0.0, -0.768), P(0.156, -0.757), P(0.170, -0.726),
            P(0.115, -0.620), P(0.0, -0.590), P(-0.105, -0.620)]
    ink.poly(flap, 46, INK, lw * 1.0, 0.8)
    ink.hatch(flap, 30, max(4.5, height * 0.030), lw * 0.25, 88, 0.3)
    # front pocket
    pocket = [P(-0.110, -0.575), P(0.110, -0.575), P(0.126, -0.510), P(0.102, -0.462), P(-0.102, -0.462), P(-0.126, -0.510)]
    ink.stroke(pocket, lw * 0.78, INK, True, 0.6, 2, 14)
    ink.stroke([P(-0.110, -0.560), P(0.108, -0.560)], lw * 0.55, 30, False, 0.4, 1, 15)
    # zipper line + little buckle clasp
    ink.stroke([P(-0.11, -0.590), P(0.0, -0.598), P(0.11, -0.590)], lw * 0.58, 232, False, 0.5, 1, 15)
    ink.ellipse(cx + height * 0.068, base - height * 0.588, height * 0.018, height * 0.013, 228, INK, lw * 0.55, jitter=0.3)
    ink.stroke([P(-0.13, -0.70), P(-0.16, -0.70)], lw * 0.4, 210, False, 0.3, 1)
    ink.stroke([P(0.13, -0.70), P(0.16, -0.70)], lw * 0.4, 210, False, 0.3, 1)


def school_window_scene(with_figure=True, seed=10, caption_placeholder=False):
    ink = Ink(seed)
    # sky and distant cloud hatching
    ink.poly([(0, 0), (W, 0), (W, H), (0, H)], 232)
    for _ in range(7):
        y = 90 + _ * 38 + ink.rng.uniform(-14, 14)
        x = ink.rng.uniform(120, 800)
        w = ink.rng.uniform(160, 500)
        ink.stroke([(x, y), (x + w * 0.35, y - ink.rng.uniform(4, 18)), (x + w * 0.7, y + ink.rng.uniform(-8, 7)),
                    (x + w, y - ink.rng.uniform(0, 9))], 1.4, 170, False, 0.8, 1, 26)
    # distant hills / hedge
    ink.poly([(0, 630), (200, 595), (420, 610), (680, 565), (900, 600), (1210, 550), (1600, 595), (1600, 900), (0, 900)], 180)
    ink.hatch([(0, 635), (1600, 585), (1600, 785), (0, 800)], 78, 12, 1.2, 135, 0.4)
    # ground and grass tufts
    ink.poly([(0, 700), (370, 672), (680, 695), (1010, 660), (1320, 690), (1600, 665), (1600, 900), (0, 900)], 148)
    for _ in range(130):
        gx = ink.rng.uniform(60, 1540)
        gy = ink.rng.uniform(700, 880)
        if 650 < gy < 860 and (gx < 120 or gx > 1480):
            continue
        ink.stroke([(gx, gy), (gx + ink.rng.uniform(-4, 4), gy - ink.rng.uniform(7, 24)),
                    (gx + ink.rng.uniform(-9, 9), gy - ink.rng.uniform(12, 26))], 1.0, ink.rng.choice([INK, 45, 70]), False, 0.2, 1, 7)
    # path / bare patch
    ink.poly([(250, 900), (470, 740), (880, 730), (1270, 900)], 190, None, 0, 1.5)
    ink.hatch([(250, 900), (470, 740), (880, 730), (1270, 900)], 16, 20, 1.0, 165, 0.6)
    # big bare trees at the edges; a gap where the figure stands
    bare_tree(ink, 335, 800, 650, 73, seed=seed + 1, twigs=4)
    bare_tree(ink, 575, 710, 555, 44, seed=seed + 2, twigs=3)
    bare_tree(ink, 1320, 790, 680, 78, seed=seed + 3, twigs=4)
    bare_tree(ink, 875, 740, 500, 38, seed=seed + 4, twigs=3)
    # thin trees between the big ones, including the place where the watcher stands
    for tx, th, tw in [(720, 430, 22), (1208, 500, 25), (1015, 700, 32), (1480, 610, 46)]:
        bare_tree(ink, tx, 790, th, tw, seed=seed + tx, twigs=2, crown=0.28)
    if with_figure:
        slender_man(ink, 1065, 742, 500, INK, 72, PAPER)
        # low shrub in front of his lower legs, but leave the silhouette readable
        ink.scribble(1065, 750, 85, 22, 30, 10, 2.0, 6.5, 1.2)
    else:
        # same spot, now empty: just bare branches and a falling leaf
        ink.stroke([(1030, 740), (1044, 720), (1060, 728), (1080, 705), (1100, 718)], 2.0, 40, False, 1.1, 1, 9)
        for j in range(3):
            lx = 1110 + j * 14
            ly = 610 + j * 33
            ink.ellipse(lx, ly, 6, 2.4, 40, 10, 0.8, rot=35 + j * 24)
    # foreground window interior: heavy dark frame around the opening
    # wall corners
    ink.poly([(0, 0), (155, 80), (155, 790), (0, 900)], 13)
    ink.poly([(1600, 0), (1450, 82), (1450, 790), (1600, 900)], 16)
    ink.poly([(0, 0), (1600, 0), (1450, 86), (155, 86)], 24)
    ink.poly([(0, 900), (1600, 900), (1450, 790), (155, 790)], 15)
    # frame outline and width
    frame = [(152, 76), (1454, 76), (1454, 792), (152, 792)]
    ink.stroke(frame, 16, 12, True, 1.0, 2, 26)
    ink.stroke(frame, 4.2, 210, True, 0.8, 1, 26)
    inner = [(173, 96), (1433, 96), (1433, 772), (173, 772)]
    ink.stroke(inner, 5.0, 10, True, 0.9, 2, 23)
    # central mullion and transom with wood grain
    ink.poly([(793, 96), (828, 96), (828, 772), (793, 772)], 27, INK, 3.0, 0.8)
    ink.poly([(173, 180), (1433, 180), (1433, 212), (173, 212)], 29, INK, 3.0, 0.8)
    for gx in range(800, 826, 5):
        ink.stroke([(gx, 104), (gx + 3, 760)], 0.8, 100, False, 0.6, 1, 40)
    for gy in range(190, 210, 5):
        ink.stroke([(180, gy), (1428, gy + 2)], 0.8, 95, False, 0.5, 1, 50)
    # window latch: a dark brass plate on the mullion with a little swinging lever
    ink.poly([(784, 451), (803, 451), (803, 501), (784, 501)], 23, INK, 2.0, 0.4)
    ink.ellipse(793, 474, 5, 8, 184, INK, 1.3, jitter=0.25)
    ink.stroke([(793, 480), (793, 511), (815, 535)], 3.0, 13, False, 0.4, 1)
    # curtains at the top corners, dark folds
    curtain_l = [(176, 95), (340, 95), (385, 208), (330, 300), (280, 250), (310, 420), (215, 470), (176, 330)]
    curtain_r = [(1430, 96), (1265, 96), (1220, 210), (1280, 300), (1335, 255), (1305, 420), (1395, 475), (1430, 330)]
    for cur, col in ((curtain_l, 38), (curtain_r, 32)):
        ink.poly(cur, col, INK, 2.6, 1.0)
        ink.hatch(cur, 78, 8, 1.4, 112, 0.5)
        for k in range(3):
            x0 = 195 + k * 45 if cur is curtain_l else 1390 - k * 45
            ink.stroke([(x0, 120), (x0 + ink.rng.uniform(-18, 18), 260), (x0 + ink.rng.uniform(-35, 35), 400)], 1.2, 150, False, 0.6, 1, 17)
    # sill and bottom wall
    ink.poly([(142, 790), (1460, 790), (1540, 856), (74, 856)], 27, INK, 2.8, 0.8)
    ink.hatch([(150, 800), (1450, 800), (1515, 845), (100, 845)], 9, 9, 1.3, 100, 0.4)
    ink.stroke([(120, 860), (1470, 860)], 3.5, 9, False, 0.8, 1, 30)
    # diagonal pale glare on glass and a few specks
    ink.stroke([(340, 600), (730, 250)], 7.0, 245, False, 0.6, 1, 26)
    ink.stroke([(400, 620), (650, 380)], 2.2, 225, False, 0.6, 1, 20)
    ink.stroke([(980, 640), (1330, 330)], 4.5, 242, False, 0.6, 1, 26)
    ink.splatter(1180, 720, 140, 45, 0.7, 3.3, 30)
    ink.splatter(350, 160, 120, 35, 0.8, 3.0, 25)
    ink.finish(OUT / ("T_SchoolCutscene03_WindowFigure.png" if with_figure else "T_SchoolCutscene06_WindowEmpty.png"),
               seed=seed, vignette=0.19, grain=3.4)


def cloud_scribble(ink, cx, cy, w, h, color=168, loops=3):
    pts = []
    for k in range(loops):
        yy = cy + (k - (loops - 1) / 2) * h * 0.34
        pts += [(cx - w * 0.5, yy + 4), (cx - w * 0.28, yy - h * 0.18), (cx - w * 0.1, yy - h * 0.05),
                (cx + w * 0.08, yy - h * 0.24), (cx + w * 0.28, yy - h * 0.04), (cx + w * 0.5, yy + 5)]
    ink.stroke(pts, 1.6, color, False, 1.4, 1, 26)


def birds(ink, cx, cy, spread, color=INK):
    for i in range(4):
        bx = cx + ink.rng.uniform(-spread, spread)
        by = cy + ink.rng.uniform(-spread * 0.35, spread * 0.35)
        s = ink.rng.uniform(8, 20)
        ink.stroke([(bx - s, by - s * 0.25), (bx - s * 0.35, by - s * 0.65), (bx, by), (bx + s * 0.4, by - s * 0.7),
                    (bx + s, by - s * 0.3)], 2.2, color, False, 0.5, 1, 8)


def school_bell_scene(seed=61):
    ink = Ink(seed)
    rng = ink.rng
    ink.poly([(0, 0), (W, 0), (W, H), (0, H)], 38)
    ink.hatch([(0, 0), (W, 0), (W, H), (0, H)], 68, 17, 1.5, 82, 0.8)
    # the old wooden beam holding the bell
    beam = [(0, 58), (1600, 24), (1600, 222), (0, 252)]
    ink.poly(beam, 76, INK, 4.5, 1.0)
    ink.hatch(beam, 3, 9, 1.3, 118, 0.5)
    for gy in range(70, 245, 17):
        ink.stroke([(0, gy + rng.uniform(-7, 7)), (800, gy - 18 + rng.uniform(-9, 9)), (1600, gy - 44 + rng.uniform(-7, 7))],
                   1.0, 45, False, 0.6, 1, 50)
    ink.stroke([(0, 252), (1600, 222)], 3.0, 17, False, 0.8, 1, 44)
    # iron bracket and loop
    ink.poly([(905, 222), (1000, 218), (990, 246), (912, 250)], 20, INK, 2.8, 0.6)
    ink.ellipse(946, 252, 26, 30, None, INK, 6.0, jitter=0.6)
    ink.arc(946, 252, 36, 40, 190, 352, 150, 1.3, 0.7, 1, 18)
    ink.blot(918, 232, 4.3, 230, 10)
    ink.blot(978, 230, 4.0, 230, 10)
    # bell body, a big flaring brass school bell
    cx = 946
    outer = [(cx - 47, 278), (cx - 73, 309), (cx - 86, 345), (cx - 151, 397), (cx - 199, 467),
             (cx - 233, 542), (cx - 251, 586), (cx - 286, 612), (cx - 314, 648), (cx - 284, 680),
             (cx - 190, 664), (cx - 95, 651), (cx, 648), (cx + 95, 651), (cx + 190, 664),
             (cx + 284, 680), (cx + 314, 648), (cx + 286, 612), (cx + 251, 586),
             (cx + 233, 542), (cx + 199, 467), (cx + 151, 397), (cx + 86, 345), (cx + 73, 309), (cx + 47, 278)]
    ink.poly(outer, 146, INK, 5.0, 1.2)
    ink.hatch(outer, 66, 10.5, 1.3, 52, 0.45)
    ink.hatch([(cx - 190, 400), (cx - 60, 340), (cx - 86, 550), (cx - 230, 634)], 70, 8, 1.2, 44, 0.4)
    # bright metal streaks
    for i in range(4):
        off = 94 + i * 22
        ink.stroke([(cx - off, 420 + i * 20), (cx - off - 26, 500 + i * 21), (cx - off - 34, 590 + i * 7)],
                   8.0 - i * 1.1, 235, False, 0.9, 1, 18)
    ink.stroke([(cx + 128, 435), (cx + 187, 545), (cx + 218, 604)], 5.0, 218, False, 0.7, 1, 19)
    # rim band
    rim = [(cx - 314, 648), (cx - 284, 680), (cx - 190, 664), (cx - 95, 651), (cx, 648),
           (cx + 95, 651), (cx + 190, 664), (cx + 284, 680), (cx + 314, 648), (cx + 269, 625),
           (cx + 170, 640), (cx, 626), (cx - 170, 640), (cx - 269, 625)]
    ink.poly(rim, 51, INK, 3.0, 0.9)
    ink.hatch(rim, 8, 6, 1.2, 120, 0.4)
    # dark opening under the bell and clapper
    ink.ellipse(cx, 652, 220, 30, 17, INK, 3.0, jitter=0.8)
    ink.poly([(cx - 14, 650), (cx + 14, 650), (cx + 19, 715), (cx - 19, 715)], 20, INK, 2.5, 0.5)
    ink.ellipse(cx, 735, 54, 56, 64, INK, 4.1, jitter=0.7)
    ink.ellipse(cx - 19, 718, 17, 15, 235, None, 0, jitter=0.4)
    ink.hatch([(cx + 6, 699), (cx + 48, 721), (cx + 38, 772), (cx - 10, 786)], 55, 6.5, 1.1, 32, 0.3)
    # motion lines / ringing arcs
    for side in (-1, 1):
        for k in range(4):
            rx = 375 + k * 52
            ry = 238 + k * 45
            col = [225, 210, 193, 178][k]
            wd = [5.6, 4.4, 3.3, 2.2][k]
            ink.arc(cx, 510, rx, ry + 50, -58 if side > 0 else 238, 58 if side > 0 else 122, col, wd, 1.8, 1, 32)
    # ink lettering, like a shout on the page
    ink.text((327, 358), "ДЗЫНЬ!", 93, 242, "segoeprb.ttf", "mm", angle=11)
    ink.text((1278, 368), "ДЗЫНЬ!", 77, 242, "segoeprb.ttf", "mm", angle=-9)
    ink.splatter(330, 425, 180, 58, 1.0, 5.0, PAPER)
    ink.splatter(1295, 430, 140, 50, 1.0, 4.8, PAPER)
    ink.splatter(890, 760, 140, 40, 0.8, 3.4, INK)
    # rough white border for the picture
    ink.stroke([(20, 22), (1580, 20), (1580, 880), (20, 880)], 3.5, 220, True, 2.4, 2, 32)
    ink.finish(OUT / "T_SchoolCutscene09_Bell.png", seed=seed, paper_base=235, vignette=0.20, grain=3.8)


def road_to_school_scene(seed=7):
    ink = Ink(seed)
    rng = ink.rng
    ink.poly([(0, 0), (W, 0), (W, H), (0, H)], 240)
    # morning sky, thin clouds and a few uneasy birds
    ink.poly([(0, 0), (W, 0), (W, 570), (0, 585)], 242)
    cloud_scribble(ink, 270, 145, 380, 85, 166, 3)
    cloud_scribble(ink, 760, 95, 310, 70, 184, 3)
    cloud_scribble(ink, 1280, 160, 370, 78, 170, 3)
    cloud_scribble(ink, 690, 250, 260, 55, 196, 2)
    birds(ink, 600, 140, 100, 35)
    birds(ink, 1180, 95, 68, 50)
    # distant horizon with crooked houses
    ink.poly([(0, 555), (180, 530), (300, 545), (540, 515), (700, 535), (880, 520), (1600, 500), (1600, 900), (0, 900)], 183)
    ink.hatch([(0, 560), (1600, 500), (1600, 690), (0, 730)], 82, 15, 1.35, 128, 0.5)
    # ground
    ink.poly([(0, 620), (250, 592), (600, 615), (920, 588), (1350, 605), (1600, 575), (1600, 900), (0, 900)], 160)
    ink.hatch([(0, 635), (1600, 590), (1600, 780), (0, 790)], 81, 11, 1.1, 120, 0.5)
    # crooked school building
    wall = [(838, 326), (1380, 288), (1418, 594), (822, 604)]
    ink.poly(wall, 190, INK, 4.2, 1.1)
    ink.hatch(wall, 82, 10, 1.15, 146, 0.5)
    # faint brickwork
    for row in range(13):
        yy = 350 + row * 19
        ink.stroke([(837 - row * 1.0, yy), (1400 - row * 1.5, yy - 23)], 0.8, 160, False, 0.5, 1, 33)
        for k in range(13):
            xx = 855 + k * 43 + (row % 2) * 20
            ink.stroke([(xx, yy), (xx - 1, yy + 15)], 0.7, 160, False, 0.4, 1, 12)
    # steep sagging roof
    roof = [(802, 346), (1062, 176), (1436, 290), (1396, 316), (1064, 222), (850, 357)]
    ink.poly(roof, 38, INK, 4.2, 1.2)
    ink.hatch(roof, 27, 7.5, 1.25, 86, 0.45)
    for k in range(16):
        xx = 860 + k * 34
        ink.stroke([(xx, 337 - k * 9), (xx + 8, 320 - k * 9)], 1.0, 135, False, 0.5, 1, 12)
    ink.splatter(1090, 205, 170, 70, 0.9, 3.7, 34)
    # little crooked bell tower on the roof
    ink.poly([(1008, 206), (1008, 130), (1082, 98), (1132, 134), (1128, 214)], 124, INK, 3.0, 0.8)
    ink.poly([(993, 132), (1078, 76), (1150, 130), (1122, 142), (1079, 108), (1010, 147)], 31, INK, 3.0, 0.9)
    ink.ellipse(1068, 166, 21, 32, 14, INK, 2.5, jitter=0.6)
    ink.ellipse(1068, 176, 12, 11, 130, INK, 1.4, jitter=0.4)
    ink.stroke([(1033, 149), (1033, 192)], 1.4, 220, False, 0.4, 1)
    ink.stroke([(1101, 148), (1101, 194)], 1.4, 220, False, 0.4, 1)
    # windows: tall sleepy panes with white frames
    for row, wy in ((0, 368), (1, 468)):
        xs = [884, 986, 1160, 1246, 1326] if row == 0 else [870, 965, 1228, 1320]
        for i, wx in enumerate(xs):
            ww = 56 if row == 0 else 58
            wh = 67 if row == 0 else 62
            tilt = (i - 2) * 1.8 + row * 1.5
            pts = [(wx, wy - row * 13 + tilt), (wx + ww, wy - 3 - row * 13 - tilt), (wx + ww, wy + wh - row * 13 - tilt),
                   (wx, wy + wh - row * 13 + tilt)]
            ink.poly(pts, 27, INK, 2.9, 0.8)
            ink.poly([(wx + 7, wy + 6 - row * 13 + tilt), (wx + ww - 7, wy + 8 - row * 13 - tilt),
                      (wx + ww - 7, wy + wh - 5 - row * 13 - tilt), (wx + 7, wy + wh - 6 - row * 13 + tilt)], 55, 10, 1.3, 0.4)
            ink.stroke([(wx + ww * 0.5, wy + 6 - row * 13), (wx + ww * 0.5, wy + wh - 5 - row * 13)], 2.4, 226, False, 0.4, 1)
            ink.stroke([(wx + 6, wy + wh * 0.5 - row * 13), (wx + ww - 6, wy + wh * 0.5 - row * 13)], 2.4, 226, False, 0.4, 1)
            ink.stroke([(wx + 11, wy + wh - 16 - row * 13), (wx + ww - 16, wy + 11 - row * 13)], 1.1, 185, False, 0.4, 1)
    # central arched door and steps
    door_cx = 1096
    ink.poly([(door_cx - 49, 596), (door_cx - 49, 516), (door_cx - 27, 486), (door_cx, 475),
              (door_cx + 27, 486), (door_cx + 49, 516), (door_cx + 49, 596)], 20, INK, 4.0, 0.8)
    ink.arc(door_cx, 520, 48, 44, 180, 360, 228, 3.0, 0.8, 1, 22)
    ink.stroke([(door_cx, 505), (door_cx, 594)], 2.2, 152, False, 0.6, 1)
    ink.stroke([(door_cx - 42, 560), (door_cx + 42, 558)], 1.6, 120, False, 0.4, 1)
    ink.ellipse(door_cx + 27, 553, 4, 5, 230, INK, 1.2, jitter=0.2)
    # sign above the door
    ink.poly([(979, 430), (1218, 421), (1218, 467), (979, 475)], 248, INK, 3.2, 0.9)
    ink.hatch([(979, 430), (1218, 421), (1218, 467), (979, 475)], 78, 8, 0.8, 184, 0.3)
    ink.text((1098, 447), "ШКОЛА", 40, 14, "segoeprb.ttf", "mm", angle=-2)
    # steps
    for k in range(4):
        ink.poly([(door_cx - 92 - k * 17, 603 + k * 10), (door_cx + 92 + k * 17, 600 + k * 10),
                  (door_cx + 102 + k * 17, 613 + k * 10), (door_cx - 104 - k * 17, 616 + k * 10)], 198 - k * 8, INK, 2.2, 0.8)
    # flying buttresses/vent? simple drainpipes
    ink.stroke([(1415, 312), (1423, 590), (1447, 620)], 3.0, 20, False, 0.6, 1, 24)
    ink.stroke([(840, 333), (832, 565), (819, 585)], 3.0, 20, False, 0.6, 1, 24)
    # bare trees around the path
    bare_tree(ink, 140, 760, 670, 82, seed=seed + 31, twigs=4)
    bare_tree(ink, 1510, 710, 690, 80, seed=seed + 32, twigs=4)
    bare_tree(ink, 755, 610, 360, 31, seed=seed + 33, twigs=3, crown=0.30)
    # crooked iron fence on the left
    for k in range(8):
        fx = 245 + k * 52
        fy = 588 - k * 2
        ink.stroke([(fx, fy + 90), (fx + 3, fy - 30), (fx - 2, fy - 48)], 3.0, 27, False, 0.6, 1, 15)
        ink.stroke([(fx - 10, fy - 20), (fx + 11, fy - 25)], 2.1, 27, False, 0.4, 1)
    ink.stroke([(230, 629), (630, 600)], 3.2, 27, False, 0.7, 1, 25)
    ink.stroke([(230, 680), (630, 652)], 3.2, 27, False, 0.7, 1, 25)
    # winding path to the school door
    path = [(350, 900), (650, 795), (913, 681), (1048, 612), (1148, 607), (1192, 684), (1080, 790), (1010, 900)]
    ink.poly(path, 217, INK, 2.8, 1.5)
    ink.hatch(path, 25, 33, 1.0, 181, 0.5)
    for k in range(9):
        yy = 660 + k * 27
        ink.stroke([(720 + k * 30, yy), (900 + k * 12, yy - 5)], 1.0, 150, False, 1.0, 1, 28)
        if k < 5:
            ink.stroke([(860 + k * 30, yy - 20), (938 + k * 16, yy - 28)], 0.9, 156, False, 1.0, 1, 22)
    # grass tufts and fallen leaves
    for _ in range(120):
        gx = rng.uniform(15, 1580)
        gy = rng.uniform(640, 895)
        if 350 < gx < 1200 and 620 < gy < 895:
            continue
        ink.stroke([(gx, gy), (gx + rng.uniform(-4, 4), gy - rng.uniform(7, 20)),
                    (gx + rng.uniform(-8, 8), gy - rng.uniform(10, 25))], 1.1, rng.choice([30, 58, 86]), False, 0.2, 1, 7)
    for _ in range(16):
        lx, ly = rng.uniform(250, 1300), rng.uniform(660, 880)
        ink.ellipse(lx, ly, rng.uniform(6, 10), rng.uniform(2.5, 4.0), rng.choice([35, 55, 83]), 18, 0.8, rot=rng.uniform(-60, 60), jitter=0.3)
    # Sarmat, from behind, walking to school
    sarmat_walking_back(ink, 520, 864, 352, stride=1.0, seed=seed + 2)
    # ink spatters and edge texture
    ink.splatter(1170, 820, 140, 40, 0.7, 3.1, 28)
    ink.splatter(270, 250, 190, 42, 0.8, 3.4, 28)
    ink.finish(OUT / "T_SchoolCutscene00_Road.png", seed=seed, paper_base=239, vignette=0.15, grain=3.1)


def school_yard_scene(seed=72):
    ink = Ink(seed)
    rng = ink.rng
    ink.poly([(0, 0), (W, 0), (W, H), (0, H)], 239)
    cloud_scribble(ink, 810, 120, 430, 90, 171, 3)
    cloud_scribble(ink, 1260, 215, 300, 64, 186, 2)
    cloud_scribble(ink, 480, 230, 250, 55, 190, 2)
    birds(ink, 1170, 150, 110, 40)
    birds(ink, 620, 110, 70, 50)
    # distant fence, hills and ground
    ink.poly([(0, 530), (260, 500), (560, 525), (840, 490), (1190, 510), (1600, 480), (1600, 900), (0, 900)], 183)
    ink.hatch([(0, 555), (1600, 510), (1600, 700), (0, 735)], 78, 18, 1.25, 134, 0.6)
    for k in range(22):
        fx = 250 + k * 63
        fy = 600 - k * 4
        ink.stroke([(fx, fy + 62), (fx + 2, fy - 22), (fx - 2, fy - 37)], 2.2, 37, False, 0.6, 1, 15)
    ink.stroke([(240, 616), (1600, 553)], 2.7, 38, False, 0.8, 1, 38)
    ink.stroke([(240, 664), (1600, 597)], 2.5, 42, False, 0.8, 1, 38)
    # school wall/back exit on the left, cropped by the frame
    ink.poly([(0, 40), (225, 62), (240, 740), (0, 800)], 173, INK, 4.2, 0.9)
    ink.hatch([(0, 40), (225, 62), (240, 740), (0, 800)], 78, 11, 1.2, 128, 0.5)
    for k in range(10):
        yy = 80 + k * 23
        ink.stroke([(0, yy), (224, yy + 22)], 0.9, 143, False, 0.5, 1, 30)
    ink.poly([(106, 735), (106, 455), (138, 420), (190, 409), (235, 436), (248, 480), (248, 739)], 26, INK, 3.8, 0.9)
    ink.arc(176, 477, 76, 71, 180, 360, 195, 2.0, 0.8, 1, 22)
    ink.stroke([(172, 490), (174, 730)], 2.4, 137, False, 0.6, 1, 30)
    ink.ellipse(222, 596, 5, 7, 232, INK, 1.4, jitter=0.3)
    for k in range(3):
        ink.poly([(75 - k * 18, 741 + k * 9), (270 + k * 18, 741 + k * 9), (286 + k * 18, 752 + k * 9), (58 - k * 18, 752 + k * 9)],
                 178 - k * 7, INK, 2.1, 0.8)
    # ground
    ink.poly([(0, 760), (260, 710), (650, 722), (980, 690), (1370, 706), (1600, 670), (1600, 900), (0, 900)], 155)
    ink.hatch([(0, 760), (1600, 675), (1600, 830), (0, 850)], 82, 15, 1.2, 122, 0.5)
    # a path from the door
    ink.poly([(118, 760), (240, 760), (540, 900), (80, 900)], 209, INK, 2.6, 1.2)
    ink.hatch([(118, 760), (240, 760), (540, 900), (80, 900)], 24, 30, 0.9, 175, 0.4)
    # the trees where the tall man had stood - now empty
    bare_tree(ink, 655, 780, 640, 72, seed=seed + 4, twigs=4)
    bare_tree(ink, 856, 744, 420, 38, seed=seed + 5, twigs=3)
    bare_tree(ink, 1035, 790, 715, 72, seed=seed + 6, twigs=4)
    bare_tree(ink, 1224, 772, 535, 47, seed=seed + 7, twigs=3)
    bare_tree(ink, 1476, 735, 520, 58, seed=seed + 8, twigs=3)
    bare_tree(ink, 500, 740, 360, 23, seed=seed + 9, twigs=2, crown=0.27)
    bare_tree(ink, 1112, 755, 300, 21, seed=seed + 10, twigs=2, crown=0.25)
    # wind lines and drifting leaves in the empty gap
    for k in range(8):
        yy = 320 + k * 34
        ink.stroke([(500 + k * 22, yy + 24), (650 + k * 30, yy + 14), (770 + k * 16, yy + 23),
                    (885 + k * 12, yy + 3)], 1.3 + (k % 3) * 0.4, rng.choice([90, 120, 150]), False, 1.4, 1, 30)
    for k in range(13):
        lx = rng.uniform(520, 1120)
        ly = rng.uniform(330, 790)
        ink.ellipse(lx, ly, rng.uniform(5, 9), rng.uniform(2, 3.7), rng.choice([35, 55, 80]), 20, 0.8, rot=rng.uniform(-80, 80), jitter=0.3)
    # grass tufts
    for _ in range(110):
        gx = rng.uniform(20, 1570)
        gy = rng.uniform(740, 890)
        if gx < 540 and gy > 760:
            continue
        ink.stroke([(gx, gy), (gx + rng.uniform(-4, 4), gy - rng.uniform(7, 20)),
                    (gx + rng.uniform(-8, 8), gy - rng.uniform(11, 25))], 1.0, rng.choice([30, 58, 86]), False, 0.2, 1, 7)
    # Sarmat has come out to look.  A large back view, standing still.
    sarmat_walking_back(ink, 1245, 856, 335, stride=0.0, seed=seed + 12)
    ink.splatter(980, 840, 160, 45, 0.8, 3.5, 30)
    ink.splatter(780, 280, 135, 35, 0.8, 3.2, 28)
    ink.finish(OUT / "T_SchoolCutscene08_Yard.png", seed=seed, paper_base=239, vignette=0.16, grain=3.2)


def blink_frame_scene(seed=41):
    """One black frame with a closing eyelid slit, for the 0.4 s blink."""
    ink = Ink(seed)
    ink.poly([(0, 0), (W, 0), (W, H), (0, H)], 8)
    ink.hatch([(0, 0), (W, 0), (W, H), (0, H)], 67, 22, 1.5, 28, 0.9)
    # a tiny remembered glint in the dark: the white lash-like slit of a closing eye
    top = [(228, 462), (480, 422), (680, 408), (800, 406), (940, 409), (1130, 423), (1372, 462)]
    bot = [(1372, 462), (1130, 450), (940, 438), (800, 435), (680, 438), (480, 451), (228, 462)]
    ink.poly(top + bot, 232, INK, 4.5, 1.3)
    ink.hatch(top + bot, 12, 5, 1.5, 122, 0.6)
    for k in range(10):
        a = -1.18 + k * 0.262
        x0 = 800 + 470 * math.cos(a)
        y0 = 470 + 36 * math.sin(a) * 0.9
        ink.stroke([(x0, y0), (x0 - 18 * math.sin(a), y0 + 24), (x0 - 28 * math.sin(a), y0 + 50)], 2.2, 14, False, 0.7, 1, 10)
    ink.stroke([(390, 482), (402, 552), (370, 640)], 2.0, 170, False, 1.4, 1, 22)
    ink.stroke([(1180, 487), (1162, 570), (1205, 666)], 1.6, 135, False, 1.4, 1, 22)
    ink.finish(OUT / "T_SchoolCutscene05_Blink.png", seed=seed, paper_base=226, vignette=0.22, grain=4.0)


def sarmat_eyes_scene(seed=42):
    ink = Ink(seed)
    # nervous, radiating background: a dark halo with light scratches
    ink.poly([(0, 0), (W, 0), (W, H), (0, H)], 45)
    ink.hatch([(0, 0), (W, 0), (W, H), (0, H)], 69, 16, 1.5, 92, 0.8)
    for k in range(46):
        a = k * 2 * math.pi / 46 + ink.rng.normal(0, 0.03)
        r0 = ink.rng.uniform(540, 620)
        r1 = ink.rng.uniform(830, 1160)
        ink.stroke([(800 + r0 * math.cos(a), 460 + r0 * math.sin(a) * 0.7),
                    (800 + r1 * math.cos(a), 460 + r1 * math.sin(a) * 0.7)], ink.rng.uniform(1.2, 3.0),
                   ink.rng.choice([140, 170, 195, 220]), False, 1.6, 1, 28)
    # enormous close-up of Sarmat: wide eyes, raised brows, tiny pupils
    sarmat_bust(ink, 800, 500, 462, look=0.36, wide=1.0, hood=True, seed=seed + 1)
    # a few white specks and scratches around the face
    ink.splatter(900, 800, 380, 60, 1.2, 4.2, 205)
    ink.splatter(360, 180, 200, 30, 1.0, 3.8, 210)
    ink.finish(OUT / "T_SchoolCutscene04_Eyes.png", seed=seed, paper_base=231, vignette=0.20, grain=3.6)


def draw_school_desk_and_student(ink, cx, top_y, scale, kind=0, sarmat=False, seed=1, facing=0.0):
    """A desk with a faceless pupil behind it (drawn back-to-front in a row)."""
    rng = np.random.default_rng(seed)
    r = 63.0 * scale
    head_cy = top_y - r * 1.36
    if sarmat:
        sarmat_bust(ink, cx, head_cy, r, look=0.8, wide=0.0, hood=True, seed=seed + 5)
    else:
        faceless_student(ink, cx, head_cy, r, hair_style=kind % 4, coat=int(rng.choice([26, 34, 42])), seed=seed,
                         shoulders=True)
    # desk top: a slightly wonky trapezoid
    lw = max(1.7, 2.0 * scale)
    dt = [(cx - 164 * scale, top_y - 15 * scale), (cx + 171 * scale, top_y - 20 * scale),
          (cx + 137 * scale, top_y + 29 * scale), (cx - 140 * scale, top_y + 34 * scale)]
    ink.poly(dt, 94, INK, lw, 0.8)
    ink.hatch(dt, 12, 13 * scale, lw * 0.45, 130, 0.4)
    # top highlight and a scratched outline
    ink.stroke([(cx - 155 * scale, top_y - 9 * scale), (cx + 155 * scale, top_y - 12 * scale)], lw * 0.8, 170, False, 0.6, 1)
    front = [(cx - 140 * scale, top_y + 33 * scale), (cx + 137 * scale, top_y + 28 * scale),
             (cx + 125 * scale, top_y + 118 * scale), (cx - 124 * scale, top_y + 126 * scale)]
    ink.poly(front, 52, INK, lw, 0.8)
    ink.hatch(front, 74, 12 * scale, lw * 0.5, 94, 0.4)
    ink.stroke([(cx - 120 * scale, top_y + 101 * scale), (cx + 116 * scale, top_y + 96 * scale)], lw * 0.8, 17, False, 0.7, 1)
    # little handle hole / pencil groove on the desk front
    ink.ellipse(cx + 20 * scale, top_y + 100 * scale, 20 * scale, 4.2 * scale, 17, INK, lw * 0.6, jitter=0.3)
    # a few desk-top details: a sheet, pencil, inkwell or folded note
    if kind % 2 == 0:
        ink.poly([(cx - 84 * scale, top_y - 4 * scale), (cx - 22 * scale, top_y - 3 * scale),
                  (cx - 30 * scale, top_y + 20 * scale), (cx - 92 * scale, top_y + 19 * scale)], 236, 25, lw * 0.65, 0.5)
        ink.stroke([(cx - 75 * scale, top_y + 7 * scale), (cx - 40 * scale, top_y + 6 * scale)], lw * 0.55, 50, False, 0.5, 1)
    else:
        ink.ellipse(cx - 76 * scale, top_y + 8 * scale, 10 * scale, 13 * scale, 195, INK, lw * 0.8, jitter=0.5)
        ink.ellipse(cx - 76 * scale, top_y + 8 * scale, 5 * scale, 7 * scale, 23, INK, lw * 0.5, jitter=0.3)
    ink.stroke([(cx + 20 * scale, top_y + 13 * scale), (cx + 82 * scale, top_y - 4 * scale)], lw, 30, False, 0.4, 1)
    ink.stroke([(cx + 79 * scale, top_y - 7 * scale), (cx + 86 * scale, top_y - 3 * scale)], lw * 0.8, 160, False, 0.3, 1)
    # the desk legs as thick scratchy strokes
    for side in (-1, 1):
        x0 = cx + side * 96 * scale
        ink.stroke([(x0, top_y + 121 * scale), (x0 + side * 13 * scale, top_y + 235 * scale),
                    (x0 + side * 9 * scale, top_y + 322 * scale)], max(3.0, 5.0 * scale), 24, False, 0.8, 2, 20)
    return head_cy


def classroom_wide_scene(seed=21):
    ink = Ink(seed)
    rng = ink.rng
    # back wall
    ink.poly([(0, 0), (W, 0), (W, 560), (0, 560)], 212)
    ink.hatch([(0, 0), (W, 0), (W, 560), (0, 560)], 81, 13, 1.1, 172, 0.8)
    for k in range(15):
        ink.stroke([(0, 50 + k * 34), (1600, 45 + k * 34)], 0.9, 182, False, 0.7, 1, 48)
    # ceiling
    ink.poly([(0, 0), (W, 0), (W, 75), (0, 88)], 155, INK, 2.4, 0.8)
    ink.hatch([(0, 0), (W, 0), (W, 75), (0, 88)], 77, 16, 1.2, 105, 0.5)
    # hanging lamps
    for lx in (390, 860, 1250):
        ink.stroke([(lx, 72), (lx + rng.uniform(-8, 8), 122)], 2.2, 25, False, 0.7, 1, 15)
        ink.poly([(lx - 37, 126), (lx + 38, 125), (lx + 59, 164), (lx - 57, 166)], 52, INK, 2.4, 0.7)
        ink.ellipse(lx, 164, 46, 10, 230, INK, 2.0, jitter=0.5)
    # blackboard, scuffed with chalk
    board = [(136, 128), (677, 110), (696, 394), (130, 407)]
    ink.poly(board, 37, INK, 5.0, 0.9)
    ink.stroke([(151, 140), (665, 124), (681, 381), (145, 396)], 2.2, 89, True, 0.8, 1, 22)
    for _ in range(7):
        yy = 180 + _ * 28
        x0 = 185 + rng.uniform(-20, 30)
        x1 = 470 + rng.uniform(-30, 90)
        ink.stroke([(x0, yy), (x0 + (x1 - x0) * 0.33, yy + rng.uniform(-7, 7)),
                    (x0 + (x1 - x0) * 0.66, yy + rng.uniform(-5, 5)), (x1, yy + rng.uniform(-4, 4))],
                   1.4, rng.choice([92, 155, 190]), False, 1.0, 1, 22)
    # chalk ghost of a window drawn on the board
    ink.stroke([(510, 170), (625, 166), (630, 300), (512, 305)], 2.0, 117, True, 0.7, 1, 16)
    ink.stroke([(570, 168), (572, 303)], 1.6, 117, False, 0.5, 1)
    ink.stroke([(512, 236), (628, 234)], 1.6, 117, False, 0.5, 1)
    ink.ellipse(560, 345, 16, 18, None, 121, 1.6, jitter=0.6)
    ink.stroke([(138, 410), (700, 397)], 5.0, 29, False, 0.9, 1, 34)
    # window on the right of the back wall, with pale morning
    wx0, wy0, wx1, wy1 = 1138, 104, 1544, 436
    ink.poly([(wx0 - 18, wy0 - 16), (wx1 + 18, wy0 - 16), (wx1 + 18, wy1 + 15), (wx0 - 18, wy1 + 15)], 207, INK, 5.0, 0.9)
    ink.poly([(wx0, wy0), (wx1, wy0), (wx1, wy1), (wx0, wy1)], 241, INK, 3.5, 0.7)
    # outside: branches and far trees
    for k, bx in enumerate((1212, 1378, 1470)):
        ink.stroke([(bx, wy1), (bx + rng.uniform(-9, 9), 280), (bx + rng.uniform(-20, 20), 140)], 5.0 if k == 0 else 3.4, 63, False, 0.8, 1, 20)
        for j in range(3):
            branch(ink, bx + rng.uniform(-12, 12), 230 + j * 38, -1.8 + j * 0.6 + k * 0.25, 72, 2.1, 2, rng, 63)
    ink.stroke([(wx0 + wx1) * 0.5, wy0], 12, 40, False, 0.8, 1, 22) if False else None
    # white window bars
    ink.stroke([((wx0 + wx1) * 0.5, wy0), ((wx0 + wx1) * 0.5, wy1)], 12.0, 25, False, 0.7, 1, 22)
    ink.stroke([(wx0, 262), (wx1, 262)], 12.0, 25, False, 0.7, 1, 22)
    ink.stroke([(wx0 + 8, 272), (wx1 - 8, 272)], 2.0, 232, False, 0.6, 1, 22)
    # little brass sun-clock on the wall
    ink.ellipse(873, 116, 36, 36, 235, INK, 4.0, jitter=0.8)
    ink.ellipse(873, 116, 26, 26, None, 50, 1.4, jitter=0.4)
    for a in range(0, 360, 30):
        ink.stroke([(873 + 24 * math.cos(math.radians(a)), 116 + 24 * math.sin(math.radians(a))),
                    (873 + 29 * math.cos(math.radians(a)), 116 + 29 * math.sin(math.radians(a)))], 1.6, 35, False, 0.2, 1)
    ink.stroke([(873, 116), (873, 99)], 2.4, 14, False, 0.3, 1)
    ink.stroke([(873, 116), (887, 124)], 1.8, 14, False, 0.3, 1)
    # floor: wood planks in weak perspective
    ink.poly([(0, 560), (W, 560), (W, 900), (0, 900)], 152, INK, 3.0, 0.8)
    vp = (810, 480)
    for edge in (-880, -520, -160, 200, 560, 920, 1280):
        ink.stroke([(vp[0] + edge * 0.27, 560), (800 + edge, 900)], 1.5, 72, False, 0.7, 1, 34)
    for yy in (610, 675, 752, 838):
        ink.stroke([(0, yy + 5), (800, yy - 5), (1600, yy + 2)], 1.2, 85, False, 0.8, 1, 46)
    ink.hatch([(0, 565), (W, 565), (W, 900), (0, 900)], 80, 25, 1.0, 125, 0.6)
    # hint of wainscot
    ink.stroke([(0, 505), (930, 500)], 2.2, 78, False, 0.8, 1, 40)
    ink.stroke([(0, 520), (930, 516)], 1.2, 109, False, 0.8, 1, 40)
    # pupils, back to front: mostly blank-faced and interchangeable
    # far row
    for i, (cx, ty, sc, kind) in enumerate([(486, 512, 0.68, 1), (760, 504, 0.64, 0), (1020, 507, 0.66, 3), (1280, 514, 0.68, 2)]):
        draw_school_desk_and_student(ink, cx, ty, sc, kind, False, seed + 100 + i)
    # middle row (one faceless head turns slightly; Sarmat is at the window)
    for i, (cx, ty, sc, kind, sar) in enumerate([(418, 612, 0.86, 2, False), (730, 600, 0.84, 1, False),
                                                  (1008, 606, 0.86, 0, False), (1320, 610, 0.9, 3, True)]):
        draw_school_desk_and_student(ink, cx, ty, sc, kind, sar, seed + 200 + i)
    # near row
    for i, (cx, ty, sc, kind) in enumerate([(312, 725, 1.09, 1), (698, 720, 1.08, 3), (1010, 730, 1.1, 2)]):
        draw_school_desk_and_student(ink, cx, ty, sc, kind, False, seed + 300 + i)
    # an empty desk at the right foreground hints at absence/presence
    draw_school_desk_and_student(ink, 1432, 813, 1.18, 0, False, seed + 399)
    # The closest faceless pupils cut in from the bottom corners, out of focus.
    ink.ellipse(74, 900, 130, 150, 240, INK, 5.0, jitter=1.0)
    ink.frame = None
    ink.splatter(390, 760, 330, 35, 0.8, 3.3, 30)
    ink.splatter(760, 260, 210, 38, 0.8, 3.5, 42)
    ink.finish(OUT / "T_SchoolCutscene01_Classroom.png", seed=seed, paper_base=235, vignette=0.17, grain=3.3)


def sarmat_desk_scene(seed=22):
    ink = Ink(seed)
    rng = ink.rng
    # wall and floor
    ink.poly([(0, 0), (W, 0), (W, H), (0, H)], 211)
    ink.hatch([(0, 0), (W, 0), (W, 650), (0, 650)], 79, 17, 1.2, 175, 0.7)
    for k in range(16):
        ink.stroke([(0, 60 + k * 36), (1600, 52 + k * 36)], 0.9, 184, False, 0.7, 1, 50)
    ink.poly([(0, 690), (W, 680), (W, 900), (0, 900)], 145)
    ink.hatch([(0, 690), (W, 680), (W, 900), (0, 900)], 80, 19, 1.2, 118, 0.5)
    # dark sliding blackboard on the left, mostly out of focus
    ink.poly([(-60, 120), (545, 98), (562, 490), (-60, 520)], 37, INK, 5.0, 1.0)
    ink.stroke([(20, 150), (520, 130), (532, 460), (22, 480)], 2.1, 89, True, 0.8, 1, 30)
    for _ in range(6):
        yy = 190 + _ * 42
        ink.stroke([(90, yy), (330, yy - 15), (430, yy + 4)], 1.5, rng.choice([68, 100, 128]), False, 1.2, 1, 30)
    ink.splatter(360, 500, 190, 42, 1.0, 4.2, 33)
    # huge window on the right; bright sky outside and bare branches
    w = [(1045, 102), (1580, 80), (1580, 654), (1045, 634)]
    ink.poly([(1022, 78), (1598, 56), (1598, 680), (1022, 658)], 30, INK, 6.0, 0.9)
    opening = [(1064, 112), (1564, 94), (1564, 621), (1064, 606)]
    ink.poly(opening, 240, 15, 3.4, 0.7)
    ink.hatch(opening, 5, 21, 1.3, 190, 0.8)
    # branches outside
    for bx, by, ang, ln, wd in ((1420, 606, -1.55, 290, 18), (1260, 598, -1.7, 230, 14), (1500, 592, -1.6, 220, 12)):
        ink.stroke([(bx, by), (bx + rng.uniform(-5, 5), by - ln * 0.45), (bx + rng.uniform(-20, 20), by - ln)],
                   wd, 47, False, 1.0, 2, 22)
        for j in range(4):
            branch(ink, bx + rng.uniform(-15, 30), by - ln * (0.50 + j * 0.10), ang + rng.uniform(-0.8, 0.8),
                   ln * rng.uniform(0.23, 0.38), wd * 0.5, 2, rng, 47)
    ink.scribble(1350, 270, 170, 140, 67, 12, 1.8, 6.0, 2.2)
    ink.ellipse(1275, 560, 22, 18, 220, 38, 1.3, jitter=0.4)
    ink.stroke([(1275, 560), (1275, 540), (1283, 552)], 1.7, 38, False, 0.3, 1)
    for j in range(2):
        ink.stroke([(1330 + j * 46, 585), (1315 + j * 46, 520), (1325 + j * 46, 480)], 3.2, 58, False, 0.6, 1, 16)
    # window bars and sill
    ink.stroke([(1313, 100), (1313, 635)], 15.0, 28, False, 0.7, 1, 26)
    ink.stroke([(1046, 318), (1580, 316)], 15.0, 28, False, 0.7, 1, 26)
    ink.stroke([(1325, 106), (1325, 625)], 2.2, 180, False, 0.6, 1, 26)
    ink.stroke([(1050, 328), (1580, 326)], 2.2, 180, False, 0.6, 1, 26)
    # a curtain pulled to the right
    curtain = [(1500, 86), (1580, 80), (1580, 650), (1518, 620), (1545, 440), (1496, 300), (1522, 190)]
    ink.poly(curtain, 43, INK, 3.0, 0.9)
    ink.hatch(curtain, 78, 9, 1.3, 104, 0.4)
    for k in range(3):
        ink.stroke([(1526 + k * 18, 124), (1508 + k * 24, 300), (1528 + k * 15, 588)], 1.2, 140, False, 0.6, 1, 22)
    # sill
    ink.poly([(1020, 648), (1592, 676), (1600, 718), (1010, 694)], 82, INK, 3.0, 0.7)
    ink.hatch([(1020, 648), (1592, 676), (1600, 718), (1010, 694)], 20, 9, 1.1, 130, 0.5)
    # two classmates, faceless: one large in the left foreground, one further away behind Sarmat
    faceless_student(ink, 202, 512, 172, 1, coat=37, seed=seed + 11, shoulders=True)
    faceless_student(ink, 553, 330, 67, 0, coat=44, seed=seed + 12, shoulders=True)
    # their desks / shoulders melt into dark foreground shapes
    ink.poly([(0, 760), (376, 704), (472, 900), (0, 900)], 32, INK, 3.0, 0.8)
    ink.hatch([(0, 760), (376, 704), (472, 900), (0, 900)], 78, 13, 1.2, 80, 0.5)
    # Sarmat in profile-ish three-quarter, looking out at the window
    cx, cy, r = 800, 398, 121
    sarmat_bust(ink, cx, cy, r, look=0.95, wide=0.05, hood=True, seed=seed + 21)
    # arms resting on the edge of the desk (black sleeves with pale hands)
    ink.poly([(cx - r * 1.73, cy + r * 1.76), (cx - r * 0.75, cy + r * 1.42), (cx - r * 0.35, cy + r * 1.76),
              (cx - r * 1.38, cy + r * 2.15)], 22, INK, 3.2, 0.8)
    ink.poly([(cx + r * 0.95, cy + r * 1.54), (cx + r * 1.55, cy + r * 1.57), (cx + r * 1.76, cy + r * 1.95),
              (cx + r * 1.4, cy + r * 2.08)], 22, INK, 3.2, 0.8)
    ink.ellipse(cx - r * 0.51, cy + r * 1.72, r * 0.22, r * 0.115, 224, INK, 2.8, rot=8, jitter=0.5)
    ink.ellipse(cx + r * 1.05, cy + r * 1.69, r * 0.22, r * 0.115, 224, INK, 2.8, rot=-9, jitter=0.5)
    for k in range(3):
        ink.stroke([(cx - r * 0.70 + k * 8, cy + r * 1.74), (cx - r * 0.47 + k * 8, cy + r * 1.75)], 1.8, 48, False, 0.4, 1)
        ink.stroke([(cx + r * 0.87 + k * 8, cy + r * 1.70), (cx + r * 1.08 + k * 8, cy + r * 1.69)], 1.8, 48, False, 0.4, 1)
    # his school desk, big in front of him
    top = [(402, 620), (1103, 594), (1176, 706), (408, 755)]
    ink.poly(top, 103, INK, 5.0, 1.0)
    ink.hatch(top, 14, 13, 1.2, 140, 0.5)
    ink.stroke([(420, 630), (1093, 606)], 2.2, 192, False, 0.8, 1, 32)
    front = [(408, 755), (1176, 706), (1156, 897), (430, 900)]
    ink.poly(front, 62, INK, 5.0, 1.0)
    ink.hatch(front, 76, 16, 1.3, 102, 0.5)
    ink.stroke([(448, 800), (1150, 755)], 2.0, 24, False, 0.8, 1, 32)
    ink.stroke([(462, 842), (1132, 799)], 1.4, 91, False, 0.8, 1, 32)
    # a notebook and pencil on Sarmat's desk
    ink.poly([(1008, 640), (1094, 632), (1117, 686), (1026, 696)], 245, 24, 2.8, 0.8)
    ink.stroke([(1032, 655), (1092, 648)], 1.5, 95, False, 0.7, 1, 12)
    ink.stroke([(1038, 669), (1098, 662)], 1.3, 119, False, 0.7, 1, 12)
    ink.stroke([(1018, 682), (1088, 675)], 1.1, 122, False, 0.7, 1, 12)
    ink.stroke([(945, 713), (1010, 692)], 4.0, 22, False, 0.4, 1)
    ink.stroke([(1010, 692), (1021, 688)], 2.0, 216, False, 0.3, 1)
    # faint light rays falling across the notebook
    ink.stroke([(985, 615), (1136, 647)], 1.4, 232, False, 0.9, 1, 20)
    ink.stroke([(980, 622), (1120, 653)], 1.0, 227, False, 0.9, 1, 20)
    ink.splatter(1150, 790, 200, 45, 0.8, 3.3, 28)
    ink.splatter(555, 235, 150, 32, 0.8, 3.2, 34)
    ink.finish(OUT / "T_SchoolCutscene02_SarmatDesk.png", seed=seed, paper_base=236, vignette=0.18, grain=3.3)


def school_break_hallway_scene(seed=52):
    ink = Ink(seed)
    rng = ink.rng
    # corridor geometry, vanishing at the bright doorway
    vp = (812, 394)
    ink.poly([(0, 0), (W, 0), (W, H), (0, H)], 112)
    ceiling = [(0, 0), (1600, 0), (1260, 222), (390, 222)]
    floor = [(0, 900), (1600, 900), (1260, 575), (390, 575)]
    leftwall = [(0, 0), (390, 222), (390, 575), (0, 900)]
    rightwall = [(1600, 0), (1260, 222), (1260, 575), (1600, 900)]
    backwall = [(390, 222), (1260, 222), (1260, 575), (390, 575)]
    for p, col, ang in ((ceiling, 67, 10), (floor, 181, 71), (leftwall, 122, 82), (rightwall, 118, 98), (backwall, 168, 83)):
        ink.poly(p, col, INK, 3.2, 0.9)
        ink.hatch(p, ang, 14, 1.2, max(40, col - 36), 0.5)
    # floor boards receding to the vanishing point
    for x0 in range(-600, 2201, 180):
        ink.stroke([(vp[0] + (x0 - vp[0]) * 0.26, 590), (vp[0] + (x0 - vp[0]), 900)], 1.5, 103, False, 0.7, 1, 34)
    for k, yy in enumerate((620, 666, 724, 796, 880)):
        ink.stroke([(0, yy + 42), (800, yy), (1600, yy + 40)], 1.2, 111, False, 0.8, 1, 40)
    # ceiling beams
    for k in range(4):
        t = k / 4.0
        yy = 20 + t * 150
        ink.stroke([(350 - 350 * (1 - t), yy), (1250 + 350 * (1 - t), yy)], 2.0, 40, False, 0.7, 1, 30)
    # glowing exit door at the end of the corridor
    door = [(712, 581), (712, 323), (765, 276), (858, 250), (957, 278), (1011, 327), (1011, 583)]
    ink.poly(door, 247, INK, 5.0, 0.8)
    ink.arc(860, 340, 153, 112, 184, 356, 232, 3.0, 0.8, 1, 25)
    ink.stroke([(860, 345), (860, 583)], 2.4, 210, False, 0.7, 1, 24)
    ink.ellipse(894, 454, 8, 12, 241, INK, 1.8, jitter=0.3)
    # light streaming from the exit across the floor
    for k in range(5):
        xx = 745 + k * 61
        ink.stroke([(xx, 590), (xx - 160 - k * 45, 900)], 2.1, 235, False, 1.3, 1, 40)
    # lockers and doors along the left wall
    for k in range(4):
        t = k / 4.0
        x0 = 40 + k * 86
        x1 = x0 + 87
        y0 = 130 + k * 62
        y1 = 690 + k * 55
        lock = [(x0, y0 + 60), (x1, y0 + 100), (x1, y1 - 120), (x0, y1 - 70)]
        ink.poly(lock, 168 - k * 8, INK, 3.0, 0.7)
        ink.hatch(lock, 82, 12, 1.2, 125, 0.4)
        ink.stroke([(x1 - 12, (y0 + y1) * 0.5 - 30), (x1 - 12, (y0 + y1) * 0.5 + 60)], 2.4, 30, False, 0.4, 1)
        ink.stroke([(x0 + 17, y0 + 79), (x1 - 22, y0 + 115)], 1.3, 192, False, 0.6, 1, 16)
        ink.stroke([(x0 + 17, y1 - 115), (x1 - 22, y1 - 140)], 1.2, 72, False, 0.6, 1, 16)
    # right wall: tall windows with washed-out light, and one dark door
    for k in range(3):
        x0 = 1336 + k * 88
        x1 = x0 + 66
        y0 = 98 + k * 46
        y1 = 575 + k * 72
        ink.poly([(x0, y0 + 60), (x1, y0 + 98), (x1, y1 - 90), (x0, y1 - 40)], 31, INK, 3.0, 0.7)
        ink.poly([(x0 + 8, y0 + 85), (x1 - 10, y0 + 114), (x1 - 10, y1 - 112), (x0 + 8, y1 - 68)], 216, 19, 1.7, 0.5)
        ink.stroke([((x0 + x1) * 0.5, y0 + 100), ((x0 + x1) * 0.5, y1 - 100)], 2.2, 40, False, 0.6, 1)
    # noticeboard on the back wall
    ink.poly([(450, 280), (640, 280), (640, 414), (450, 414)], 150, INK, 2.8, 0.7)
    for k in range(6):
        ink.poly([(466 + (k % 3) * 56, 295 + (k // 3) * 54), (507 + (k % 3) * 56, 296 + (k // 3) * 54),
                  (508 + (k % 3) * 56, 335 + (k // 3) * 54), (465 + (k % 3) * 56, 336 + (k // 3) * 54)], 235, INK, 1.3, 0.5)
        ink.stroke([(468 + (k % 3) * 56, 309 + (k // 3) * 54), (499 + (k % 3) * 56, 309 + (k // 3) * 54)], 1.0, 80, False, 0.4, 1)
    # faceless pupils standing along the walls like forgotten coats
    for (cx, base, hh, hair, coat, seed_off) in [(315, 844, 318, 1, 42, 1), (1298, 832, 330, 0, 33, 2), (510, 676, 190, 2, 53, 3), (1095, 668, 194, 3, 38, 4)]:
        r = hh * 0.165
        cy = base - hh + r
        # coat silhouette
        ink.poly([(cx - r * 0.45, cy + r * 1.1), (cx - r * 1.55, cy + r * 1.75), (cx - r * 1.8, base - r * 0.9),
                  (cx + r * 1.8, base - r * 0.9), (cx + r * 1.55, cy + r * 1.75), (cx + r * 0.45, cy + r * 1.1)],
                 coat, INK, 2.6, 0.8)
        ink.hatch([(cx - r * 1.8, cy + r * 1.8), (cx + r * 1.8, cy + r * 1.8), (cx + r * 1.8, base), (cx - r * 1.8, base)],
                  76, 13, 1.3, max(30, coat + 30), 0.4)
        # legs
        for side in (-1, 1):
            ink.stroke([(cx + side * r * 0.72, base - hh * 0.22), (cx + side * r * 0.88, base - 5)], 10.0, 27, False, 0.8, 2, 24)
            ink.ellipse(cx + side * r * 0.91, base - 3, r * 0.63, r * 0.16, 24, INK, 1.8, jitter=0.4)
        faceless_student(ink, cx, cy, r, hair_style=hair, coat=coat, seed=seed + seed_off, shoulders=True)
    # Sarmat from behind, striding down the corridor towards the bright exit
    sarmat_walking_back(ink, 790, 886, 402, stride=1.25, seed=seed + 40)
    ink.splatter(250, 845, 280, 45, 0.9, 4.2, 28)
    ink.splatter(1384, 830, 180, 35, 0.8, 3.4, 29)
    ink.splatter(825, 245, 190, 28, 0.8, 3.2, 225)
    ink.finish(OUT / "T_SchoolCutscene07_Hallway.png", seed=seed, paper_base=235, vignette=0.18, grain=3.4)


if __name__ == "__main__":
    school_window_scene(True, 10)
    school_window_scene(False, 11)
    road_to_school_scene()
    school_yard_scene()
    school_bell_scene()
    blink_frame_scene()
    sarmat_eyes_scene()
    classroom_wide_scene()
    sarmat_desk_scene()
    school_break_hallway_scene()
