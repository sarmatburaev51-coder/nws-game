# -*- coding: utf-8 -*-
import math, os
import numpy as np
from PIL import Image, ImageDraw, ImageFilter

out = r"C:\Users\BushidoPC\Documents\deepseek-harness\default-workspace\NWS\Saved\emote_work\emote_wheel.png"
SS = 2
S = 680 * SS
C = S / 2.0
rng = np.random.default_rng(44)

# Disc background with soft red inner glow and subtle grain.
yy, xx = np.mgrid[0:S, 0:S].astype(np.float32)
dx = xx - C
dy = yy - C
r = np.sqrt(dx * dx + dy * dy)
R_OUTER = 304.0 * SS
R_HUB = 105.0 * SS
inside = np.clip((R_OUTER - r) / (1.5 * SS), 0.0, 1.0)
# radial shading: darker edge, slightly warmer near the top.
shade = 1.0 - 0.45 * (r / R_OUTER) ** 2
color = np.zeros((S, S, 3), dtype=np.float32)
color[..., 0] = 0.032 * shade
color[..., 1] = 0.014 * shade
color[..., 2] = 0.016 * shade
# faint red halo inside the wheel's middle
halo = np.exp(-((r - 205.0 * SS) / (125.0 * SS)) ** 2)
color[..., 0] += halo * 0.075
color[..., 1] += halo * 0.006
color[..., 2] += halo * 0.008
# noise/grain
color += rng.normal(0.0, 0.006, (S, S, 1)).astype(np.float32)
alpha = (inside * 232.0).astype(np.uint8)
disc = np.zeros((S, S, 4), dtype=np.uint8)
disc[..., :3] = np.clip(color * 255.0, 0, 255).astype(np.uint8)
disc[..., 3] = alpha
wheel = Image.fromarray(disc, mode='RGBA')

# Soft outer glow layer.
glow = Image.new('RGBA', (S, S), (0, 0, 0, 0))
gd = ImageDraw.Draw(glow)
for rr, aa in [(326 * SS, 18), (316 * SS, 30), (308 * SS, 38)]:
    gd.ellipse([C - rr, C - rr, C + rr, C + rr], fill=(150, 10, 8, aa))
glow = glow.filter(ImageFilter.GaussianBlur(18 * SS))
wheel = Image.alpha_composite(glow, wheel)

# Rings, sector dividers and hub.
d = ImageDraw.Draw(wheel)
for rr, width, color_rgba in [
    (300 * SS, 4 * SS, (176, 24, 20, 230)),
    (291 * SS, 1.5 * SS, (92, 13, 12, 170)),
    (108 * SS, 3 * SS, (162, 22, 18, 210)),
    (247 * SS, 1 * SS, (78, 10, 10, 95)),
]:
    w = max(1, int(round(width)))
    d.ellipse([C - rr, C - rr, C + rr, C + rr], outline=color_rgba, width=w)
# separator lines, aligned to the 8 emote slots
for i in range(8):
    ang = math.radians(-90.0 + i * 45.0)
    r0 = 116 * SS
    r1 = 288 * SS
    x0 = C + math.cos(ang) * r0
    y0 = C + math.sin(ang) * r0
    x1 = C + math.cos(ang) * r1
    y1 = C + math.sin(ang) * r1
    d.line([(x0, y0), (x1, y1)], fill=(108, 15, 14, 120), width=2 * SS)
# center hub disc (darker) and inner rim.
d.ellipse([C - R_HUB, C - R_HUB, C + R_HUB, C + R_HUB], fill=(6, 3, 5, 246))
d.ellipse([C - R_HUB, C - R_HUB, C + R_HUB, C + R_HUB], outline=(172, 24, 20, 230), width=3 * SS)
d.ellipse([C - 94 * SS, C - 94 * SS, C + 94 * SS, C + 94 * SS], outline=(72, 10, 10, 120), width=1 * SS)
# tiny ticks near the outer ring
for i in range(32):
    ang = math.radians(i * 11.25)
    r0 = 296 * SS
    r1 = 303 * SS
    d.line([(C + math.cos(ang) * r0, C + math.sin(ang) * r0), (C + math.cos(ang) * r1, C + math.sin(ang) * r1)], fill=(116, 16, 14, 100), width=1 * SS)
wheel = wheel.resize((680, 680), Image.Resampling.LANCZOS)
wheel.save(out, optimize=True)
print('EMOTE_WHEEL_OK', os.path.getsize(out))
