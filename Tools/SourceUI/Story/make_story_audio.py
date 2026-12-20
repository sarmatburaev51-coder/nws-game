"""Synthesize the original story-mode audio cue set (no external samples).

Outputs 16-bit mono WAV files into Saved/story_work/audio/:
  SW_StoryType1..3  - typewriter key ticks
  SW_StoryVHS      - looping tape hiss / static
  SW_StoryWind     - looping high-altitude wind bed
  SW_StoryTension  - looping heartbeat + dissonant low drone for the approach
  SW_StoryKillMusic- riser that peaks at the knife impact (2.4167 s)
  SW_StoryStab     - wet impact / low thud

Run with the bundled Python (numpy):
  python Tools/SourceUI/Story/make_story_audio.py
"""
import os
import wave

import numpy as np


ROOT = os.path.abspath(os.path.join(os.path.dirname(__file__), "..", "..", ".."))
OUT = os.path.join(ROOT, "Saved", "story_work", "audio")
os.makedirs(OUT, exist_ok=True)
SR = 44100
RNG = np.random.default_rng(20261219)


def t_axis(seconds):
    return np.arange(int(round(seconds * SR)), dtype=np.float64) / SR


def save(name, data, peak=0.85):
    data = np.asarray(data, dtype=np.float64)
    data = data - data.mean()
    max_abs = max(1e-9, float(np.max(np.abs(data))))
    data = data / max_abs * peak
    pcm = np.clip(data * 32767.0, -32768, 32767).astype("<i2")
    path = os.path.join(OUT, name + ".wav")
    with wave.open(path, "wb") as wav:
        wav.setnchannels(1)
        wav.setsampwidth(2)
        wav.setframerate(SR)
        wav.writeframes(pcm.tobytes())
    print("AUDIO_OK", name, len(pcm), "%.2fs" % (len(pcm) / SR))


def fft_noise(n, low_cut, high_cut, slope=0.0):
    raw = RNG.normal(0.0, 1.0, n)
    spec = np.fft.rfft(raw)
    freqs = np.fft.rfftfreq(n, 1.0 / SR)
    mask = np.zeros_like(freqs)
    mask[(freqs >= low_cut) & (freqs <= high_cut)] = 1.0
    # Soft edges.
    lo = np.clip((freqs - low_cut * 0.7) / (low_cut * 0.3 + 1e-9), 0.0, 1.0)
    hi = np.clip((high_cut * 1.15 - freqs) / (high_cut * 0.15 + 1e-9), 0.0, 1.0)
    mask = lo * hi
    if slope != 0.0:
        mask = mask * np.power(np.maximum(freqs, 1.0) / max(low_cut, 1.0), slope)
    return np.fft.irfft(spec * mask, n)


def low_thump(t, start_freq, end_freq, decay):
    phase = 2.0 * np.pi * (
        start_freq * t + 0.5 * (end_freq - start_freq) * t * t / max(t[-1], 1e-6)
    )
    return np.sin(phase) * np.exp(-t / decay)


# --- Typewriter ticks -------------------------------------------------------
for index, (start_hz, end_hz, noise_amount) in enumerate(
    ((1900.0, 3600.0, 0.75), (2150.0, 3900.0, 0.65), (1700.0, 3300.0, 0.8)), start=1
):
    tt = t_axis(0.062)
    envelope = np.exp(-tt / 0.0075)
    click = RNG.normal(0.0, 1.0, len(tt)) * np.exp(-tt / 0.0022) * noise_amount
    body = np.zeros(len(tt))
    body += low_thump(tt, 420.0, 280.0, 0.013) * 0.55
    body += np.sin(2.0 * np.pi * (start_hz + (end_hz - start_hz) * tt / tt[-1]) * tt) * envelope * 0.55
    body += np.sin(2.0 * np.pi * 760.0 * tt) * np.exp(-tt / 0.015) * 0.25
    data = body + click
    fade = np.ones(len(data))
    fade[-256:] = np.linspace(1.0, 0.0, 256)
    save("SW_StoryType%d" % index, data * fade, peak=0.68)


# --- VHS tape hiss ----------------------------------------------------------
seconds = 12.0
tt = t_axis(seconds)
hiss = fft_noise(len(tt), 220.0, 7600.0, slope=-0.35)
hiss /= np.std(hiss)
flutter = 1.0 + 0.12 * np.sin(2.0 * np.pi * 0.37 * tt) + 0.05 * np.sin(2.0 * np.pi * 3.1 * tt)
hum = 0.08 * np.sin(2.0 * np.pi * 60.0 * tt) + 0.035 * np.sin(2.0 * np.pi * 180.0 * tt)
static = 0.42 * hiss * flutter + hum
crackle = np.zeros(len(tt))
for _ in range(85):
    pos = int(RNG.uniform(0, len(tt) - 3000))
    length = int(RNG.uniform(200, 1600))
    amp = RNG.uniform(0.08, 0.38)
    crackle[pos:pos + length] += RNG.normal(0.0, amp, length) * np.exp(-np.arange(length) / (length / 5.0))
