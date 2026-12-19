# -*- coding: utf-8 -*-
import os, math, random
import numpy as np
from PIL import Image, ImageFilter, ImageEnhance, ImageDraw

work = r"C:\Users\BushidoPC\Documents\deepseek-harness\default-workspace\NWS\Saved\sarmat_work"
W, H = 1920, 1080
rng = np.random.default_rng(2612)
yy, xx = np.mgrid[0:H, 0:W].astype(np.float32)

def radial(cx, cy, rx, ry, power):
    d = np.sqrt(((xx - cx) / rx) ** 2 + ((yy - cy) / ry) ** 2)
    return np.clip(1.0 - d, 0.0, 1.0) ** power

# Base and layered lighting.
img = np.zeros((H, W, 3), dtype=np.float32)
img[:, :] = (0.007, 0.008, 0.012)

glow_red = radial(1450, 560, 1080, 840, 2.1)
glow_red2 = radial(1700, 250, 620, 520, 2.5)
glow_cold = radial(220, 1040, 1040, 760, 2.4)
glow_top = radial(250, 40, 950, 420, 2.4)

img += glow_red[..., None] * np.array([0.24, 0.015, 0.020], dtype=np.float32)
img += glow_red2[..., None] * np.array([0.075, 0.008, 0.010], dtype=np.float32)
img += glow_cold[..., None] * np.array([0.006, 0.021, 0.033], dtype=np.float32)
img += glow_top[..., None] * np.array([0.028, 0.004, 0.004], dtype=np.float32)

# A soft diagonal red wedge running across the right side.
diag = (xx * 0.58 - yy * 0.81) / 360.0
wedge = np.exp(-(diag + 1.25) ** 2 * 0.5) * 0.018
img += wedge[..., None] * np.array([1.0, 0.05, 0.04], dtype=np.float32)

# Dark cross emblem, barely visible on the right side.
cross_mask = np.zeros((H, W), dtype=np.float32)
cx, cy = 1390, 390
cross_mask[(np.abs(xx - cx) < 58) & (np.abs(yy - cy) < 220)] = 1.0
cross_mask[(np.abs(xx - cx) < 220) & (np.abs(yy - cy) < 58)] = 1.0
cross_img = Image.fromarray((cross_mask * 255).astype(np.uint8)).filter(ImageFilter.GaussianBlur(26))
cross_alpha = np.asarray(cross_img, dtype=np.float32) / 255.0
img += cross_alpha[..., None] * np.array([0.055, 0.004, 0.005], dtype=np.float32)

# Vignette.
dx = (xx - W * 0.5) / (W * 0.62)
dy = (yy - H * 0.5) / (H * 0.72)
vig = np.clip(1.0 - (dx * dx + dy * dy) ** 1.15, 0.0, 1.0)
vig = 0.30 + 0.70 * vig
img *= vig[..., None]

