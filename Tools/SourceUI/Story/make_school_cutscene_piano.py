#!/usr/bin/env python3
"""«Тишина за партой» — 56 s solo-piano cue for the black-and-white school cutscene.

Slow 60 BPM, D minor, sparse felt-piano melody over a soft left hand.  At 50.0 s
the old school bell rings over the last bars, and the cutscene ends at 56.0 s.
The piece is original and built from the same piano/reverb synthesis as the
house-walk theme, so the two cues belong to the same musical world.
"""

from pathlib import Path
import sys

import numpy as np
import pyloudnorm as pyln
from scipy import signal
import soundfile as sf

sys.path.insert(0, str(Path(__file__).resolve().parent))
import make_house_theme as H  # noqa: E402


ROOT = H.ROOT
OUT = ROOT / "Saved" / "story_work" / "house_theme"
SR = H.SR
DURATION = 56.0
BPM = 60.0
BEAT = 60.0 / BPM
BAR = 4.0 * BEAT
TOTAL_SECONDS = DURATION + 9.0
N = int(round(TOTAL_SECONDS * SR))
rng = np.random.default_rng(20261221)


def add(buf, sig, t, pan=0.0, gain=1.0):
    i = int(round(t * SR))
    if i < 0 or i >= N:
        return
    n = min(len(sig), N - i)
    a = (pan + 1.0) * 0.25 * np.pi
    buf[i:i + n, 0] += sig[:n] * gain * np.cos(a)
    buf[i:i + n, 1] += sig[:n] * gain * np.sin(a)


def make_bell(duration_s=5.9):
    n = int(duration_s * SR)
    t = np.arange(n) / SR
    bell = np.zeros(n)
    # small brass hand-bell spectrum
    partials = [(1130.0, 0.5, 0.24), (1580.0, 0.55, 0.30), (2380.0, 0.34, 0.19),
                (3310.0, 0.25, 0.13), (4490.0, 0.17, 0.085), (5960.0, 0.09, 0.055)]
    resp_len = int(0.42 * SR)
    rt = np.arange(resp_len) / SR
    base = np.zeros(resp_len)
    for k, (freq, amp, tau) in enumerate(partials):
        base += amp * np.sin(2.0 * np.pi * freq * rt + 0.3 * k) * np.exp(-rt / tau)
    base *= 1.0 - np.exp(-rt / 0.0015)
    # repeated strikes of the clapper: roughly 16 strikes per second
    times = np.arange(0.0, 5.0, 0.137)
    for j, st in enumerate(times):
        i = int(st * SR) + int(rng.integers(-70, 70))
        if i < 0 or i >= n:
            continue
        a = (0.82 + 0.18 * rng.random()) * (1.0 if j % 2 == 0 else 0.86)
        nn = min(resp_len, n - i)
        bell[i:i + nn] += base[:nn] * a
    bell /= max(1e-9, np.max(np.abs(bell)))
    # a few high metallic overtones shiver with the hammering
    bell = signal.sosfilt(signal.butter(2, 7200.0, btype="lowpass", fs=SR, output="sos"), bell)
    bell *= np.clip((duration_s - t) / 0.7, 0.0, 1.0) ** 1.2
    return bell * 0.26


