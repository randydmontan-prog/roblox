"""Runs when the editor opens the project: builds the assets once, if they are missing or out of date."""
import unreal

_handle = None


def _when_ready(_delta):
    global _handle
    if unreal.AssetRegistryHelpers.get_asset_registry().is_loading_assets():
        return
    unreal.unregister_slate_post_tick_callback(_handle)
    import apex_build_materials
    if not apex_build_materials.up_to_date():
        apex_build_materials.run()


_command = unreal.SystemLibrary.get_command_line().lower()
if "-run=" not in _command and "-executepythonscript" not in _command and "-game" not in _command:
    _handle = unreal.register_slate_post_tick_callback(_when_ready)
