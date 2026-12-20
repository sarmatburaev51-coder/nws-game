"""Create the empty forest level used after the school cutscene."""

import unreal


MAP_PATH = "/Game/NWS/Maps/L_StoryForest"


def log(message):
    unreal.log("[NWS] " + str(message))


if unreal.EditorAssetLibrary.does_asset_exist(MAP_PATH):
    log("forest map already exists: " + MAP_PATH)
else:
    world = unreal.EditorLoadingAndSavingUtils.new_blank_map(False)
    if world is not None:
        try:
            world.get_world_settings().set_editor_property(
                "default_game_mode", unreal.load_class(None, "/Script/NWS.NWSStoryGameMode"))
        except Exception as exc:
            log("could not set default_game_mode: " + str(exc))
        log("save_map -> " + str(unreal.EditorLoadingAndSavingUtils.save_map(world, MAP_PATH)))
log("FOREST_MAP_DONE")
