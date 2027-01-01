"""Creates the Blueprint item class (so the conveyor system finds it) for the snow globe."""
import unreal

ROOT = "/ficsmas_snow_globe_handheld_map/Item"
lib = unreal.EditorAssetLibrary
tools = unreal.AssetToolsHelpers.get_asset_tools()

bp_path = f"{ROOT}/Desc_HandheldWorld"
if lib.does_asset_exist(bp_path):
    lib.delete_asset(bp_path)
factory = unreal.BlueprintFactory()
factory.set_editor_property("parent_class", unreal.HandheldDescriptor)
bp = tools.create_asset("Desc_HandheldWorld", ROOT, unreal.Blueprint, factory)
lib.save_loaded_asset(bp)
unreal.log_warning(f"MAKE_CONTENT bp={bp}")
unreal.log("MAKE_CONTENT_DONE")
