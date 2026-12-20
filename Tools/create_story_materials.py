"""Create the two tiny code-only materials used by the white sky platform."""

import unreal


DEST = "/Game/NWS/Story"
MEL = unreal.MaterialEditingLibrary
ASSET_TOOLS = unreal.AssetToolsHelpers.get_asset_tools()


def log(message):
    unreal.log("[NWS] " + str(message))


def make_material(name, color, roughness, emissive, unlit=False, metallic=0.0):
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
        if metallic > 0.0:
            metal = MEL.create_material_expression(mat, unreal.MaterialExpressionConstant, -320, 310)
            metal.set_editor_property("r", metallic)
            MEL.connect_material_property(metal, "", unreal.MaterialProperty.MP_METALLIC)
    MEL.recompile_material(mat)
    unreal.EditorAssetLibrary.save_loaded_asset(mat)
    log("created material: " + name)
    return mat


make_material("M_StoryWhite", (0.92, 0.93, 0.95), 0.38, 0.045, False)
make_material("M_StoryCloud", (0.88, 0.92, 0.98), 1.0, 0.35, False)
make_material("M_StoryMist", (0.80, 0.87, 0.97), 1.0, 0.55, True)

# House and neighbourhood palette.
def to_linear(channel):
    return channel / 12.92 if channel <= 0.04045 else ((channel + 0.055) / 1.055) ** 2.4


def make_house(name, color, roughness, emissive, unlit=False, metallic=0.0):
    # The palette below is authored in familiar sRGB values. Unreal constants
    # are linear, so convert and replace the earlier bright first-pass assets.
    path = DEST + "/" + name
    if unreal.EditorAssetLibrary.does_asset_exist(path):
        unreal.EditorAssetLibrary.delete_asset(path)
    linear = tuple(to_linear(c) for c in color)
    return make_material(name, linear, roughness, emissive, unlit, metallic)


make_house("M_StoryPlaster", (0.72, 0.70, 0.65), 0.85, 0.0, False)
make_house("M_StoryPlasterSage", (0.47, 0.55, 0.48), 0.85, 0.0, False)
make_house("M_StoryOak", (0.40, 0.29, 0.19), 0.50, 0.0, False)
make_house("M_StoryWalnut", (0.16, 0.085, 0.045), 0.45, 0.0, False)
make_house("M_StoryBirch", (0.62, 0.48, 0.32), 0.55, 0.0, False)
make_house("M_StoryTile", (0.67, 0.70, 0.72), 0.22, 0.0, False)
make_house("M_StoryCarpetBeige", (0.55, 0.48, 0.39), 1.0, 0.0, False)
make_house("M_StoryLinen", (0.82, 0.81, 0.77), 0.95, 0.0, False)
make_house("M_StoryDenim", (0.18, 0.26, 0.36), 0.95, 0.0, False)
make_house("M_StorySofa", (0.33, 0.35, 0.38), 0.95, 0.0, False)
make_house("M_StoryRose", (0.53, 0.30, 0.27), 0.95, 0.0, False)
make_house("M_StorySteel", (0.63, 0.65, 0.68), 0.28, 0.0, False, metallic=0.85)
make_house("M_StoryDarkMetal", (0.20, 0.22, 0.25), 0.38, 0.0, False, metallic=0.6)
make_house("M_StoryPlastic", (0.035, 0.038, 0.045), 0.40, 0.0, False)
make_house("M_StoryGlassWindow", (0.28, 0.45, 0.62), 0.08, 0.12, False, metallic=0.3)
make_house("M_StoryGrass", (0.12, 0.32, 0.10), 0.95, 0.0, False)
make_house("M_StoryAsphaltV2", (0.085, 0.09, 0.10), 0.90, 0.0, False)
make_house("M_StorySidewalk", (0.55, 0.55, 0.52), 0.85, 0.0, False)
make_house("M_StorySiding", (0.52, 0.48, 0.40), 0.65, 0.0, False)
make_house("M_StoryRoof", (0.10, 0.11, 0.13), 0.80, 0.0, False)
make_house("M_StoryGold", (0.66, 0.48, 0.16), 0.25, 0.0, False, metallic=0.9)
make_house("M_StoryLeather", (0.23, 0.13, 0.08), 0.50, 0.0, False)
make_house("M_StoryRug", (0.28, 0.055, 0.06), 0.95, 0.0, False)
make_house("M_StoryPlant", (0.07, 0.22, 0.055), 0.80, 0.0, False)
make_house("M_StoryCeramic", (0.84, 0.80, 0.72), 0.25, 0.0, False)
make_house("M_StoryPeach", (0.94, 0.72, 0.46), 0.85, 0.10, False)
make_house("M_StoryWarmBulb", (1.0, 0.82, 0.55), 0.5, 1.0, True)
make_house("M_StoryWater", (0.08, 0.34, 0.46), 0.05, 0.04, False, metallic=0.2)
make_house("M_StoryTerracotta", (0.50, 0.25, 0.13), 0.80, 0.0, False)
make_house("M_StoryBookRed", (0.40, 0.07, 0.08), 0.75, 0.0, False)
make_house("M_StoryBookBlue", (0.08, 0.18, 0.31), 0.75, 0.0, False)
make_house("M_StoryFruitOrange", (0.85, 0.32, 0.06), 0.65, 0.0, False)
make_house("M_StoryFruitGreen", (0.42, 0.60, 0.12), 0.55, 0.0, False)
make_house("M_StoryBread", (0.55, 0.32, 0.12), 0.85, 0.0, False)
make_house("M_StoryScreen", (0.035, 0.060, 0.090), 0.12, 0.01, False, metallic=0.2)
make_house("M_StoryButter", (0.95, 0.82, 0.48), 0.50, 0.0, False)


