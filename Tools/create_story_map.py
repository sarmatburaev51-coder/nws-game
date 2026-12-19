"""Create the empty story map (all chapter I geometry is spawned by its game mode)."""

import unreal


MAP_PATH = "/Game/NWS/Maps/L_StoryChapter1"


def log(message):
    unreal.log("[NWS] " + str(message))


if unreal.EditorAssetLibrary.does_asset_exist(MAP_PATH):
    log("story map already exists: " + MAP_PATH)
else:
    world = unreal.EditorLoadingAndSavingUtils.new_blank_map(False)
    log("new_blank_map -> " + str(world))
    if world is not None:
        try:
            world_settings = world.get_world_settings()
            game_mode_class = unreal.load_class(None, "/Script/NWS.NWSStoryGameMode")
            log("story game mode class -> " + str(game_mode_class))
            if game_mode_class:
                world_settings.set_editor_property("default_game_mode", game_mode_class)
                log("default_game_mode set")
        except Exception as exc:
            log("could not set default_game_mode: " + str(exc))
        saved = unreal.EditorLoadingAndSavingUtils.save_map(world, MAP_PATH)
        log("save_map -> " + str(saved))
log("STORY_MAP_DONE")
