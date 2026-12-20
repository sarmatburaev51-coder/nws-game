from pathlib import Path
import os

import numpy as np
from PIL import Image, ImageDraw, ImageFont


ROOT = Path(r"C:\Users\BushidoPC\Documents\deepseek-harness\default-workspace\NWS")
OUT = ROOT / "Saved" / "story_work" / "house_theme"
SIGNAL = np.load(OUT / "house_theme_master.npy").astype(np.float64)
W, H = 1800, 720
BG, PAPER, RED, DIM = (15, 16, 20), (232, 226, 210), (196, 44, 40), (135, 130, 120)
FONT_DIR = Path(os.environ.get("WINDIR", r"C:\Windows")) / "Fonts"


def font(name, size):
    return ImageFont.truetype(str(FONT_DIR / name), size)


im = Image.new("RGB", (W, H), BG)
d = ImageDraw.Draw(im)
d.text((70, 42), "СЛИШКОМ ТИХО", font=font("segoeuib.ttf", 64), fill=PAPER)
d.text((72, 118), "NWS · ЭТИ СНЫ · тема прогулки по дому · оригинальный саундтрек · 2:00 · бесшовный луп", font=font("segoeui.ttf", 23), fill=DIM)

lx, rx = 70, 1730
ty, by = 185, 470
mid = (ty + by) // 2
h = (by - ty) // 2
bands = 9
bw = (rx - lx) / bands
for i in range(bands):
    col = (38, 21, 21) if i % 2 == 0 else (25, 22, 24)
    d.rectangle([lx + i * bw, ty, lx + (i + 1) * bw, by], fill=col)

mono = SIGNAL.mean(axis=1)
n = len(mono)
buckets = rx - lx
for i in range(buckets):
    a = int(i * n / buckets)
    b = int((i + 1) * n / buckets)
    seg = mono[a:b]
    pk = float(np.max(np.abs(seg)))
    rms = float(np.sqrt(np.mean(seg ** 2)))
    if pk < 1e-6:
        continue
    hh = int(pk * (h - 3))
    hr = int(rms * (h - 3) * 1.6)
    d.line([(lx + i, mid - hh), (lx + i, mid + hh)], fill=(124, 122, 135))
    d.line([(lx + i, mid - hr), (lx + i, mid + hr)], fill=(225, 207, 178))
d.line([(lx, mid), (rx, mid)], fill=RED, width=2)
d.text((70, 154), "0:00", font=font("segoeui.ttf", 20), fill=DIM)
d.text((1648, 154), "2:00", font=font("segoeui.ttf", 20), fill=DIM)

labels = [
    ("A", "одинокое пианино"), ("B", "тёплый мажор"), ("A", "пульс и струны"),
    ("B", "стеклянные ноты"), ("A", "струны и звон"), ("B", "часы тикают"),
    ("A", "напряжение растёт"), ("B", "пик"), ("A", "затихание → луп"),
]
for i, (tag, name) in enumerate(labels):
    d.text((lx + i * bw + 10, by + 22), "%02d  %s" % (i + 1, tag), font=font("segoeuib.ttf", 22), fill=RED)
    d.text((lx + i * bw + 10, by + 54), name, font=font("segoeui.ttf", 18), fill=PAPER)
    if i > 0:
        d.line([(lx + i * bw, ty), (lx + i * bw, by)], fill=(95, 55, 53), width=1)

d.text((70, 600), "D minor · 72 BPM · 4/4 · 36 тактов · 120.000 с · −16 LUFS · пик −3 dBFS", font=font("segoeui.ttf", 22), fill=DIM)
d.text((70, 640), "Структура: тема A — торжественная, минорная · тема B — светлее (F/C), но с септимами и незакрытым sus4", font=font("segoeui.ttf", 20), fill=PAPER)
d.text((70, 676), "Тёплые аналоговые пэды, мягкое пианино, струнные, стеклянные арпеджио, сдержанный пульс и тихие часы. Без скримеров и резких ударов.", font=font("segoeui.ttf", 19), fill=DIM)

im.save(OUT / "NWS_HouseWalk_TooQuiet_overview.png")
print("WROTE", OUT / "NWS_HouseWalk_TooQuiet_overview.png")