# Film grain and low-frequency mist.
noise = rng.normal(0.0, 0.006, (H, W, 1)).astype(np.float32)
low = rng.normal(0.0, 1.0, (H // 8, W // 8)).astype(np.float32)
low_img = Image.fromarray(((low - low.min()) / (low.max() - low.min()) * 255).astype(np.uint8)).resize((W, H), Image.Resampling.BICUBIC).filter(ImageFilter.GaussianBlur(18))
low_arr = (np.asarray(low_img, dtype=np.float32) / 255.0 - 0.5)
img += noise + low_arr[..., None] * 0.012
img = np.clip(img, 0.0, 1.0)
backdrop = Image.fromarray((img * 255.0 + 0.5).astype(np.uint8), mode='RGB')
backdrop.save(os.path.join(work, 'backdrop_clean.png'), optimize=True)

def load_rgba(path):
    return Image.open(path).convert('RGBA')

def trim_alpha(im, threshold=8):
    a = np.asarray(im.getchannel('A'))
    ys, xs = np.where(a > threshold)
    if len(xs) == 0:
        return im
    return im.crop((xs.min(), ys.min(), xs.max() + 1, ys.max() + 1))

# Main menu backdrop with Sarmat on the right.
main = backdrop.convert('RGBA')
hero = trim_alpha(load_rgba(os.path.join(work, 'sarmat_hero.png')))
# darken the figure slightly so it sits in the scene
hero_rgb = ImageEnhance.Brightness(hero.convert('RGB')).enhance(0.86)
hero_rgb = ImageEnhance.Contrast(hero_rgb).enhance(1.06)
hero = Image.merge('RGBA', (*hero_rgb.split(), hero.getchannel('A')))

target_h = 1020
scale = target_h / hero.height
hero = hero.resize((int(hero.width * scale), target_h), Image.Resampling.LANCZOS)
hero_x = W - hero.width - 170
hero_y = H - target_h - 12
# Add a subtle darkening gradient at the bottom of the figure.
grad = Image.new('L', (1, hero.height), 0)
for yy_ in range(hero.height):
    t = yy_ / max(1, hero.height - 1)
    v = 255 if t < 0.84 else int(255 * (1.0 - (t - 0.84) / 0.16) * 0.92)
    grad.putpixel((0, yy_), max(0, min(255, v)))
mask = hero.getchannel('A')
grad_full = grad.resize(hero.size)
mask = Image.composite(mask, Image.new('L', hero.size, 0), grad_full)
hero.putalpha(mask)
main.alpha_composite(hero, (hero_x, hero_y))
main.convert('RGB').save(os.path.join(work, 'backdrop_main.png'), optimize=True)

# Killer selection card layout: 960x600, left side dark for text, portrait on the right.
CW, CH = 960, 600
cyy, cxx = np.mgrid[0:CH, 0:CW].astype(np.float32)
card = np.zeros((CH, CW, 3), dtype=np.float32)
card[:, :] = (0.012, 0.003, 0.004)
r = np.sqrt(((cxx - 735) / 470) ** 2 + ((cyy - 310) / 370) ** 2)
g = np.clip(1.0 - r, 0.0, 1.0) ** 1.7
card += g[..., None] * np.array([0.26, 0.012, 0.016], dtype=np.float32)
# fine vertical streaks and grain
noise2 = rng.normal(0.0, 0.006, (CH, CW, 1)).astype(np.float32)
card += noise2
card = np.clip(card, 0.0, 1.0)
card_img = Image.fromarray((card * 255.0 + 0.5).astype(np.uint8), mode='RGB').convert('RGBA')

portrait = trim_alpha(load_rgba(os.path.join(work, 'sarmat_portrait.png')))
# scale portrait for the card, keep head and torso
p_h = 700
p_scale = p_h / portrait.height
portrait = portrait.resize((int(portrait.width * p_scale), p_h), Image.Resampling.LANCZOS)
prgb = ImageEnhance.Brightness(portrait.convert('RGB')).enhance(0.95)
portrait = Image.merge('RGBA', (*prgb.split(), portrait.getchannel('A')))
px = CW - portrait.width + 40
py = 18
card_img.alpha_composite(portrait, (px, py))

# Smooth dark gradient on the left so UI text stays readable.
left_grad = np.zeros((CH, CW, 4), dtype=np.float32)
for xx_ in range(CW):
    a = 0.94 if xx_ < 360 else max(0.0, 0.94 * (1.0 - (xx_ - 360) / 280.0))
    left_grad[:, xx_, 0:3] = (0.008, 0.002, 0.003)
    left_grad[:, xx_, 3] = a
left_layer = Image.fromarray((left_grad * 255.0 + 0.5).astype(np.uint8), mode='RGBA')
card_img = Image.alpha_composite(card_img, left_layer)
# vignette on card
v = np.clip(1.0 - (((cxx - CW/2) / (CW*0.62))**2 + ((cyy - CH/2) / (CH*0.75))**2) ** 1.1, 0.0, 1.0)
v = 0.45 + 0.55 * v
ca = np.asarray(card_img.convert('RGB'), dtype=np.float32) / 255.0
ca *= v[..., None]
card_final = Image.fromarray((ca * 255.0 + 0.5).astype(np.uint8), mode='RGB')
card_final.save(os.path.join(work, 'killer_card.png'), optimize=True)

print('UI_BACKDROPS_OK')
