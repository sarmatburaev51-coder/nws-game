"""Import the Fab 'Mobile Trees Model' (Tree Master, CC-BY) and build its two materials.

Run with UnrealEditor-Cmd, then run finalize_fab_tree_materials.py in a second commandlet
(the saved textures must be on disk before the final tinted materials can compile):
  UnrealEditor-Cmd.exe NWS.uproject -AllowCommandletRendering -run=pythonscript
      -script=Tools/import_fab_mobile_trees.py -unattended -nosplash -nopause -abslog=Saved/Logs/ImportFabTrees.log
"""

import os

import unreal


DEST = "/Game/NWS/Story/FabTrees"
ROOT = os.path.abspath(os.path.join(os.path.dirname(__file__), ".."))
SOURCE_ROOT = os.path.join(ROOT, "Tools", "SourceUI", "FabTrees", "MobileTreesModel")
MEL = unreal.MaterialEditingLibrary
ASSET_TOOLS = unreal.AssetToolsHelpers.get_asset_tools()


def log(message):
    unreal.log("[NWS] " + str(message))


def import_texture(filename, name):
    task = unreal.AssetImportTask()
    task.filename = filename
    task.destination_path = DEST
    task.destination_name = name
    task.automated = True
    task.replace_existing = True
    task.save = True
    task.factory = unreal.TextureFactory()
    ASSET_TOOLS.import_asset_tasks([task])
    tex = unreal.EditorAssetLibrary.load_asset(DEST + "/" + name)
    log("texture %s -> %s" % (name, tex))
    return tex


def make_textured_material(name, base_texture, base_output, normal_texture=None, masked=False):
    path = DEST + "/" + name
    if unreal.EditorAssetLibrary.does_asset_exist(path):
        unreal.EditorAssetLibrary.delete_asset(path)
    mat = ASSET_TOOLS.create_asset(name, DEST, unreal.Material, unreal.MaterialFactoryNew())
    if mat is None:
        log("FAILED to create material " + name)
        return None
    if masked:
        mat.set_editor_property("blend_mode", unreal.BlendMode.BLEND_MASKED)
        mat.set_editor_property("two_sided", True)
        mat.set_editor_property("opacity_mask_clip_value", 0.33)
    sample = MEL.create_material_expression(mat, unreal.MaterialExpressionTextureSample, -470, -90)
    sample.set_editor_property("texture", base_texture)
    try:
        sample.set_editor_property("sampler_type", unreal.MaterialSamplerType.SAMPLERTYPE_COLOR)
    except Exception as exc:
        log("sampler_type warning: " + str(exc))
    MEL.connect_material_property(sample, base_output, unreal.MaterialProperty.MP_BASE_COLOR)
    if masked:
        try:
            MEL.connect_material_property(sample, "A", unreal.MaterialProperty.MP_OPACITY_MASK)
        except Exception as exc:
            log("opacity link warning: " + str(exc))
    rough = MEL.create_material_expression(mat, unreal.MaterialExpressionConstant, -300, 170)
    rough.set_editor_property("r", 0.72 if masked else 0.86)
    MEL.connect_material_property(rough, "", unreal.MaterialProperty.MP_ROUGHNESS)
    spec = MEL.create_material_expression(mat, unreal.MaterialExpressionConstant, -300, 260)
    spec.set_editor_property("r", 0.25)
    MEL.connect_material_property(spec, "", unreal.MaterialProperty.MP_SPECULAR)
    if normal_texture is not None:
        normal_sample = MEL.create_material_expression(mat, unreal.MaterialExpressionTextureSample, -580, 360)
        normal_sample.set_editor_property("texture", normal_texture)
        try:
            normal_sample.set_editor_property("sampler_type", unreal.MaterialSamplerType.SAMPLERTYPE_NORMAL)
        except Exception as exc:
            log("normal sampler warning: " + str(exc))
        try:
            MEL.connect_material_property(normal_sample, "RGB", unreal.MaterialProperty.MP_NORMAL)
        except Exception as exc:
            log("normal link warning: " + str(exc))
    try:
        MEL.set_material_usage(mat, unreal.MaterialUsage.MATUSAGE_INSTANCED_STATIC_MESHES)
    except Exception as exc:
        log("ISM usage warning: " + str(exc))
    MEL.recompile_material(mat)
    unreal.EditorAssetLibrary.save_loaded_asset(mat)
    log("made material %s masked=%s" % (name, masked))
    return mat


