"""
NWS editor asset bootstrap.

Run with the Unreal Editor Python commandlet:

  UnrealEditor-Cmd.exe NWS.uproject -run=pythonscript -script=Tools/build_assets.py -unattended -nopause

Optional environment variable NWS_STEP:
  maps      - only create /Game/NWS/Maps/L_MainMenu and L_Gameplay
  materials - only create /Game/NWS/Materials/M_NWS_*
  all       - both (default)
"""

import os

import unreal


MAP_DIR = "/Game/NWS/Maps"
MAT_DIR = "/Game/NWS/Materials"
STEP = os.environ.get("NWS_STEP", "all").lower()


def log(message):
    unreal.log("[NWS] " + str(message))


def warn(message):
    unreal.log_warning("[NWS] " + str(message))


def asset_exists(path):
    return unreal.EditorAssetLibrary.does_asset_exist(path)


def create_level(asset_path, player_start=None):
    """Create a blank level and optionally place a PlayerStart in it.

    Existing maps are left untouched. To regenerate one, delete its .umap file
    from Content/NWS/Maps first and run this script again.
    """
    if asset_exists(asset_path):
        log("Level already exists, skipping: " + asset_path)
        return True

    created = False

    try:
        level_editor = unreal.get_editor_subsystem(unreal.LevelEditorSubsystem)
        if level_editor is not None:
            created = bool(level_editor.new_level(asset_path))
            log("LevelEditorSubsystem.new_level({}) -> {}".format(asset_path, created))
    except Exception as exc:  # noqa: BLE001 - commandlet API differs between builds
        warn("LevelEditorSubsystem.new_level failed: {}".format(exc))

    if not created:
        try:
            world = unreal.EditorLoadingAndSavingUtils.new_blank_map(False)
            created = bool(unreal.EditorLoadingAndSavingUtils.save_map(world, asset_path))
            log("EditorLoadingAndSavingUtils.save_map({}) -> {}".format(asset_path, created))
        except Exception as exc:  # noqa: BLE001
            warn("new_blank_map/save_map failed: {}".format(exc))

    if not created:
        warn("Could not create level: " + asset_path)
        return False

    if player_start is not None:
        x, y, z, yaw = player_start
        location = unreal.Vector(x, y, z)
        rotation = unreal.Rotator(roll=0.0, pitch=0.0, yaw=yaw)
        start = None
        try:
            actor_subsystem = unreal.get_editor_subsystem(unreal.EditorActorSubsystem)
            if actor_subsystem is not None:
                start = actor_subsystem.spawn_actor_from_class(unreal.PlayerStart, location, rotation)
        except Exception as exc:  # noqa: BLE001
            warn("EditorActorSubsystem.spawn_actor_from_class failed: {}".format(exc))

        if start is None:
            try:
                start = unreal.EditorLevelLibrary.spawn_actor_from_class(
                    unreal.PlayerStart, location, rotation
                )
            except Exception as exc:  # noqa: BLE001
                warn("EditorLevelLibrary.spawn_actor_from_class failed: {}".format(exc))

        if start is not None:
            try:
                start.set_actor_label("NWS_PlayerStart")
            except Exception as exc:  # noqa: BLE001
                warn("set_actor_label failed: {}".format(exc))
            log("Placed PlayerStart at ({}, {}, {}), yaw {}".format(x, y, z, yaw))
        else:
            warn("PlayerStart was not spawned in " + asset_path)

    try:
        editor_world = None
        try:
            editor_subsystem = unreal.get_editor_subsystem(unreal.UnrealEditorSubsystem)
            if editor_subsystem is not None:
                editor_world = editor_subsystem.get_editor_world()
        except Exception as exc:  # noqa: BLE001
            warn("UnrealEditorSubsystem.get_editor_world failed: {}".format(exc))
        if editor_world is None:
            editor_world = unreal.EditorLevelLibrary.get_editor_world()
        saved = bool(unreal.EditorLoadingAndSavingUtils.save_map(editor_world, asset_path))
        log("save_map({}) -> {}".format(asset_path, saved))
    except Exception as exc:  # noqa: BLE001
        warn("Could not save current level through EditorLoadingAndSavingUtils: {}".format(exc))

    try:
        level_editor = unreal.get_editor_subsystem(unreal.LevelEditorSubsystem)
        if level_editor is not None:
            level_editor.save_current_level()
    except Exception as exc:  # noqa: BLE001
        warn("LevelEditorSubsystem.save_current_level failed: {}".format(exc))

    return asset_exists(asset_path)


