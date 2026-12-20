"""Prepare the supplied waking voice recording for Unreal import.

The original MP3 is very quiet (peak about 0.11), so lift it by 18 dB and
limit the peaks. The full timing is preserved: the breath at the start and
the phrase «Каждый день одно и то же.» both stay on the original timeline.
Requires imageio-ffmpeg (pip install imageio-ffmpeg) to locate ffmpeg.
"""

from pathlib import Path
import subprocess

import imageio_ffmpeg


ROOT = Path(__file__).resolve().parents[3]
SOURCE = Path(__file__).with_name("VoiceWakeOriginal.mp3")
OUTPUT = ROOT / "Saved" / "story_work" / "voice" / "SW_StoryVoiceWakeGame.wav"

OUTPUT.parent.mkdir(parents=True, exist_ok=True)
subprocess.run(
    [
        imageio_ffmpeg.get_ffmpeg_exe(),
        "-y",
        "-i",
        str(SOURCE),
        "-af",
        "volume=18dB,alimiter=limit=0.9",
        "-ar",
        "48000",
        "-ac",
        "1",
        "-c:a",
        "pcm_s16le",
        str(OUTPUT),
    ],
    check=True,
)
print("VOICE_OK", OUTPUT)
