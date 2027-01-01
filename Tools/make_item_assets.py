"""Imports the inventory icon."""
import os
import unreal

ROOT = "/ficsmas_snow_globe_handheld_map/Item"
ICON_PNG = os.path.normpath(os.path.join(os.path.dirname(os.path.abspath(__file__)), "..", "docs", "icon.png"))
tools = unreal.AssetToolsHelpers.get_asset_tools()
lib = unreal.EditorAssetLibrary

if not lib.does_directory_exist(ROOT):
    lib.make_directory(ROOT)

# Icon
task = unreal.AssetImportTask()
task.set_editor_property("filename", ICON_PNG)
task.set_editor_property("destination_path", ROOT)
task.set_editor_property("destination_name", "IconDesc_HandheldWorld_256")
task.set_editor_property("replace_existing", True)
task.set_editor_property("automated", True)
task.set_editor_property("save", True)
tools.import_asset_tasks([task])
icon = unreal.load_asset(f"{ROOT}/IconDesc_HandheldWorld_256")
if icon:
    icon.set_editor_property("lod_group", unreal.TextureGroup.TEXTUREGROUP_UI)
    icon.set_editor_property("never_stream", True)
    lib.save_loaded_asset(icon)
unreal.log(f"MAKE_ITEM_ASSETS icon: {icon}")

unreal.log("MAKE_ITEM_ASSETS_DONE")
