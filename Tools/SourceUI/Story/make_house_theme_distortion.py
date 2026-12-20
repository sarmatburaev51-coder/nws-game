#!/usr/bin/env python3
"""Build the 'music becoming corrupted' version of «Слишком тихо» for the knife scene.

The clean loop keeps playing underneath at a falling volume while this full-length
120 s variant is layered on top.  It is slowed (playback pitch is lowered live in
the game), wobbled, ring-modulated, bit-crushed and band-limited, so the score
gradually degrades during the ten-second gaze and snaps back to normal after it.
"""

from pathlib import Path

import numpy as np
import pyloudnorm as pyln
from scipy import signal
import soundfile as sf


ROOT = Path(__file__).resolve().parents[3]
OUT = ROOT / "Saved" / "story_work" / "house_theme"
SR = 48000
LOOP = 120.0


def main():
    master = OUT / "house_theme_master.npy"
    x = np.load(master).astype(np.float64)
    n = len(x)
    t = np.arange(n) / SR

    # 1) Tape-like wow and flutter: read the master through a wavering time base.
    dt = 0.016 * np.sin(2.0 * np.pi * 0.237 * t) + 0.0065 * np.sin(2.0 * np.pi * 1.61 * t)
    idx = (t + dt) % LOOP
    idx_s = idx * SR
    i0 = np.floor(idx_s).astype(np.int64) % n
    i1 = (i0 + 1) % n
    f = (idx_s - np.floor(idx_s))[:, None]
    y = x[i0] * (1.0 - f) + x[i1] * f

    # 2) Ring modulation + slow swell makes the harmony itself feel wrong.
    ring = 0.66 + 0.34 * np.sin(2.0 * np.pi * 37.0 * t + 0.4 * np.sin(2.0 * np.pi * 0.19 * t))
    y = y * ring[:, None]
    y[:, 1] *= 0.91 + 0.09 * np.sin(2.0 * np.pi * 0.33 * t + 1.2)

    # 3) Hard waveshaping adds odd harmonics.
    y = np.tanh(y * 2.7) / np.tanh(2.7)

    # 4) Crush: zero-order-hold sample reduction + 6-bit amplitude quantisation.
    hold = 6
    y = np.repeat(y[::hold], hold, axis=0)[:n]
    q = 2 ** 6 - 1
    y = np.round(y * q) / q

    # 5) Narrow, hollow tone with a little resonances; keep it dark rather than harsh.
    sos_lp = signal.butter(2, 4100.0, btype="lowpass", fs=SR, output="sos")
    sos_hp = signal.butter(2, 90.0, btype="highpass", fs=SR, output="sos")
    for ch in range(2):
        y[:, ch] = signal.sosfilt(sos_hp, y[:, ch])
        y[:, ch] = signal.sosfilt(sos_lp, y[:, ch])

    # 6) A short echoing after-image, crossed between channels, for a haunted room.
    delay = int(0.173 * SR)
    echo = np.zeros_like(y)
    echo[delay:, 0] = y[:-delay, 1] * 0.24
    echo[delay:, 1] = y[:-delay, 0] * 0.24
    echo = signal.sosfilt(sos_lp, echo, axis=0)
    y = y + echo
    # small periodic drop-outs (stuttering signal) - every 2.6 s
    stutter = np.ones(n)
    period = int(2.6 * SR)
    for start in range(int(1.3 * SR), n, period):
        length = int(0.055 * SR)
        stutter[start:start + length] = 0.0
    y *= stutter[:, None]

    # Master to a similar loudness as the clean theme, leaving room for the game fader.
    meter = pyln.Meter(SR)
    y *= 10.0 ** ((-16.5 - meter.integrated_loudness(y)) / 20.0)
    peak = np.max(np.abs(y))
    if peak > 0.92:
        y *= 0.92 / peak
    wav_path = OUT / "SW_StoryHouseThemeDistort.wav"
    sf.write(wav_path, y.astype(np.float32), SR, subtype="PCM_16")
    print("WROTE", wav_path, "seconds", len(y) / SR, "LUFS", meter.integrated_loudness(y), "peak", np.max(np.abs(y)))


if __name__ == "__main__":
    main()