static += crackle
edge = int(0.10 * SR)
ramp = np.ones(len(static))
ramp[:edge] = np.linspace(0.0, 1.0, edge)
ramp[-edge:] = np.linspace(1.0, 0.0, edge)
static *= ramp
save("SW_StoryVHS", static, peak=0.42)


# --- High-altitude wind -----------------------------------------------------
seconds = 18.0
tt = t_axis(seconds)
wind = fft_noise(len(tt), 38.0, 1300.0, slope=-0.8)
wind /= np.std(wind)
mod = (
    0.70
    + 0.20 * np.sin(2.0 * np.pi * 0.055 * tt + 0.4)
    + 0.10 * np.sin(2.0 * np.pi * 0.13 * tt)
    + 0.05 * np.sin(2.0 * np.pi * 0.31 * tt + 1.2)
)
whistle = fft_noise(len(tt), 480.0, 900.0, slope=-1.3)
whistle = whistle / np.std(whistle) * (0.14 + 0.08 * np.sin(2.0 * np.pi * 0.083 * tt + 1.0))
data = wind * mod + whistle
edge = int(0.6 * SR)
ramp = np.ones(len(data))
ramp[:edge] = np.linspace(0.0, 1.0, edge)
ramp[-edge:] = np.linspace(1.0, 0.0, edge)
save("SW_StoryWind", data * ramp, peak=0.50)


# --- Approach tension: heartbeat + tritone drone ----------------------------
seconds = 16.0
tt = t_axis(seconds)
data = np.zeros(len(tt))

# Dissonant low drone (F + B tritone) breathing slowly.
drone = (
    0.34 * np.sin(2.0 * np.pi * 43.65 * tt)
    + 0.22 * np.sin(2.0 * np.pi * 61.74 * tt + 0.5)
    + 0.16 * np.sin(2.0 * np.pi * 87.31 * tt + 1.0)
)
drone *= 0.6 + 0.4 * np.sin(2.0 * np.pi * tt / seconds - 1.4)
data += drone

# Slow rising pad made of detuned saw-ish partials; two broad swells per loop.
pad = np.zeros(len(tt))
for hz, gain in ((220.0, 0.07), (233.1, 0.05), (311.1, 0.045), (329.6, 0.035)):
    for harmonic in range(1, 5):
        pad += gain / harmonic * np.sin(2.0 * np.pi * hz * harmonic * tt + 0.25 * harmonic)
pad *= (0.5 - 0.5 * np.cos(2.0 * np.pi * tt / seconds)) ** 1.4
data += pad

# Heartbeat: 20 beats per 16 s, lub-dub pairs.
beat_period = 0.80
for beat in range(20):
    center = beat * beat_period + 0.2
    for offset, start_hz, amp in ((0.0, 68.0, 0.95), (0.235, 58.0, 0.68)):
        bt = tt - (center + offset)
        mask = (bt >= 0.0) & (bt < 0.30)
        if not np.any(mask):
            continue
        local = bt[mask]
        thump = (
            np.sin(2.0 * np.pi * (start_hz * local - 30.0 * local * local)) * np.exp(-local / 0.060)
            + 0.35 * RNG.normal(0.0, 1.0, len(local)) * np.exp(-local / 0.012)
        )
        data[mask] += thump * amp * 0.50

# Airy pulse that grows toward the end of each loop.
air = fft_noise(len(tt), 900.0, 5200.0, slope=-0.6)
air /= np.std(air)
data += air * (0.05 + 0.10 * (0.5 - 0.5 * np.cos(2.0 * np.pi * tt / seconds)) ** 2.0)
save("SW_StoryTension", data, peak=0.60)


# --- Kill riser + impact music ---------------------------------------------
seconds = 5.4
KILL_IMPACT = 2.4166667
tt = t_axis(seconds)
data = np.zeros(len(tt))
riser_mask = tt < KILL_IMPACT
rt = tt[riser_mask]
rise = rt / KILL_IMPACT

# Low rumble growing during the wind-up.
rumble = (
    0.7 * np.sin(2.0 * np.pi * 38.0 * rt)
    + 0.45 * np.sin(2.0 * np.pi * 57.0 * rt + 0.4)
)
rumble *= (0.12 + 0.75 * rise ** 1.6)
data[riser_mask] += rumble * 0.52

# Tremolo strings cluster, rising and accelerating gently.
vib = 1.0 + 0.08 * np.sin(2.0 * np.pi * (4.5 + 3.0 * rise) * rt)
strings = np.zeros(len(rt))
for base, gain in ((110.0, 0.15), (155.56, 0.12), (233.08, 0.10), (311.13, 0.075)):
    for harmonic in (1, 2, 3):
        phase = 2.0 * np.pi * base * harmonic * rt
        strings += gain / harmonic * (np.sin(phase) + 0.35 * np.sin(phase * 1.003 + 0.8))
strings *= (0.12 + 0.82 * rise ** 1.8) * vib
data[riser_mask] += strings

