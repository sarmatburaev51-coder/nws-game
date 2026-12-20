#!/usr/bin/env python3
"""«СЛИШКОМ ТИХО» — original 2:00 house-walk soundtrack for NWS.

An in-house dark-ambient piece for the moment Sarmat walks through his home.
Mood reference: the quiet, tense, piano-led part of Slender: The Arrival's
prologue score — but no horror hits, no sudden loudness, no borrowed melody.

Structure: 72 BPM, 4/4, D minor, 36 bars = 2:00.0. There are two alternating
4-bar piano themes: A (solemn, minor) and B (warmer, F/C major colours that
turn mysterious through sevenths and an unresolved sus4). Layers are added
phrase by phrase and fall away for a loopable ending.

Run with the bundled runtime Python (numpy/scipy/soundfile/pyloudnorm).
The reverb tail beyond 2:00 is folded back onto the start, so the WAV loops
without a click and is exactly 120.000 seconds long.
"""

from pathlib import Path
import subprocess
import sys

import imageio_ffmpeg
import numpy as np
import pyloudnorm as pyln
from scipy import signal
import soundfile as sf


ROOT = Path(__file__).resolve().parents[3]
OUT = ROOT / "Saved" / "story_work" / "house_theme"
OUT.mkdir(parents=True, exist_ok=True)

SR = 48000
BPM = 72.0
BEAT = 60.0 / BPM
BAR = 4.0 * BEAT
BARS = 36
LOOP_SECONDS = BARS * BAR  # 120.0
TAIL_SECONDS = 10.0
TOTAL_SECONDS = LOOP_SECONDS + TAIL_SECONDS
N = int(round(TOTAL_SECONDS * SR))
NL = int(round(LOOP_SECONDS * SR))

rng = np.random.default_rng(20261220)


def hz(midi):
    return 440.0 * 2.0 ** ((midi - 69) / 12.0)


def pan_gains(pan):
    a = (pan + 1.0) * 0.25 * np.pi
    return float(np.cos(a)), float(np.sin(a))


def add_mono(bus, sig, start_s, gain=1.0, pan=0.0):
    i0 = int(round(start_s * SR))
    if i0 >= N or i0 + len(sig) <= 0:
        return
    if i0 < 0:
        sig = sig[-i0:]
        i0 = 0
    n = min(len(sig), N - i0)
    gl, gr = pan_gains(pan)
    bus[i0:i0 + n, 0] += sig[:n] * (gain * gl)
    bus[i0:i0 + n, 1] += sig[:n] * (gain * gr)


def add_stereo(bus, sig_l, sig_r, start_s, gain=1.0):
    i0 = int(round(start_s * SR))
    if i0 >= N:
        return
    n = min(len(sig_l), len(sig_r), N - i0)
    if i0 < 0:
        sig_l = sig_l[-i0:]
        sig_r = sig_r[-i0:]
        n = min(len(sig_l), len(sig_r), N)
        i0 = 0
    bus[i0:i0 + n, 0] += sig_l[:n] * gain
    bus[i0:i0 + n, 1] += sig_r[:n] * gain