def build_maps():
    unreal.EditorAssetLibrary.make_directory(MAP_DIR)

    # L_MainMenu is a pure black slate backdrop, so it can stay an empty level.
    create_level(MAP_DIR + "/L_MainMenu")

    # L_Gameplay only needs a PlayerStart: the arena is built at runtime by ANWSGameMode.
    create_level(MAP_DIR + "/L_Gameplay", player_start=(-1500.0, -500.0, 110.0, 0.0))


def _constant3(material, value, x, y):
    expression = unreal.MaterialEditingLibrary.create_material_expression(
        material, unreal.MaterialExpressionConstant3Vector, x, y
    )
    expression.set_editor_property(
        "constant", unreal.LinearColor(value[0], value[1], value[2], 1.0)
    )
    return expression


def _constant1(material, value, x, y):
    expression = unreal.MaterialEditingLibrary.create_material_expression(
        material, unreal.MaterialExpressionConstant, x, y
    )
    expression.set_editor_property("r", float(value))
    return expression


def create_material(name, base_color, roughness, metallic=0.0, emissive=None):
    asset_path = MAT_DIR + "/" + name
    if asset_exists(asset_path):
        log("Material already exists, skipping: " + asset_path)
        return True

    asset_tools = unreal.AssetToolsHelpers.get_asset_tools()
    material = asset_tools.create_asset(
        name, MAT_DIR, unreal.Material, unreal.MaterialFactoryNew()
    )
    if material is None:
        warn("Could not create material: " + name)
        return False

    mel = unreal.MaterialEditingLibrary
    base = _constant3(material, base_color, -380, 0)
    mel.connect_material_property(base, "", unreal.MaterialProperty.MP_BASE_COLOR)

    rough = _constant1(material, roughness, -380, 180)
    mel.connect_material_property(rough, "", unreal.MaterialProperty.MP_ROUGHNESS)

    metal = _constant1(material, metallic, -380, 300)
    mel.connect_material_property(metal, "", unreal.MaterialProperty.MP_METALLIC)

    if emissive is not None:
        emission = _constant3(material, emissive, -380, -240)
        mel.connect_material_property(emission, "", unreal.MaterialProperty.MP_EMISSIVE_COLOR)

    mel.recompile_material(material)
    saved = unreal.EditorAssetLibrary.save_loaded_asset(material)
    log("Material {} created, saved={}".format(asset_path, saved))
    return asset_exists(asset_path)


def build_materials():
    unreal.EditorAssetLibrary.make_directory(MAT_DIR)

    # Colours are linear. Emissive values are deliberately above 1 for bloom.
    create_material(
        "M_NWS_Asphalt",
        base_color=(0.025, 0.026, 0.030),
        roughness=0.93,
        metallic=0.0,
    )
    create_material(
        "M_NWS_Concrete",
        base_color=(0.16, 0.16, 0.17),
        roughness=0.88,
        metallic=0.0,
    )
    create_material(
        "M_NWS_DarkMetal",
        base_color=(0.030, 0.036, 0.045),
        roughness=0.52,
        metallic=0.72,
    )
    create_material(
        "M_NWS_Rust",
        base_color=(0.17, 0.060, 0.028),
        roughness=0.86,
        metallic=0.12,
    )
    create_material(
        "M_NWS_Wood",
        base_color=(0.135, 0.085, 0.040),
        roughness=0.82,
        metallic=0.0,
    )
    create_material(
        "M_NWS_RedGlow",
        base_color=(0.06, 0.004, 0.003),
        roughness=0.35,
        metallic=0.0,
        emissive=(7.5, 0.22, 0.10),
    )
    create_material(
        "M_NWS_ColdGlow",
        base_color=(0.01, 0.02, 0.018),
        roughness=0.35,
        metallic=0.0,
        emissive=(0.55, 1.35, 1.05),
    )


def main():
    log("Asset bootstrap started (step={}).".format(STEP))
    if STEP in ("all", "maps"):
        build_maps()
    if STEP in ("all", "materials"):
        build_materials()
    log("Asset bootstrap finished.")


main()
