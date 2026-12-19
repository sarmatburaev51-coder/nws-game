"""Import Sarmat_Attack.fbx as an AnimSequence on the existing Sarmat skeleton."""

import os

import unreal


DEST = "/Game/NWS/Characters/Sarmat"
DEST_NAME = "AS_Sarmat_Attack"
SKEL_PATH = DEST + "/SK_Sarmat_Skeleton"
SOURCE = os.path.abspath(os.path.join(os.path.dirname(__file__), "..", "Saved", "attack_work", "Sarmat_Attack.fbx"))


def log(message):
    unreal.log("[NWS] " + str(message))


def main():
    skeleton = unreal.EditorAssetLibrary.load_asset(SKEL_PATH)
    log("skeleton=" + str(skeleton))
    task = unreal.AssetImportTask()
    task.filename = SOURCE
    task.destination_path = DEST
    task.destination_name = DEST_NAME
    task.automated = True
    task.replace_existing = True
    task.save = True

    options = unreal.FbxImportUI()
    options.import_mesh = False
    options.import_as_skeletal = True
    options.import_animations = True
    options.import_materials = False
    options.import_textures = False
    options.mesh_type_to_import = unreal.FBXImportType.FBXIT_ANIMATION
    options.skeleton = skeleton
    options.automated_import_should_detect_type = False
    task.options = options

    unreal.AssetToolsHelpers.get_asset_tools().import_asset_tasks([task])
    log("Imported paths: " + str(list(task.imported_object_paths)))
    asset = unreal.EditorAssetLibrary.load_asset(DEST + "/" + DEST_NAME)
    log("Asset: " + str(asset))
    if asset is not None:
        try:
            log("length=" + str(asset.get_play_length()))
        except Exception as exc:
            log("length unavailable: " + str(exc))
    log("ATTACK_IMPORT_DONE")


main()
