"""Create the two tiny code-only materials used by the white sky platform."""

import unreal


DEST = "/Game/NWS/Story"
MEL = unreal.MaterialEditingLibrary
ASSET_TOOLS = unreal.AssetToolsHelpers.get_asset_tools()


def log(message):
    unreal.log("[NWS] " + str(message))


def make_material(name, color, roughness, emissive, unlit=False):
    path = DEST + "/" + name
    if unreal.EditorAssetLibrary.does_asset_exist(path):
        mat = unreal.EditorAssetLibrary.load_asset(path)
        log("material already exists: " + name)
        return mat
    mat = ASSET_TOOLS.create_asset(name, DEST, unreal.Material, unreal.MaterialFactoryNew())
    if mat is None:
        log("could not create material: " + name)
        return None
    base = MEL.create_material_expression(mat, unreal.MaterialExpressionConstant3Vector, -320, -50)
    base.set_editor_property("constant", unreal.LinearColor(color[0], color[1], color[2], 1.0))
    if unlit:
        mat.set_editor_property("shading_model", unreal.MaterialShadingModel.MSM_UNLIT)
        MEL.connect_material_property(base, "", unreal.MaterialProperty.MP_EMISSIVE_COLOR)
    else:
        MEL.connect_material_property(base, "", unreal.MaterialProperty.MP_BASE_COLOR)
        rough = MEL.create_material_expression(mat, unreal.MaterialExpressionConstant, -320, 110)
        rough.set_editor_property("r", roughness)
        MEL.connect_material_property(rough, "", unreal.MaterialProperty.MP_ROUGHNESS)
        if emissive > 0.0:
            glow = MEL.create_material_expression(mat, unreal.MaterialExpressionConstant3Vector, -320, 220)
            glow.set_editor_property("constant", unreal.LinearColor(
                color[0] * emissive, color[1] * emissive, color[2] * emissive, 1.0))
            MEL.connect_material_property(glow, "", unreal.MaterialProperty.MP_EMISSIVE_COLOR)
    MEL.recompile_material(mat)
    unreal.EditorAssetLibrary.save_loaded_asset(mat)
    log("created material: " + name)
    return mat


make_material("M_StoryWhite", (0.92, 0.93, 0.95), 0.38, 0.045, False)
make_material("M_StoryCloud", (0.88, 0.92, 0.98), 1.0, 0.35, False)
make_material("M_StoryMist", (0.80, 0.87, 0.97), 1.0, 0.55, True)
log("STORY_MATERIALS_DONE")