def main():
    log("Fab Mobile Trees import started")
    textures_dir = os.path.join(SOURCE_ROOT, "Textures")
    leaf = import_texture(os.path.join(textures_dir, "T_Mobile_Trees_Leaf.TGA"), "T_FabMobileTrees_Leaf")
    trunk = import_texture(os.path.join(textures_dir, "T_Mobile_Trees_Trunk.TGA"), "T_FabMobileTrees_Trunk")
    normal = import_texture(os.path.join(textures_dir, "T_Mobile_Trees_Trunk_normal.TGA"), "T_FabMobileTrees_TrunkNormal")
    for tex, srgb, comp in (
        (leaf, True, unreal.TextureCompressionSettings.TC_DEFAULT),
        (trunk, True, unreal.TextureCompressionSettings.TC_DEFAULT),
        (normal, False, unreal.TextureCompressionSettings.TC_NORMALMAP),
    ):
        if tex is not None:
            try:
                tex.set_editor_property("srgb", srgb)
                tex.set_editor_property("compression_settings", comp)
                unreal.EditorAssetLibrary.save_loaded_asset(tex)
            except Exception as exc:
                log("texture setting warning: " + str(exc))

    leaf_mat = make_textured_material("M_FabMobileTrees_Leaf", leaf, "RGB", masked=True)
    trunk_mat = make_textured_material("M_FabMobileTrees_Trunk", trunk, "RGB", normal_texture=normal, masked=False)

    task = unreal.AssetImportTask()
    task.filename = os.path.join(SOURCE_ROOT, "Model", "SM_Mobile_Trees.fbx")
    task.destination_path = DEST
    task.destination_name = "SM_FabMobileTree"
    task.automated = True
    task.replace_existing = True
    task.save = True
    options = unreal.FbxImportUI()
    options.import_mesh = True
    options.import_as_skeletal = False
    options.import_materials = False
    options.import_textures = False
    options.import_animations = False
    options.automated_import_should_detect_type = False
    options.mesh_type_to_import = unreal.FBXImportType.FBXIT_STATIC_MESH
    data = options.static_mesh_import_data
    data.combine_meshes = True
    data.auto_generate_collision = True
    data.generate_lightmap_u_vs = False
    task.options = options
    ASSET_TOOLS.import_asset_tasks([task])
    log("FBX imported paths: " + str(list(task.imported_object_paths)))

    mesh = unreal.EditorAssetLibrary.load_asset(DEST + "/SM_FabMobileTree")
    if mesh is None:
        log("FAILED to load SM_FabMobileTree")
        return
    try:
        bounds = mesh.get_bounds()
        log("MESH BOUNDS origin=%s extent=%s" % (bounds.origin, bounds.box_extent))
    except Exception as exc:
        log("bounds warning: " + str(exc))
    try:
        mats = mesh.get_editor_property("static_materials")
        log("MATERIAL SLOTS before: " + str([(str(m.get_editor_property("material_slot_name")), str(m.get_editor_property("material_interface"))) for m in mats]))
        for i, slot in enumerate(mats):
            slot_name = str(slot.get_editor_property("material_slot_name")).lower()
            if "leaf" in slot_name or "leave" in slot_name:
                chosen = leaf_mat
            elif "trunk" in slot_name or "bark" in slot_name:
                chosen = trunk_mat
            else:
                chosen = leaf_mat if i == 0 else trunk_mat
            if chosen is not None:
                try:
                    slot.set_editor_property("material_interface", chosen)
                    mats[i] = slot
                except Exception as exc:
                    log("slot set warning: " + str(exc))
                try:
                    mesh.set_material(i, chosen)
                except Exception as exc:
                    log("set_material info: " + str(exc))
        try:
            mesh.set_editor_property("static_materials", mats)
        except Exception as exc:
            log("static_materials set warning: " + str(exc))
        log("MATERIAL SLOTS after: " + str([(str(m.get_editor_property("material_slot_name")), str(m.get_editor_property("material_interface"))) for m in mesh.get_editor_property("static_materials")]))
    except Exception as exc:
        log("material assignment warning: " + str(exc))
    try:
        log("MESH sections LOD0=%s vertices=%s triangles=%s" % (
            mesh.get_num_sections(0), mesh.get_num_vertices(0), mesh.get_num_triangles(0)))
    except Exception as exc:
        log("mesh stats warning: " + str(exc))
    unreal.EditorAssetLibrary.save_loaded_asset(mesh)
    log("FAB_TREES_IMPORT_DONE")


main()
