"""Materials for the taiga behind the school and the 3D Slender Man."""

import unreal


DEST = "/Game/NWS/Story"
MEL = unreal.MaterialEditingLibrary
ASSET_TOOLS = unreal.AssetToolsHelpers.get_asset_tools()


def log(message):
    unreal.log("[NWS] " + str(message))


def to_linear(channel):
    return channel / 12.92 if channel <= 0.04045 else ((channel + 0.055) / 1.055) ** 2.4


def make_forest_material(name, srgb, roughness, emissive=0.0, metallic=0.0):
    path = DEST + "/" + name
    if unreal.EditorAssetLibrary.does_asset_exist(path):
        unreal.EditorAssetLibrary.delete_asset(path)
    mat = ASSET_TOOLS.create_asset(name, DEST, unreal.Material, unreal.MaterialFactoryNew())
    if mat is None:
        log("could not create material: " + name)
        return
    linear = tuple(to_linear(c) for c in srgb)
    base = MEL.create_material_expression(mat, unreal.MaterialExpressionConstant3Vector, -320, -50)
    base.set_editor_property("constant", unreal.LinearColor(linear[0], linear[1], linear[2], 1.0))
    MEL.connect_material_property(base, "", unreal.MaterialProperty.MP_BASE_COLOR)
    rough = MEL.create_material_expression(mat, unreal.MaterialExpressionConstant, -320, 110)
    rough.set_editor_property("r", float(roughness))
    MEL.connect_material_property(rough, "", unreal.MaterialProperty.MP_ROUGHNESS)
    if metallic > 0.0:
        metal = MEL.create_material_expression(mat, unreal.MaterialExpressionConstant, -320, 210)
        metal.set_editor_property("r", float(metallic))
        MEL.connect_material_property(metal, "", unreal.MaterialProperty.MP_METALLIC)
    if emissive > 0.0:
        glow = MEL.create_material_expression(mat, unreal.MaterialExpressionConstant3Vector, -320, 300)
        glow.set_editor_property("constant", unreal.LinearColor(linear[0] * emissive, linear[1] * emissive, linear[2] * emissive, 1.0))
        MEL.connect_material_property(glow, "", unreal.MaterialProperty.MP_EMISSIVE_COLOR)
    # Instanced trunks, needles, stones and mossy patches need the ISM usage flag.
    try:
        MEL.set_material_usage(mat, unreal.MaterialUsage.MATUSAGE_INSTANCED_STATIC_MESHES)
    except Exception as exc:
        log("could not set ISM usage on " + name + ": " + str(exc))
    MEL.recompile_material(mat)
    unreal.EditorAssetLibrary.save_loaded_asset(mat)
    log("created forest material: " + name)


make_forest_material("M_StoryForestGround", (0.12, 0.16, 0.09), 0.97)
make_forest_material("M_StoryForestGroundDark", (0.075, 0.095, 0.060), 0.98)
make_forest_material("M_StoryForestBark", (0.10, 0.075, 0.055), 0.94)
make_forest_material("M_StoryForestBirch", (0.52, 0.49, 0.41), 0.91)
make_forest_material("M_StoryForestPineDark", (0.024, 0.060, 0.043), 0.93)
make_forest_material("M_StoryForestPineLight", (0.048, 0.105, 0.062), 0.93)
make_forest_material("M_StoryForestShrub", (0.050, 0.082, 0.048), 0.94)
make_forest_material("M_StoryForestRock", (0.27, 0.27, 0.24), 0.95)
make_forest_material("M_StoryForestFence", (0.055, 0.060, 0.062), 0.58, metallic=0.55)
make_forest_material("M_StorySlenderSuit", (0.014, 0.014, 0.017), 0.88)
make_forest_material("M_StorySlenderShirt", (0.78, 0.79, 0.81), 0.72, emissive=0.035)
make_forest_material("M_StorySlenderWhite", (0.93, 0.92, 0.88), 0.62, emissive=0.14)
make_forest_material("M_StorySlenderTie", (0.016, 0.016, 0.020), 0.8)
log("FOREST_MATERIALS_DONE")
