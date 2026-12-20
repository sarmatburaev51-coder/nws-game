"""Create the empty house map used by the waking / neighbourhood part of chapter I."""

import unreal

MAP_PATH = "/Game/NWS/Maps/L_StoryHouse"


def log(message):
    unreal.log("[NWS] " + str(message))


if unreal.EditorAssetLibrary.does_asset_exist(MAP_PATH):
    log("house map already exists: " + MAP_PATH)
else:
    world = unreal.EditorLoadingAndSavingUtils.new_blank_map(False)
    if world is not None:
        try:
            world.get_world_settings().set_editor_property(
                "default_game_mode", unreal.load_class(None, "/Script/NWS.NWSStoryGameMode"))
        except Exception as exc:
            log("could not set default_game_mode: " + str(exc))
        log("save_map -> " + str(unreal.EditorLoadingAndSavingUtils.save_map(world, MAP_PATH)))
log("HOUSE_MAP_DONE")
