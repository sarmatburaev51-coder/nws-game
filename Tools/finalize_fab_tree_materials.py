"""Build the tinted foliage/bark materials for the imported Fab Mobile Trees Model.

Run after import_fab_mobile_trees.py (the texture assets must already be saved on disk):
  UnrealEditor-Cmd.exe NWS.uproject -AllowCommandletRendering -run=pythonscript
      -script=Tools/finalize_fab_tree_materials.py -unattended -nosplash -nopause -abslog=Saved/Logs/FinalizeFabMaterials.log
"""

import unreal


DEST = "/Game/NWS/Story/FabTrees"
MEL = unreal.MaterialEditingLibrary
AT = unreal.AssetToolsHelpers.get_asset_tools()


def log(s):
    unreal.log("[NWS] " + str(s))


def load(n):
    return unreal.EditorAssetLibrary.load_asset(DEST + "/" + n)


def make(name, tex, tint, normal_tex=None, masked=False):
    path = DEST + "/" + name
    if unreal.EditorAssetLibrary.does_asset_exist(path):
        unreal.EditorAssetLibrary.delete_asset(path)
    mat = AT.create_asset(name, DEST, unreal.Material, unreal.MaterialFactoryNew())
    if mat is None:
        log("FAILED create " + name)
        return None
    if masked:
        mat.set_editor_property("blend_mode", unreal.BlendMode.BLEND_MASKED)
        mat.set_editor_property("two_sided", True)
        mat.set_editor_property("opacity_mask_clip_value", 0.33)
    sample = MEL.create_material_expression(mat, unreal.MaterialExpressionTextureSample, -560, -90)
    sample.set_editor_property("texture", tex)
    sample.set_editor_property("sampler_type", unreal.MaterialSamplerType.SAMPLERTYPE_COLOR)
    color = MEL.create_material_expression(mat, unreal.MaterialExpressionConstant3Vector, -540, 150)
    color.set_editor_property("constant", unreal.LinearColor(tint[0], tint[1], tint[2], 1.0))
    mul = MEL.create_material_expression(mat, unreal.MaterialExpressionMultiply, -250, -40)
    MEL.connect_material_expressions(sample, "RGB", mul, "A")
    MEL.connect_material_expressions(color, "", mul, "B")
    MEL.connect_material_property(mul, "", unreal.MaterialProperty.MP_BASE_COLOR)
    if masked:
        MEL.connect_material_property(sample, "A", unreal.MaterialProperty.MP_OPACITY_MASK)
    rough = MEL.create_material_expression(mat, unreal.MaterialExpressionConstant, -250, 170)
    rough.set_editor_property("r", 0.70 if masked else 0.86)
    MEL.connect_material_property(rough, "", unreal.MaterialProperty.MP_ROUGHNESS)
    spec = MEL.create_material_expression(mat, unreal.MaterialExpressionConstant, -250, 260)
    spec.set_editor_property("r", 0.18 if masked else 0.25)
    MEL.connect_material_property(spec, "", unreal.MaterialProperty.MP_SPECULAR)
    if normal_tex is not None:
        n = MEL.create_material_expression(mat, unreal.MaterialExpressionTextureSample, -600, 380)
        n.set_editor_property("texture", normal_tex)
        n.set_editor_property("sampler_type", unreal.MaterialSamplerType.SAMPLERTYPE_NORMAL)
        MEL.connect_material_property(n, "RGB", unreal.MaterialProperty.MP_NORMAL)
    try:
        MEL.set_material_usage(mat, unreal.MaterialUsage.MATUSAGE_INSTANCED_STATIC_MESHES)
    except Exception as exc:
        log("usage warn " + str(exc))
    try:
        MEL.recompile_material(mat)
    except Exception as exc:
        log("recompile error " + str(exc))
    unreal.EditorAssetLibrary.save_loaded_asset(mat)
    log("rebuilt " + name)
    return mat


leaf = load("T_FabMobileTrees_Leaf")
trunk = load("T_FabMobileTrees_Trunk")
normal = load("T_FabMobileTrees_TrunkNormal")
log("loaded leaf=%s trunk=%s normal=%s" % (leaf, trunk, normal))
# The supplied leaf photo is very bright yellow-green. Tint it to a deeper, damper forest
# green so the canopy does not blow out under the daytime sun; bark is toned down a little.
lm = make("M_FabMobileTrees_Leaf", leaf, (0.48, 0.66, 0.40), masked=True)
tm = make("M_FabMobileTrees_Trunk", trunk, (0.72, 0.71, 0.66), normal_tex=normal)
mesh = load("SM_FabMobileTree")
if mesh:
    mats = mesh.get_editor_property("static_materials")
    for i, slot in enumerate(mats):
        nm = str(slot.get_editor_property("material_slot_name")).lower()
        chosen = lm if ("leaf" in nm or "leave" in nm) else tm
        slot.set_editor_property("material_interface", chosen)
        mats[i] = slot
        try:
            mesh.set_material(i, chosen)
        except Exception as exc:
            log("setmat info " + str(exc))
    mesh.set_editor_property("static_materials", mats)
    unreal.EditorAssetLibrary.save_loaded_asset(mesh)
    log("slots now " + str([(str(m.get_editor_property("material_slot_name")), str(m.get_editor_property("material_interface"))) for m in mesh.get_editor_property("static_materials")]))
log("FAB_MATERIALS_FINALIZE_DONE")
