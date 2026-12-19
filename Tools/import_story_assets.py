"""Import the story chapter assets into /Game/NWS/Story."""

import os

import unreal


DEST = "/Game/NWS/Story"
ROOT = os.path.abspath(os.path.join(os.path.dirname(__file__), ".."))
WORK = os.path.join(ROOT, "Saved", "story_work")


def log(message):
    unreal.log("[NWS] " + str(message))


def import_fbx(filename, destination_name, skeletal):
    task = unreal.AssetImportTask()
    task.filename = os.path.join(WORK, filename)
    task.destination_path = DEST
    task.destination_name = destination_name
    task.automated = True
    task.replace_existing = True
    task.save = True
    options = unreal.FbxImportUI()
    options.import_mesh = True
    options.import_as_skeletal = skeletal
    options.import_animations = skeletal
    options.import_materials = True
    options.import_textures = True
    options.mesh_type_to_import = (
        unreal.FBXImportType.FBXIT_SKELETAL_MESH if skeletal
        else unreal.FBXImportType.FBXIT_STATIC_MESH
    )
    options.automated_import_should_detect_type = False
    if not skeletal:
        data = options.static_mesh_import_data
        data.combine_meshes = True
        data.auto_generate_collision = False
        data.generate_lightmap_u_vs = False
    task.options = options
    unreal.AssetToolsHelpers.get_asset_tools().import_asset_tasks([task])
    log("Imported %s: %s" % (destination_name, list(task.imported_object_paths)))
    return list(task.imported_object_paths)


def main():
    unreal.EditorAssetLibrary.make_directory(DEST)

    victim_paths = import_fbx("SM_StoryVictim.fbx", "SM_StoryVictim", False)
    for path in victim_paths:
        asset = unreal.EditorAssetLibrary.load_asset(str(path))
        log("  %s -> %s" % (path, asset.get_class().get_name() if asset else "None"))
    victim = unreal.EditorAssetLibrary.load_asset(DEST + "/SM_StoryVictim")
    if victim:
        bounds = victim.get_bounds()
        log("  victim bounds origin=%s extent=%s" % (bounds.origin, bounds.box_extent))
        try:
            mats = victim.get_editor_property("static_materials")
            log("  victim materials=%s" % [str(s.get_editor_property("material_interface")) for s in mats])
        except Exception as exc:
            log("  victim materials unavailable: " + str(exc))

    arm_paths = import_fbx("SK_StoryArm.fbx", "SK_StoryArm", True)
    for path in arm_paths:
        asset = unreal.EditorAssetLibrary.load_asset(str(path))
        log("  %s -> %s" % (path, asset.get_class().get_name() if asset else "None"))
        if isinstance(asset, unreal.AnimSequence):
            log("     length=" + str(asset.get_play_length()))

    # Give the first-person actions predictable names.
    for old_path in arm_paths:
        path = str(old_path).split(".")[0]
        name = path.rsplit("/", 1)[-1]
        asset = unreal.EditorAssetLibrary.load_asset(path)
        if not isinstance(asset, unreal.AnimSequence):
            continue
        new_name = None
        if "Idle" in name:
            new_name = "AS_StoryArm_Idle"
        elif "Stab" in name:
            new_name = "AS_StoryArm_Stab"
        if new_name and name != new_name:
            new_path = DEST + "/" + new_name
            log("  rename anim %s -> %s : %s" % (path, new_path,
                                                  unreal.EditorAssetLibrary.rename_asset(path, new_path)))

    # Import the synthesized audio WAVs.
    audio_dir = os.path.join(WORK, "audio")
    for filename in sorted(os.listdir(audio_dir)):
        if not filename.lower().endswith(".wav"):
            continue
        stem = os.path.splitext(filename)[0]
        task = unreal.AssetImportTask()
        task.filename = os.path.join(audio_dir, filename)
        task.destination_path = DEST
        task.destination_name = stem
        task.automated = True
        task.replace_existing = True
        task.save = True
        try:
            task.factory = unreal.SoundFactory()
        except Exception as exc:
            log("  SoundFactory unavailable: " + str(exc))
        unreal.AssetToolsHelpers.get_asset_tools().import_asset_tasks([task])
        log("  imported audio %s: %s" % (stem, list(task.imported_object_paths)))
        sound = unreal.EditorAssetLibrary.load_asset(DEST + "/" + stem)
        if sound:
            log("    class=%s" % sound.get_class().get_name())
            if stem in ("SW_StoryVHS", "SW_StoryWind", "SW_StoryTension"):
                try:
                    sound.set_editor_property("looping", True)
                    unreal.EditorAssetLibrary.save_loaded_asset(sound)
                    log("    looping set")
                except Exception as exc:
                    log("    looping set failed: " + str(exc))
        else:
            log("    WARNING: audio asset missing: " + stem)
    log("STORY_IMPORT_DONE")


main()
