"""Import the supplied kitchen knife FBX as Sarmat's static weapon mesh.

Run with the Unreal Editor Python commandlet:
  UnrealEditor-Cmd.exe NWS.uproject -run=pythonscript -script=Tools/import_kitchen_knife.py -unattended -nosplash -nopause -abslog=Saved/Logs/ImportKnife.log
"""

import os

import unreal


DEST = "/Game/NWS/Characters/Sarmat"
DEST_NAME = "SM_KitchenKnife"
SOURCE = os.path.abspath(
    os.path.join(os.path.dirname(__file__), "..", "..", "kitchen-knife", "out", "kitchen_knife.fbx")
)


def log(message):
    unreal.log("[NWS] " + str(message))


def main():
    log("Knife import started: " + SOURCE)
    task = unreal.AssetImportTask()
    task.filename = SOURCE
    task.destination_path = DEST
    task.destination_name = DEST_NAME
    task.automated = True
    task.replace_existing = True
    task.save = True

    options = unreal.FbxImportUI()
    options.import_mesh = True
    options.import_as_skeletal = False
    options.import_materials = True
    options.import_textures = False
    options.import_animations = False
    options.mesh_type_to_import = unreal.FBXImportType.FBXIT_STATIC_MESH
    data = options.static_mesh_import_data
    data.combine_meshes = True
    data.auto_generate_collision = False
    data.generate_lightmap_u_vs = False
    task.options = options

    tools = unreal.AssetToolsHelpers.get_asset_tools()
    tools.import_asset_tasks([task])

    log("Imported paths: " + str(list(task.imported_object_paths)))
    asset = unreal.EditorAssetLibrary.load_asset(DEST + "/" + DEST_NAME)
    log("Asset: " + str(asset))
    if asset is not None:
        try:
            bounds = asset.get_bounds()
            log("Bounds origin=%s extent=%s" % (bounds.origin, bounds.box_extent))
        except Exception as exc:
            log("bounds unavailable: " + str(exc))
        try:
            materials = asset.get_editor_property("static_materials")
            log("Material slots: " + str([str(s.get_editor_property("material_interface")) for s in materials]))
        except Exception as exc:
            log("materials unavailable: " + str(exc))
    log("KNIFE_IMPORT_DONE")


main()
