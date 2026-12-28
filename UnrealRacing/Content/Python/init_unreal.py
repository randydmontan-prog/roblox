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


_command = unreal.SystemLibrary.get_command_line().lower()
if "-run=" not in _command and "-executepythonscript" not in _command and "-game" not in _command:
    _handle = unreal.register_slate_post_tick_callback(_when_ready)