def edge_fade(sig, fade_in=0.004, fade_out=0.03):
    n = len(sig)
    a = min(int(fade_in * SR), n // 2)
    b = min(int(fade_out * SR), n // 2)
    if a > 0:
        sig[:a] *= np.linspace(0.0, 1.0, a) ** 2
    if b > 0:
        sig[-b:] *= np.linspace(1.0, 0.0, b) ** 2
    return sig


# --------------------------------------------------------------------------
# Instruments
# --------------------------------------------------------------------------

def piano_note(midi, duration_s, velocity, bright=1.0, partial_limit=13, ring_extra=2.4):
    """Soft felt-piano-like additive note with two slightly detuned strings."""
    f = hz(midi)
    ring = min(7.5, max(2.2, duration_s + ring_extra))
    n = int(ring * SR)
    t = np.arange(n) / SR
    sig = np.zeros(n)
    inharm = 0.00028
    tau0 = float(np.clip(3.9 * (261.63 / f) ** 0.36, 1.25, 5.4))
    n_partials = int(np.clip(6400.0 / f, 4, partial_limit))
    for k in range(1, n_partials + 1):
        fk = f * k * np.sqrt(1.0 + inharm * k * k)
        if fk > 10500.0:
            break
        amp = (1.0 / (k ** 1.62)) * np.exp(-fk / (3600.0 * bright))
        env = np.exp(-t / (tau0 / (1.0 + 0.42 * (k - 1)))) * (1.0 - np.exp(-t / 0.007))
        # two strings, a fraction of a cent apart
        dc = rng.uniform(0.5, 1.9)
        p1 = rng.uniform(0.0, 2.0 * np.pi)
        p2 = rng.uniform(0.0, 2.0 * np.pi)
        sig += amp * env * (0.62 * np.sin(2.0 * np.pi * fk * 2 ** (dc / 1200.0) * t + p1)
                            + 0.38 * np.sin(2.0 * np.pi * fk * 2 ** (-dc / 1200.0) * t + p2))
    # soft hammer / key noise
    hn = int(min(n, 0.06 * SR))
    noise = rng.standard_normal(hn)
    sos = signal.butter(2, [500.0, 3200.0], btype="bandpass", fs=SR, output="sos")
    noise = signal.sosfilt(sos, noise) * np.exp(-np.arange(hn) / (0.010 * SR)) * (1.0 - np.exp(-np.arange(hn) / (0.001 * SR)))
    sig[:hn] += noise * 0.055
    sos = signal.butter(2, 3900.0 * min(1.15, bright), btype="lowpass", fs=SR, output="sos")
    sig = signal.sosfilt(sos, sig)
    sig *= velocity * 0.205
    edge_fade(sig, 0.002, 0.08)
    return sig


def celesta_note(midi, velocity, decay=1.0, bright=1.0):
    """Felt music-box / celesta pluck for arpeggios and upper doubles."""
    f = hz(midi)
    n = int(min(3.2, 0.35 + decay * 2.1) * SR)
    t = np.arange(n) / SR
    sig = np.zeros(n)
    for ratio, amp, tf in ((1.0, 1.0, 1.0), (2.0, 0.22, 0.65), (3.0, 0.10, 0.45),
                           (4.05, 0.055, 0.33), (5.4, 0.025, 0.24)):
        fk = f * ratio
        if fk > 11000.0:
            continue
        env = np.exp(-t / (decay * tf)) * (1.0 - np.exp(-t / 0.004))
        sig += amp * env * np.sin(2.0 * np.pi * fk * t + rng.uniform(0.0, 2.0 * np.pi))
    sos = signal.butter(2, 6200.0 * bright, btype="lowpass", fs=SR, output="sos")
    sig = signal.sosfilt(sos, sig)
    sig *= velocity * 0.185
    edge_fade(sig, 0.002, 0.06)
    return sig


def bass_note(midi, duration_s, velocity, attack=0.025, release=0.25):
    f = hz(midi)
    n = int((duration_s + release) * SR)
    t = np.arange(n) / SR
    env = np.ones(n)
    a = max(1, int(attack * SR))
    env[:a] = np.linspace(0.0, 1.0, a)
    env *= 0.72 + 0.28 * np.exp(-t / 0.9)
    r0 = int(duration_s * SR)
    if r0 < n:
        env[r0:] *= np.linspace(1.0, 0.0, n - r0) ** 1.5
    # mostly sub, a little octave colour so laptop speakers hear the harmony
    sig = (np.sin(2.0 * np.pi * f * t)
           + 0.22 * np.sin(2.0 * np.pi * 2.0 * f * t + 0.3)
           + 0.07 * np.sin(2.0 * np.pi * 3.0 * f * t + 0.8))
    sig = np.tanh(sig * 1.15) / 1.15 * env * velocity * 0.36
    edge_fade(sig, 0.004, 0.03)
    return sig


def pad_note(midi, duration_s, attack=1.0, release=2.1, cutoff=1100.0,
             voices=2, detune=6.5, vibrato_rate=0.26, vibrato_depth=0.0015,
             saw_mix=0.82):
    """Warm analog string/synth pad note (two detuned voices, slow envelope)."""
    f = hz(midi)
    n = int((duration_s + release) * SR)
    t = np.arange(n) / SR
    env = np.clip(t / max(attack, 0.01), 0.0, 1.0) ** 1.35
    rel = np.clip((n / SR - t) / max(release, 0.01), 0.0, 1.0) ** 1.4
    env *= rel
    out_l = np.zeros(n)
    out_r = np.zeros(n)
    pans = [-0.55, 0.55] if voices == 2 else [-0.6, 0.0, 0.6]
    for v in range(voices):
        cents = rng.uniform(-detune, detune)
        fv = f * 2.0 ** (cents / 1200.0)
        phase = 2.0 * np.pi * fv * t + rng.uniform(0.0, 2.0 * np.pi)
        phase += (vibrato_depth * fv / max(vibrato_rate, 0.01)) * np.sin(2.0 * np.pi * vibrato_rate * t + rng.uniform(0, 6.28))
        wave = signal.sawtooth(phase, width=0.86)
        if saw_mix < 1.0:
            wave = saw_mix * wave + (1.0 - saw_mix) * np.sin(phase)
        gl, gr = pan_gains(pans[v % len(pans)])
        out_l += wave * gl
        out_r += wave * gr
    sos = signal.butter(2, cutoff, btype="lowpass", fs=SR, output="sos")
    out_l = signal.sosfilt(sos, out_l) * env / voices
    out_r = signal.sosfilt(sos, out_r) * env / voices
    edge_fade(out_l, 0.002, 0.04)
    edge_fade(out_r, 0.002, 0.04)
    return out_l, out_r


def string_note(midi, duration_s, attack=0.55, release=1.5, cutoff=1750.0, vibrato_depth=0.0045):
    return pad_note(midi, duration_s, attack=attack, release=release, cutoff=cutoff,
                    voices=2, detune=4.0, vibrato_rate=4.7, vibrato_depth=vibrato_depth,
                    saw_mix=0.9)


def soft_kick(velocity=1.0, strong=True):
    dur = 0.55
    n = int(dur * SR)
    t = np.arange(n) / SR
    f0 = 58.0 if strong else 52.0
    f1 = 39.0 if strong else 36.0
    f = f1 + (f0 - f1) * np.exp(-t / 0.045)
    ph = 2.0 * np.pi * np.cumsum(f) / SR
    env = (1.0 - np.exp(-t / 0.004)) * np.exp(-t / (0.13 if strong else 0.10))
    body = np.sin(ph) + 0.16 * np.sin(2.0 * ph + 0.3)
    sig = body * env
    click = signal.sosfilt(signal.butter(2, [90.0, 220.0], btype="bandpass", fs=SR, output="sos"),
                            rng.standard_normal(n)) * np.exp(-t / 0.007) * 0.08
    sig = (sig + click) * velocity * 0.24
    edge_fade(sig, 0.002, 0.04)
    return sig


def clock_tick(velocity=1.0, high=True):
    n = int(0.09 * SR)
    t = np.arange(n) / SR
    f = 2200.0 if high else 1650.0
    env = (1.0 - np.exp(-t / 0.0007)) * np.exp(-t / 0.011)
    tonal = np.sin(2.0 * np.pi * f * t + 0.4) * 0.55 + np.sin(2.0 * np.pi * f * 1.47 * t) * 0.2
    noise = signal.sosfilt(signal.butter(2, [1600.0, 6000.0], btype="bandpass", fs=SR, output="sos"),
                            rng.standard_normal(n)) * np.exp(-t / 0.006) * 0.55
    sig = (tonal + noise) * env * velocity * 0.095
    edge_fade(sig, 0.001, 0.02)
    return sig


def brush(velocity=1.0):
    n = int(0.16 * SR)
    t = np.arange(n) / SR
    noise = rng.standard_normal(n)
    noise = signal.sosfilt(signal.butter(2, [2900.0, 9500.0], btype="bandpass", fs=SR, output="sos"), noise)
    env = np.sin(np.pi * np.clip(t / 0.16, 0.0, 1.0)) ** 2 * np.exp(-t / 0.10)
    sig = noise * env * velocity * 0.085
    edge_fade(sig, 0.004, 0.025)
    return sig


def air_riser(gain=0.05, length_s=3.3, peak_s=2.85):
    n = int(length_s * SR)
    t = np.arange(n) / SR
    env = np.where(t < peak_s, (t / peak_s) ** 2.4, np.exp(-(t - peak_s) / 0.22))
    noise = rng.standard_normal((n, 2))
    sos = signal.butter(2, [380.0, 4200.0], btype="bandpass", fs=SR, output="sos")
    for ch in range(2):
        noise[:, ch] = signal.sosfilt(sos, noise[:, ch])
    # a soft upward tone underneath keeps it musical rather than a horror whoosh
    up = np.sin(2.0 * np.pi * 146.83 * t + 0.35 * np.sin(2.0 * np.pi * 0.33 * t)) * 0.12
    noise[:, 0] = (noise[:, 0] + up) * env
    noise[:, 1] = (noise[:, 1] + up * 0.92) * env
    return noise * gain


def make_hall_ir(seconds=3.5, decay=1.25, pre_delay=0.022):
    n = int(seconds * SR)
    t = np.arange(n) / SR
    ir = rng.standard_normal((n, 2))
    sos = signal.butter(2, [170.0, 5600.0], btype="bandpass", fs=SR, output="sos")
    for ch in range(2):
        nz = signal.sosfilt(sos, ir[:, ch])
        # a few gentle early reflections make it a room/hall rather than a plate
        early = np.zeros(n)
        for d, a in ((0.031, 0.42), (0.047, 0.30), (0.071, 0.24), (0.103, 0.17)):
            j = int(d * SR)
            early[j] += a
        nz = nz * np.exp(-t / decay) + np.roll(nz, int(0.001 * SR)) * early * 0.55
        hold = int(pre_delay * SR)
        nz = np.concatenate([np.zeros(hold), nz])[:n]
        nz /= np.sqrt(np.sum(nz * nz) + 1e-12)
        ir[:, ch] = nz
    return ir


# --------------------------------------------------------------------------
# Harmony and the two themes
# --------------------------------------------------------------------------

# Each bar: (bass MIDI, four pad notes, chord label)
A_CHORDS = [
    (38, [50, 53, 57, 64], "Dm(add9)"),
    (34, [58, 62, 65, 69], "Bbmaj7"),
    (43, [55, 58, 62, 65], "Gm7"),
    (33, [57, 62, 64, 67], "A7sus4"),
]
B_CHORDS = [
    (41, [53, 57, 60, 64], "Fmaj7"),
    (36, [48, 52, 55, 62], "Cadd9"),
    (38, [50, 57, 60, 65], "Dm7"),
    (34, [58, 62, 65, 69], "Bbmaj7"),
]
PHRASE_TYPES = ["A", "B", "A", "B", "A", "B", "A", "B", "A"]
PHRASE_COUNT = len(PHRASE_TYPES)

# (beat in bar, MIDI note, length in beats, velocity)
THEME_A = [
    [(0.0, 69, 2.5, 0.58), (2.5, 74, 1.5, 0.53)],
    [(0.0, 72, 2.0, 0.52), (2.0, 70, 1.0, 0.48), (3.0, 69, 1.0, 0.46)],
    [(0.0, 67, 2.5, 0.55), (2.5, 70, 1.5, 0.48)],
    [(0.0, 69, 2.0, 0.52), (2.0, 67, 1.0, 0.45), (3.0, 64, 1.0, 0.41)],
]
THEME_B = [
    [(0.0, 72, 1.0, 0.48), (1.0, 76, 1.0, 0.52), (2.0, 72, 1.0, 0.46), (3.0, 69, 1.0, 0.46)],
    [(0.0, 74, 1.0, 0.48), (1.0, 76, 1.0, 0.50), (2.0, 72, 1.5, 0.48), (3.5, 67, 0.5, 0.38)],
    [(0.0, 69, 1.0, 0.46), (1.0, 72, 1.0, 0.48), (2.0, 74, 1.0, 0.50), (3.0, 77, 1.0, 0.52)],
    [(0.0, 74, 1.5, 0.52), (1.5, 72, 1.0, 0.46), (2.5, 69, 1.5, 0.44)],
]

# Per-phrase layer intensities (9 four-bar phrases).
PAD =       [0.17, 0.34, 0.45, 0.55, 0.66, 0.76, 0.86, 0.95, 0.60]
STRINGS =   [0.00, 0.00, 0.00, 0.12, 0.24, 0.36, 0.50, 0.62, 0.28]
CEL_DBL =   [0.00, 0.00, 0.00, 0.00, 0.17, 0.22, 0.27, 0.31, 0.00]
ARP =       [0.00, 0.00, 0.00, 0.50, 0.68, 0.88, 0.95, 1.00, 0.00]
LEFT =      [0.00, 0.56, 0.74, 0.86, 0.94, 1.00, 1.00, 1.00, 0.64]
BASS =      [0.00, 0.52, 0.70, 0.82, 0.90, 0.96, 1.00, 1.00, 0.55]
KICK =      [0.00, 0.00, 0.38, 0.48, 0.58, 0.68, 0.78, 0.86, 0.00]
CLOCK =     [0.00, 0.00, 0.00, 0.30, 0.42, 0.54, 0.66, 0.76, 0.00]
BRUSH =     [0.00, 0.00, 0.00, 0.00, 0.15, 0.22, 0.30, 0.36, 0.00]
RISER =     [0.00, 0.00, 0.00, 0.26, 0.32, 0.38, 0.46, 0.54, 0.46]
P_VEL =     [0.88, 0.94, 0.98, 1.00, 1.03, 1.06, 1.09, 1.12, 1.00]
OUTRO_BAR = [1.00, 0.82, 0.62, 0.44]


def chords_for_phrase(p):
    return A_CHORDS if PHRASE_TYPES[p] == "A" else B_CHORDS


def theme_for_phrase(p):
    return THEME_A if PHRASE_TYPES[p] == "A" else THEME_B


def phrase_start(p):
    return p * 4.0 * BAR


def bar_start(p, bar):
    return phrase_start(p) + bar * BAR


def end_bar_gain(p, bar):
    if p == PHRASE_TYPES.index("A") + 8 or p == 8:
        return OUTRO_BAR[bar]
    return 1.0


def build_buses():
    buses = {name: np.zeros((N, 2), dtype=np.float64) for name in
             ("piano", "pad", "strings", "celesta", "bass", "kick", "clock", "brush", "fx")}

    # ------------------------------------------------------------------
    # Piano: melody themes and left-hand broken chords
    # ------------------------------------------------------------------
    for p in range(PHRASE_COUNT):
        theme = theme_for_phrase(p)
        chords = chords_for_phrase(p)
        vel_scale = P_VEL[p]
        for bar in range(4):
            # melody
            for beat, midi, length, vel in theme[bar]:
                t = bar_start(p, bar) + beat * BEAT + rng.normal(0.0, 0.007)
                if p == 8:
                    vel_scale_bar = 1.0 - 0.12 * bar
                else:
                    vel_scale_bar = 1.0
                sig = piano_note(midi, length * BEAT, vel * vel_scale * vel_scale_bar,
                                 bright=0.92 + 0.045 * p)
                add_mono(buses["piano"], sig, t, 1.0, 0.08)
                # upper octave double from the middle of the piece onwards
                if CEL_DBL[p] > 0.0:
                    cel = celesta_note(midi + 12, CEL_DBL[p] * (0.72 + 0.22 * vel),
                                       decay=1.15, bright=0.9)
                    add_mono(buses["celesta"], cel, t + 0.004, 1.0, -0.18)

            # left-hand broken chord
            lg = LEFT[p]
            if lg > 0.0:
                root = chords[bar][0] + 12
                fifth = root + 7
                octave = root + 12
                g = lg * (OUTRO_BAR[bar] if p == 8 else 1.0)
                if p == 0:
                    accents = []
                elif p in (1, 2):
                    accents = [(0.0, root, 3.4, 0.27), (2.0, fifth, 1.7, 0.18)]
                elif p in (3, 4):
                    accents = [(0.0, root, 1.7, 0.29), (1.5, fifth, 1.1, 0.22), (2.5, octave, 1.4, 0.26)]
                elif p == 8:
                    accents = [(0.0, root, 3.4, 0.25), (2.0, fifth, 1.6, 0.16)]
                else:
                    accents = [(0.0, root, 1.2, 0.29), (1.0, fifth, 1.0, 0.22),
                               (2.0, octave, 1.2, 0.26), (3.0, fifth, 0.8, 0.20)]
                for beat, midi, length, vel in accents:
                    t = bar_start(p, bar) + beat * BEAT + rng.normal(0.0, 0.006)
                    sig = piano_note(midi, length * BEAT, vel * g * (0.92 + 0.04 * p),
                                     bright=0.8, partial_limit=9, ring_extra=1.7)
                    add_mono(buses["piano"], sig, t, 1.0, -0.28)

    # ------------------------------------------------------------------
    # Pads (warm analog chords) and strings
    # ------------------------------------------------------------------
    for p in range(PHRASE_COUNT):
        chords = chords_for_phrase(p)
        for bar in range(4):
            t = bar_start(p, bar)
            bar_gain = OUTRO_BAR[bar] if p == 8 else 1.0
            pg = PAD[p] * bar_gain
            if pg > 0.001:
                cutoff = 850.0 + 130.0 * p
                for midi in chords[bar][1]:
                    l, r = pad_note(midi, BAR + 0.4, attack=1.1, release=2.35,
                                    cutoff=cutoff, detune=6.5, vibrato_rate=0.26,
                                    vibrato_depth=0.0014, saw_mix=0.82)
                    add_stereo(buses["pad"], l, r, t, 0.30 * pg)
            sg = STRINGS[p] * bar_gain
            if sg > 0.001:
                for midi in chords[bar][1]:
                    l, r = string_note(midi + 12, BAR + 0.25, attack=0.62, release=1.65,
                                       cutoff=1700.0, vibrato_depth=0.0045)
                    add_stereo(buses["strings"], l, r, t, 0.27 * sg)

    # ------------------------------------------------------------------
    # Celesta arpeggios
    # ------------------------------------------------------------------
    for p in range(PHRASE_COUNT):
        ag = ARP[p]
        if ag <= 0.0:
            continue
        chords = chords_for_phrase(p)
        for bar in range(4):
            notes = [n + 12 for n in chords[bar][1]]
            if p in (3, 4):
                steps = [(0.0, 0, 0.22), (1.0, 1, 0.20), (2.0, 2, 0.23), (3.0, 3, 0.21)]
            else:
                steps = [(0.0, 0, 0.16), (0.5, 1, 0.12), (1.0, 2, 0.15), (1.5, 3, 0.12),
                         (2.0, 2, 0.16), (2.5, 1, 0.12), (3.0, 2, 0.15), (3.5, 3, 0.12)]
            for i, (beat, idx, vel) in enumerate(steps):
                t = bar_start(p, bar) + beat * BEAT + rng.normal(0.0, 0.005)
                sig = celesta_note(notes[idx], ag * vel * 1.45, decay=0.72, bright=0.9)
                add_mono(buses["celesta"], sig, t, 1.0, 0.25 if i % 2 == 0 else -0.34)

    # ------------------------------------------------------------------
    # Soft sub bass
    # ------------------------------------------------------------------
    for p in range(1, PHRASE_COUNT):
        chords = chords_for_phrase(p)
        for bar in range(4):
            root = chords[bar][0]
            t0 = bar_start(p, bar)
            bg = BASS[p] * (OUTRO_BAR[bar] if p == 8 else 1.0)
            if p == 1:
                events = [(0.0, 3.5, 0.82)]
            elif p in (2, 3, 4):
                events = [(0.0, 1.9, 0.80), (2.0, 1.6, 0.64)]
            elif p == 8:
                events = [(0.0, 3.25, 0.66), (2.5, 0.9, 0.42)]
            else:
                events = [(0.0, 1.05, 0.80), (1.5, 0.48, 0.56), (2.5, 0.85, 0.72), (3.5, 0.48, 0.52)]
            for beat, length, vel in events:
                sig = bass_note(root, length * BEAT, vel * bg, attack=0.025, release=0.22)
                add_mono(buses["bass"], sig, t0 + beat * BEAT, 1.0, 0.0)
                if p >= 5 and beat in (0.0, 2.5):
                    sig2 = bass_note(root + 12, length * BEAT * 0.8, vel * bg * 0.22,
                                     attack=0.03, release=0.2)
                    add_mono(buses["bass"], sig2, t0 + beat * BEAT, 1.0, -0.08)

    # ------------------------------------------------------------------
    # Restrained pulse: soft heartbeat kick, clock ticks and brushed air
    # ------------------------------------------------------------------
    for p in range(2, 8):
        for bar in range(4):
            t0 = bar_start(p, bar)
            kg = KICK[p]
            add_mono(buses["kick"], soft_kick(0.95), t0, kg * 0.54, 0.0)
            add_mono(buses["kick"], soft_kick(0.62, strong=False), t0 + 2.0 * BEAT, kg * 0.38, 0.05)
            if p >= 5:
                add_mono(buses["kick"], soft_kick(0.36, strong=False), t0 + 3.5 * BEAT, kg * 0.42, -0.05)

    for p in range(3, 8):
        for bar in range(4):
            for beat in range(4):
                t = bar_start(p, bar) + beat * BEAT + rng.normal(0.0, 0.004)
                cg = CLOCK[p] * (0.75 + 0.25 * (1.0 if beat % 2 == 0 else 0.78))
                add_mono(buses["clock"], clock_tick(cg, high=(beat % 2 == 0)), t, 1.0,
                         0.24 if beat % 2 == 0 else -0.20)

    for p in range(4, 8):
        for bar in range(4):
            for beat in (0.5, 1.5, 2.5, 3.5):
                t = bar_start(p, bar) + beat * BEAT + rng.normal(0.0, 0.008)
                add_mono(buses["brush"], brush(BRUSH[p] * (1.0 if beat in (1.5, 3.5) else 0.68)),
                         t, 1.0, 0.3 if beat in (1.5, 3.5) else -0.25)

    # Gentle breathing swells leading into phrases 3–8.
    for p in range(3, 9):
        t = phrase_start(p) - 2.7
        riser = air_riser(gain=RISER[p], length_s=3.25, peak_s=2.75)
        add_stereo(buses["fx"], riser[:, 0], riser[:, 1], t, 1.0)

    # ------------------------------------------------------------------
    # Reverb sends
    # ------------------------------------------------------------------
    ir = make_hall_ir()
    wet_amounts = {"piano": 0.44, "pad": 0.33, "strings": 0.38, "celesta": 0.38,
                   "bass": 0.06, "kick": 0.14, "clock": 0.28, "brush": 0.26, "fx": 0.34}
    for name, dry in buses.items():
        wet = np.zeros_like(dry)
        for ch in range(2):
            wet[:, ch] = signal.fftconvolve(dry[:, ch], ir[:, ch], mode="full")[:N]
        buses[name] = dry + wet * wet_amounts[name]
    return buses


def make_beds():
    """Seamless low drone, tape air and a few vinyl crackles for the full loop."""
    t = np.arange(NL) / SR
    out = np.zeros((NL, 2), dtype=np.float64)
    # frequencies rounded to whole cycles per 120 s keep the bed truly periodic
    fD = round(73.416 * LOOP_SECONDS) / LOOP_SECONDS
    fA = round(110.0 * LOOP_SECONDS) / LOOP_SECONDS
    fD3 = round(146.832 * LOOP_SECONDS) / LOOP_SECONDS
    slow = 0.65 + 0.35 * np.sin(2.0 * np.pi * (1.0 / LOOP_SECONDS) * t * 2.0 + 0.4)
    lfo = 1.0 + 0.005 * np.sin(2.0 * np.pi * 0.051 * t)
    for ch, det in ((0, -0.035), (1, 0.035)):
        ph = 2.0 * np.pi * fD * (1.0 + det / 100.0) * t
        out[:, ch] += (np.sin(ph) + 0.34 * np.sin(2.0 * np.pi * fA * t + 0.7 + ch * 0.6)
                       + 0.10 * np.sin(2.0 * np.pi * fD3 * t + 1.1)) * slow * lfo * 0.055
    # tape air
    nz = rng.standard_normal((NL, 2))
    sos = signal.butter(2, [260.0, 5200.0], btype="bandpass", fs=SR, output="sos")
    for ch in range(2):
        nz[:, ch] = signal.sosfilt(sos, nz[:, ch])
    air_lfo = 0.8 + 0.2 * np.sin(2.0 * np.pi * (2.0 / LOOP_SECONDS) * t)
    out += nz * (0.0075 * air_lfo)[:, None]
    # sparse soft vinyl crackles
    for _ in range(900):
        i = rng.integers(0, NL - 500)
        amp = rng.uniform(0.004, 0.022)
        width = int(rng.integers(8, 30))
        sig = np.exp(-np.arange(width) / max(2.0, width / 5.0)) * amp
        pan = rng.uniform(-0.8, 0.8)
        gl, gr = pan_gains(pan)
        out[i:i + width, 0] += sig * gl
        out[i:i + width, 1] += sig * gr
    return out


def wrap_loop(buf):
    out = buf[:NL].copy()
    tail = buf[NL:]
    while len(tail) > 0:
        n = min(len(tail), NL)
        out[:n] += tail[:n]
        tail = tail[n:]
    return out


def main():
    fader = {
        "piano": 1.0,
        "pad": 1.0,
        "strings": 1.0,
        "celesta": 1.0,
        "bass": 1.0,
        "kick": 1.0,
        "clock": 1.0,
        "brush": 1.0,
        "fx": 1.0,
    }
    reuse = "--reuse" in sys.argv
    caches = {name: OUT / f"stem_{name}.npy" for name in fader}
    if reuse and all(cache.exists() for cache in caches.values()):
        stems = {name: np.load(cache).astype(np.float64) for name, cache in caches.items()}
        print("Reusing cached stems")
    else:
        stems = build_buses()
        for name in fader:
            np.save(caches[name], stems[name].astype(np.float32))

    mix = np.zeros((NL, 2), dtype=np.float64)
    print("Per-stem integrated RMS (dBFS, reference 1.0):")
    for name in fader:
        stem = wrap_loop(stems[name] * fader[name])
        mix += stem
        rms = np.sqrt(np.mean(stem ** 2))
        print(f"  {name:8s} rms={20*np.log10(max(rms, 1e-9)):6.1f} dB  peak={np.max(np.abs(stem)):.3f}")
    beds = make_beds()
    mix += beds

    # section loudness overview
    print("Section RMS (dBFS) after mix:")
    for p in range(PHRASE_COUNT):
        a = int(phrase_start(p) * SR)
        z = int(min(LOOP_SECONDS, phrase_start(p) + 4 * BAR) * SR)
        rms = np.sqrt(np.mean(mix[a:z] ** 2))
        print(f"  phrase {p} {PHRASE_TYPES[p]} {phrase_start(p):6.1f}s..{phrase_start(p)+4*BAR:6.1f}s  rms={20*np.log10(max(rms,1e-9)):6.1f} dB")

    # master: remove sub-rumble, gentle tape-like saturation, loudness target
    sos_hp = signal.butter(2, 24.0, btype="highpass", fs=SR, output="sos")
    for ch in range(2):
        mix[:, ch] = signal.sosfilt(sos_hp, mix[:, ch])
    mix *= 0.92
    mix = np.tanh(mix * 1.15) / 1.15

    meter = pyln.Meter(SR)
    lufs = meter.integrated_loudness(mix)
    print(f"pre-master LUFS={lufs:.2f}")
    target = -16.0
    mix *= 10.0 ** ((target - lufs) / 20.0)
    peak = float(np.max(np.abs(mix)))
    if peak > 0.94:
        mix *= 0.94 / peak
    lufs2 = meter.integrated_loudness(mix)
    print(f"final LUFS={lufs2:.2f} peak={np.max(np.abs(mix)):.3f} ({20*np.log10(np.max(np.abs(mix))):.1f} dBFS)")
    # write exact 120.000 s (truncate to NL)
    wav_path = OUT / "NWS_HouseWalk_TooQuiet_2min.wav"
    sf.write(wav_path, mix.astype(np.float32), SR, subtype="PCM_16")
    np.save(OUT / "house_theme_master.npy", mix.astype(np.float32))
    # mp3 preview
    ff = imageio_ffmpeg.get_ffmpeg_exe()
    mp3_path = OUT / "NWS_HouseWalk_TooQuiet_2min.mp3"
    subprocess.run([ff, "-y", "-i", str(wav_path), "-codec:a", "libmp3lame", "-b:a", "320k",
                    "-metadata", "title=Слишком тихо (NWS — These Dreams)",
                    "-metadata", "artist=NWS — Night with Sarmat",
                    "-metadata", "album=Эти сны — оригинальный саундтрек",
                    "-metadata", "comment=Original two-minute loop for the house exploration scene",
                    str(mp3_path)], check=True, stdout=subprocess.DEVNULL, stderr=subprocess.DEVNULL)
    print("WROTE", wav_path)
    print("WROTE", mp3_path)
if __name__ == "__main__":
    main()
