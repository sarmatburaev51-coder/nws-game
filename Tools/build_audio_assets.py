"""
NWS audio bootstrap.

Generates placeholder footstep / UI WAV files, copies the menu music MP3 from
Downloads when needed, and imports everything into /Game/NWS/Audio with the
Unreal Editor Python commandlet:

  UnrealEditor-Cmd.exe NWS.uproject -run=pythonscript -script=Tools/build_audio_assets.py -unattended -nopause
"""

import math
import os
import random
import shutil
import struct
import wave

import unreal


AUDIO_DIR = "/Game/NWS/Audio"
SOURCE_DIR = os.path.join(os.path.dirname(os.path.abspath(__file__)), "SourceAudio")
DOWNLOADS_MP3 = r"C:\Users\BushidoPC\Downloads\lady-gaga-born-this-way.mp3"
MENU_MP3 = os.path.join(SOURCE_DIR, "lady-gaga-born-this-way.mp3")
SAMPLE_RATE = 44100


def log(message):
    unreal.log("[NWSAUDIO] " + str(message))


def warn(message):
    unreal.log_warning("[NWSAUDIO] " + str(message))


def write_wav(filename, samples):
    os.makedirs(SOURCE_DIR, exist_ok=True)
    peak = max(1e-6, max(abs(value) for value in samples))
    scale = 0.88 / peak
    data = bytearray()
    for value in samples:
        clamped = max(-1.0, min(1.0, value * scale))
        data += struct.pack("<h", int(clamped * 32767.0))

    path = os.path.join(SOURCE_DIR, filename)
    with wave.open(path, "wb") as wav:
        wav.setnchannels(1)
        wav.setsampwidth(2)
        wav.setframerate(SAMPLE_RATE)
        wav.writeframes(bytes(data))
    return path


def make_footstep(seed, base_frequency=68.0, duration=0.24):
    rng = random.Random(seed)
    count = int(SAMPLE_RATE * duration)
    samples = []
    previous_noise = 0.0
    for index in range(count):
        t = index / float(SAMPLE_RATE)
        attack = min(1.0, t / 0.004)

        # Low heel thump with a small downward pitch bend.
        thump = math.sin(2.0 * math.pi * (base_frequency * t + 6.5 * base_frequency * t * t))
        thump *= math.exp(-t * 27.0)

        # Short gritty scuff made from differentiated noise.
        noise = rng.uniform(-1.0, 1.0)
        grit = (noise - previous_noise * 0.65) * math.exp(-t * 52.0)
        previous_noise = noise

        # A quieter toe/sole contact slightly after the heel.
        toe_time = t - 0.065
        toe = 0.0
        if toe_time > 0.0:
            toe = math.sin(2.0 * math.pi * base_frequency * 1.7 * toe_time)
            toe *= math.exp(-toe_time * 42.0) * 0.40

        samples.append(attack * (0.82 * thump + 0.36 * grit + toe))
    return samples


def make_ui_hover(duration=0.075):
    count = int(SAMPLE_RATE * duration)
    samples = []
    for index in range(count):
        t = index / float(SAMPLE_RATE)
        attack = min(1.0, t / 0.003)
        tone = math.sin(2.0 * math.pi * 880.0 * t) + 0.25 * math.sin(2.0 * math.pi * 1760.0 * t)
        samples.append(attack * tone * math.exp(-t * 58.0) * 0.55)
    return samples


def make_ui_click(duration=0.13):
    rng = random.Random(4242)
    count = int(SAMPLE_RATE * duration)
    samples = []
    for index in range(count):
        t = index / float(SAMPLE_RATE)
        attack = min(1.0, t / 0.002)
        tone = math.sin(2.0 * math.pi * 392.0 * t) * math.exp(-t * 38.0)
        tone += 0.35 * math.sin(2.0 * math.pi * 784.0 * t) * math.exp(-t * 64.0)
        tick = rng.uniform(-1.0, 1.0) * math.exp(-t * 140.0) * 0.35
        samples.append(attack * (tone + tick))
    return samples


def ensure_source_audio():
    os.makedirs(SOURCE_DIR, exist_ok=True)

    if not os.path.exists(MENU_MP3) and os.path.exists(DOWNLOADS_MP3):
        shutil.copyfile(DOWNLOADS_MP3, MENU_MP3)
        log("Copied menu music into Tools/SourceAudio.")

    wavs = [
        ("footstep_01.wav", make_footstep(11, 62.0)),
        ("footstep_02.wav", make_footstep(23, 66.0)),
        ("footstep_03.wav", make_footstep(37, 70.0)),
        ("footstep_04.wav", make_footstep(51, 74.0)),
        ("ui_hover.wav", make_ui_hover()),
        ("ui_click.wav", make_ui_click()),
    ]
    for filename, samples in wavs:
        write_wav(filename, samples)
    log("Generated {} placeholder WAV files.".format(len(wavs)))


def import_audio(source_path, asset_name, looping):
    if not os.path.exists(source_path):
        warn("Source audio file is missing: " + source_path)
        return False

    task = unreal.AssetImportTask()
    task.set_editor_property("filename", source_path)
    task.set_editor_property("destination_path", AUDIO_DIR)
    task.set_editor_property("destination_name", asset_name)
    task.set_editor_property("replace_existing", True)
    task.set_editor_property("automated", True)
    task.set_editor_property("save", True)

    unreal.AssetToolsHelpers.get_asset_tools().import_asset_tasks([task])

    asset_path = AUDIO_DIR + "/" + asset_name
    asset = unreal.EditorAssetLibrary.load_asset(asset_path)
    if asset is None:
        warn("Import failed: {} -> {}".format(source_path, asset_path))
        return False

    try:
        asset.set_editor_property("looping", bool(looping))
        unreal.EditorAssetLibrary.save_loaded_asset(asset)
    except Exception as exc:  # noqa: BLE001
        warn("Could not set looping/save for {}: {}".format(asset_path, exc))

    log("Imported {} as {} ({})".format(os.path.basename(source_path), asset_path, asset.get_class().get_name()))
    return True


def main():
    ensure_source_audio()
    unreal.EditorAssetLibrary.make_directory(AUDIO_DIR)

    import_audio(MENU_MP3, "SW_MenuMusic", True)
    for index in range(1, 5):
        import_audio(os.path.join(SOURCE_DIR, "footstep_{:02d}.wav".format(index)),
                     "SW_Footstep_{:02d}".format(index), False)
    import_audio(os.path.join(SOURCE_DIR, "ui_hover.wav"), "SW_UIHover", False)
    import_audio(os.path.join(SOURCE_DIR, "ui_click.wav"), "SW_UIClick", False)
    log("Audio bootstrap finished.")


main()
