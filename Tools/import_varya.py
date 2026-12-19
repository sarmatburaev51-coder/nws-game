"""Import the rigged SK_Varya.fbx (mesh + Idle/Walk) into /Game/NWS/Characters/Varya."""

import os

import unreal


DEST = "/Game/NWS/Characters/Varya"
DEST_NAME = "SK_Varya"
SOURCE = os.path.abspath(os.path.join(os.path.dirname(__file__), "..", "Saved", "varya_work", "SK_Varya.fbx"))


def log(message):
    unreal.log("[NWS] " + str(message))


def main():
    log("Varya import started: " + SOURCE)
    unreal.EditorAssetLibrary.make_directory(DEST)
    task = unreal.AssetImportTask()
    task.filename = SOURCE
    task.destination_path = DEST
    task.destination_name = DEST_NAME
    task.automated = True
    task.replace_existing = True
    task.save = True

    options = unreal.FbxImportUI()
    options.import_mesh = True
    options.import_as_skeletal = True
    options.import_animations = True
    options.import_materials = True
    options.import_textures = True
    options.mesh_type_to_import = unreal.FBXImportType.FBXIT_SKELETAL_MESH
    options.automated_import_should_detect_type = False
    task.options = options

    unreal.AssetToolsHelpers.get_asset_tools().import_asset_tasks([task])
    log("Imported paths:")
    for path in task.imported_object_paths:
        log("  " + str(path))
    for path in task.imported_object_paths:
        asset = unreal.EditorAssetLibrary.load_asset(str(path))
        log("  %s -> %s" % (path, asset.get_class().get_name() if asset else "None"))
        if isinstance(asset, unreal.AnimSequence):
            log("     length=" + str(asset.get_play_length()))
    log("VARYA_IMPORT_DONE")


main()