def make_mirror_material():
    name = "M_StoryMirror"
    path = DEST + "/" + name
    if unreal.EditorAssetLibrary.does_asset_exist(path):
        unreal.EditorAssetLibrary.delete_asset(path)
    mat = ASSET_TOOLS.create_asset(name, DEST, unreal.Material, unreal.MaterialFactoryNew())
    if mat is None:
        log("could not create mirror material")
        return
    # The planar capture camera sits behind the mirror, which is a normal
    # right-handed camera. Flip U so the rendered image matches a real mirror
    # instead of reading left-to-right like a window.
    uv = MEL.create_material_expression(mat, unreal.MaterialExpressionTextureCoordinate, -980, 40)
    neg = MEL.create_material_expression(mat, unreal.MaterialExpressionConstant2Vector, -980, 170)
    neg.set_editor_property("r", -1.0)
    neg.set_editor_property("g", 1.0)
    mul = MEL.create_material_expression(mat, unreal.MaterialExpressionMultiply, -740, 80)
    add = MEL.create_material_expression(mat, unreal.MaterialExpressionAdd, -560, 80)
    one = MEL.create_material_expression(mat, unreal.MaterialExpressionConstant2Vector, -740, 200)
    one.set_editor_property("r", 1.0)
    one.set_editor_property("g", 0.0)
    uv_mul = MEL.connect_material_expressions(uv, "", mul, "A")
    neg_mul = MEL.connect_material_expressions(neg, "", mul, "B")
    mul_add = MEL.connect_material_expressions(mul, "", add, "A")
    one_add = MEL.connect_material_expressions(one, "", add, "B")
    sample = MEL.create_material_expression(mat, unreal.MaterialExpressionTextureSampleParameter2D, -340, 0)
    sample.set_editor_property("parameter_name", "MirrorTexture")
    add_uv = MEL.connect_material_expressions(add, "", sample, "UVs")
    log("mirror UV links: %s %s %s %s %s" % (uv_mul, neg_mul, mul_add, one_add, add_uv))
    mat.set_editor_property("shading_model", unreal.MaterialShadingModel.MSM_UNLIT)
    MEL.connect_material_property(sample, "RGB", unreal.MaterialProperty.MP_EMISSIVE_COLOR)
    MEL.recompile_material(mat)
    unreal.EditorAssetLibrary.save_loaded_asset(mat)
    log("created mirror material (horizontally corrected)")


make_mirror_material()
log("STORY_MATERIALS_DONE")