def main():
    # Melody: (beat in bar, MIDI, length in beats, velocity)
    melody = [
        [(0.0, 69, 2.0, 0.44), (2.0, 74, 1.1, 0.38), (3.1, 72, 0.9, 0.36)],
        [(0.0, 70, 2.0, 0.40), (2.0, 69, 0.8, 0.35), (2.8, 65, 1.2, 0.36)],
        [(0.0, 67, 1.8, 0.40), (1.8, 70, 0.8, 0.36), (2.6, 74, 1.3, 0.40)],
        [(0.0, 69, 1.9, 0.38), (1.9, 67, 0.8, 0.34), (2.7, 64, 1.3, 0.34)],
        [(0.0, 74, 1.6, 0.43), (1.6, 72, 0.7, 0.36), (2.3, 69, 1.6, 0.38)],
        [(0.0, 72, 1.8, 0.40), (1.8, 76, 0.7, 0.35), (2.5, 72, 1.5, 0.38)],
        [(0.0, 70, 1.9, 0.39), (1.9, 67, 0.8, 0.35), (2.7, 62, 1.3, 0.33)],
        [(0.0, 69, 2.5, 0.38), (2.5, 67, 1.2, 0.32)],
        [(0.0, 74, 1.6, 0.41), (1.6, 77, 0.8, 0.36), (2.4, 74, 1.6, 0.37)],
        [(0.0, 70, 1.7, 0.38), (1.7, 69, 0.8, 0.34), (2.5, 67, 1.5, 0.35)],
        [(0.0, 65, 1.6, 0.36), (1.6, 69, 0.8, 0.34), (2.4, 74, 1.5, 0.38)],
        [(0.0, 76, 1.8, 0.40), (1.8, 74, 0.8, 0.35), (2.6, 69, 1.4, 0.35)],
        [(0.0, 74, 1.3, 0.39), (1.3, 72, 1.0, 0.36), (2.3, 69, 1.8, 0.34)],
        [(0.0, 69, 2.2, 0.36), (2.4, 64, 1.5, 0.28)],
    ]
    left = [
        [(0.0, 50, 3.0, 0.24), (1.5, 57, 1.3, 0.18), (2.75, 65, 1.0, 0.16)],
        [(0.0, 46, 3.2, 0.24), (1.5, 53, 1.3, 0.18), (2.5, 62, 1.3, 0.16)],
        [(0.0, 43, 3.2, 0.25), (1.25, 50, 1.3, 0.18), (2.25, 58, 1.2, 0.16), (3.25, 65, 0.8, 0.12)],
        [(0.0, 45, 3.2, 0.24), (1.25, 52, 1.3, 0.18), (2.25, 55, 1.2, 0.16), (3.25, 62, 0.8, 0.12)],
        [(0.0, 50, 3.0, 0.24), (1.5, 57, 1.3, 0.18), (2.5, 65, 1.3, 0.16)],
        [(0.0, 41, 3.2, 0.24), (1.5, 48, 1.3, 0.18), (2.5, 57, 1.3, 0.16), (3.25, 64, 0.8, 0.12)],
        [(0.0, 40, 3.1, 0.25), (1.25, 46, 1.3, 0.18), (2.25, 55, 1.2, 0.16), (3.25, 62, 0.8, 0.12)],
        [(0.0, 45, 3.1, 0.25), (1.25, 52, 1.3, 0.18), (2.25, 55, 1.2, 0.16), (3.25, 62, 0.8, 0.12)],
        [(0.0, 46, 3.0, 0.25), (1.5, 53, 1.3, 0.18), (2.5, 62, 1.3, 0.16), (3.25, 65, 0.8, 0.12)],
        [(0.0, 43, 3.1, 0.25), (1.25, 50, 1.3, 0.18), (2.25, 58, 1.2, 0.16), (3.25, 62, 0.8, 0.12)],
        [(0.0, 41, 3.1, 0.24), (1.25, 50, 1.3, 0.18), (2.25, 57, 1.2, 0.16), (3.25, 65, 0.8, 0.12)],
        [(0.0, 45, 3.1, 0.25), (1.25, 52, 1.3, 0.18), (2.25, 55, 1.2, 0.16), (3.25, 62, 0.8, 0.12)],
        [(0.0, 50, 3.0, 0.24), (1.5, 57, 1.3, 0.18), (2.5, 64, 1.2, 0.15)],
        [(0.0, 45, 3.1, 0.23), (1.5, 52, 1.3, 0.16), (2.5, 55, 1.2, 0.14)],
    ]
    bus = np.zeros((N, 2), dtype=np.float64)
    for bar in range(14):
        # The last two bars are quieter and let the bell take over.
        phrase_scale = 1.0 if bar < 12 else 0.92
        for beat, midi, length, vel in melody[bar]:
            t = bar * BAR + beat * BEAT + rng.normal(0.0, 0.013)
            sig = H.piano_note(midi, length * BEAT, vel * phrase_scale, bright=0.94, partial_limit=13, ring_extra=2.8)
            add(bus, sig, t, 0.07)
            # a distant octave shimmer on the later, darker phrase
            if 8 <= bar <= 12 and beat == melody[bar][0][0]:
                hi = H.piano_note(midi + 12, length * BEAT, vel * 0.28, bright=0.85, partial_limit=9, ring_extra=2.5)
                add(bus, hi, t + 0.018, -0.22)
        for beat, midi, length, vel in left[bar]:
            t = bar * BAR + beat * BEAT + rng.normal(0.0, 0.016)
            sig = H.piano_note(midi, length * BEAT, vel * phrase_scale, bright=0.8, partial_limit=10, ring_extra=2.0)
            add(bus, sig, t, -0.26)
    # A single very high, almost inaudible pedal note around the watcher moment.
    for t, midi, vel in ((24.0, 88, 0.09), (40.0, 88, 0.07)):
        add(bus, H.piano_note(midi, 4.0, vel, bright=0.8, partial_limit=8, ring_extra=2.6), t, 0.30)

    # Bell at 50.0 s, after which the cutscene ends at 56.0 s.
    bell = make_bell(duration_s=5.9)
    add(bus, bell, 50.0, 0.05, 1.0)

    # Hall reverb, more spacious than the house theme.
    ir = H.make_hall_ir(seconds=4.4, decay=1.8, pre_delay=0.028)
    wet = np.zeros_like(bus)
    for ch in range(2):
        wet[:, ch] = signal.fftconvolve(bus[:, ch], ir[:, ch], mode="full")[:N]
    mix = bus + wet * 0.52
    # Trim to exactly 56.000 s, with a tiny end de-click.
    mix = mix[:int(DURATION * SR)]
    mix[-int(0.03 * SR):] *= np.linspace(1.0, 0.0, int(0.03 * SR))[:, None]
    mix = signal.sosfilt(signal.butter(2, 26.0, btype="highpass", fs=SR, output="sos"), mix, axis=0)
    meter = pyln.Meter(SR)
    lufs = meter.integrated_loudness(mix)
    mix *= 10.0 ** ((-17.0 - lufs) / 20.0)
    peak = np.max(np.abs(mix))
    if peak > 0.93:
        mix *= 0.93 / peak
    wav = OUT / "SW_StorySchoolPiano.wav"
    sf.write(wav, mix.astype(np.float32), SR, subtype="PCM_16")
    print("WROTE", wav, "duration", len(mix) / SR, "LUFS", meter.integrated_loudness(mix), "peak", np.max(np.abs(mix)))
    # small diagnostic energy map
    for a in range(0, 56, 4):
        seg = mix[a * SR:(a + 4) * SR]
        if len(seg):
            print("  %2d-%2ds rms %.1f dB peak %.2f" % (a, a + 4, 20 * np.log10(np.sqrt(np.mean(seg ** 2)) + 1e-12), np.max(np.abs(seg))))


if __name__ == "__main__":
    main()
