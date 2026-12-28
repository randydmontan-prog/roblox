"""Runs when the editor opens the project: builds the assets once, if they are missing."""
import unreal

_handle = None


def _when_ready(_delta):
    global _handle
    if unreal.AssetRegistryHelpers.get_asset_registry().is_loading_assets():
        return
    unreal.unregister_slate_post_tick_callback(_handle)
    if not unreal.EditorAssetLibrary.does_asset_exist("/Game/Generated/Meshes/SM_Map2_Terrain"):
        import apex_build_materials
        apex_build_materials.run()


if not unreal.SystemLibrary.get_command_line().lower().count("-run="):
    _handle = unreal.register_slate_post_tick_callback(_when_ready)