# Accelerating heartbeat leading into the strike.
for center in (0.15, 1.05, 1.55, 1.95, 2.20):
    bt = tt - center
    mask = (bt >= 0.0) & (bt < 0.28)
    local = bt[mask]
    thump = np.sin(2.0 * np.pi * (62.0 * local - 24.0 * local * local)) * np.exp(-local / 0.06)
    data[mask] += thump * 0.62

# Sharp impact stab into the high cluster.
hit_mask = tt >= KILL_IMPACT
ht = tt[hit_mask] - KILL_IMPACT
hit = np.sin(2.0 * np.pi * (78.0 * ht - 20.0 * ht * ht)) * np.exp(-ht / 0.28) * 0.95
hit += np.sin(2.0 * np.pi * 46.0 * ht) * np.exp(-ht / 0.95) * 0.55
cluster = np.zeros(len(ht))
for hz, gain, decay in ((311.1, 0.25, 1.4), (369.99, 0.20, 1.2), (466.16, 0.20, 1.6), (622.25, 0.15, 0.9), (932.33, 0.10, 0.6)):
    cluster += gain * (
        np.sin(2.0 * np.pi * hz * ht + 0.2 * np.sin(2.0 * np.pi * 3.0 * ht))
        + 0.3 * np.sin(2.0 * np.pi * hz * 2.01 * ht)
    ) * np.exp(-ht / decay)
data[hit_mask] += hit + cluster * 0.72

# Final fade to silence over the last 0.7 s.
fade_start = KILL_IMPACT + 1.35
fade_mask = tt >= fade_start
data[fade_mask] *= np.clip((seconds - tt[fade_mask]) / (seconds - fade_start), 0.0, 1.0) ** 1.5
edge = int(0.01 * SR)
data[:edge] *= np.linspace(0.0, 1.0, edge)
save("SW_StoryKillMusic", data, peak=0.88)


# --- Wet knife impact -------------------------------------------------------
ttt = t_axis(1.5)
thud = low_thump(ttt, 92.0, 48.0, 0.16) * 1.0
thud += low_thump(ttt, 150.0, 70.0, 0.055) * 0.45
squelch_noise = fft_noise(len(ttt), 260.0, 3600.0, slope=-0.55)
squelch = squelch_noise * (
    np.exp(-ttt / 0.12) * (0.75 + 0.25 * np.sin(2.0 * np.pi * 21.0 * ttt))
    + 0.25 * np.exp(-ttt / 0.40)
)
crack = np.zeros(len(ttt))
for _ in range(18):
    pos = int(RNG.uniform(0.0, 0.22) * SR)
    ln = int(RNG.uniform(100, 700))
    crack[pos:pos + ln] += RNG.normal(0.0, 0.4, ln) * np.exp(-np.arange(ln) / (ln / 5.0))
knife_ring = np.sin(2.0 * np.pi * 1850.0 * ttt) * np.exp(-ttt / 0.05) * 0.06
impact = thud * 0.72 + squelch * 0.7 + crack * 0.35 + knife_ring
fade = np.ones(len(impact))
fade[-int(0.25 * SR):] = np.linspace(1.0, 0.0, int(0.25 * SR))
save("SW_StoryStab", impact * fade, peak=0.86)

# --- Waking up: a sharp gasp followed by calming, heavy breathing ----------
seconds = 5.4
tt = t_axis(seconds)
pant = np.zeros(len(tt))
breaths = [
    (0.00, 0.48, 1.00, "in"), (0.50, 0.82, 0.95, "out"),
    (1.36, 0.30, 0.66, "in"), (1.68, 0.58, 0.62, "out"),
    (2.20, 0.29, 0.52, "in"), (2.52, 0.58, 0.50, "out"),
    (3.05, 0.28, 0.40, "in"), (3.37, 0.60, 0.38, "out"),
    (3.96, 0.30, 0.28, "in"), (4.30, 0.72, 0.26, "out"),
]
for start, duration, amp, kind in breaths:
    count = int(duration * SR)
    u = np.linspace(0.0, 1.0, count)
    env = np.sin(np.pi * u) ** (1.4 if kind == "in" else 2.0)
    if kind == "in":
        air = fft_noise(count, 480.0, 2700.0, slope=-0.25)
        air = air / max(1e-9, np.std(air)) * (0.8 + 0.3 * u)
    else:
        air = fft_noise(count, 260.0, 1700.0, slope=-0.65)
        air = air / max(1e-9, np.std(air)) * (1.0 - 0.35 * u)
    begin = int(start * SR)
    end = min(len(pant), begin + count)
    pant[begin:end] += air[:end - begin] * env[:end - begin] * amp * 0.22
# A quiet low body tone under the first gasp.
first = np.exp(-tt / 0.28) * np.sin(2.0 * np.pi * (72.0 * tt - 18.0 * tt * tt)) * 0.22
pant += first
fade = np.ones(len(pant))
fade[-int(0.6 * SR):] = np.linspace(1.0, 0.0, int(0.6 * SR))
save("SW_StoryPant", pant * fade, peak=0.55)

print("STORY_AUDIO_DONE", OUT)
