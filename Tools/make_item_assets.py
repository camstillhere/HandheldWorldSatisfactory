"""Imports the inventory icon and builds the belt mesh (the Singularity Cell mesh re-skinned as a festive ball)."""
import unreal

ROOT = "/HandheldWorld/Item"
ICON_PNG = "Tools/out/icon.png"
SRC_MESH = "/Game/FactoryGame/Resource/Parts/SingularityCell/Mesh/SM_SingularityCell_01"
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

# Skin: festive metal ball from the base material
mat_path = f"{ROOT}/MI_HandheldWorldBall"
if lib.does_asset_exist(mat_path):
    lib.delete_asset(mat_path)
mi = tools.create_asset("MI_HandheldWorldBall", ROOT, unreal.MaterialInstanceConstant, unreal.MaterialInstanceConstantFactoryNew())
mi.set_editor_property("parent", unreal.load_asset("/HandheldWorld/Materials/M_MiniBase"))
mel = unreal.MaterialEditingLibrary
mel.set_material_instance_vector_parameter_value(mi, "BaseColor", unreal.LinearColor(0.7, 0.05, 0.05, 1.0))
mel.set_material_instance_vector_parameter_value(mi, "EtchColor", unreal.LinearColor(0.95, 0.68, 0.15, 1.0))
mel.set_material_instance_scalar_parameter_value(mi, "EtchAmount", 1.0)
mel.set_material_instance_scalar_parameter_value(mi, "Metal", 0.8)
mel.set_material_instance_scalar_parameter_value(mi, "TilesU", 12.0)
mel.set_material_instance_scalar_parameter_value(mi, "TilesV", 6.0)
lib.save_loaded_asset(mi)

# Mesh: copy of the Singularity Cell with the new skin on every slot
mesh_path = f"{ROOT}/SM_HandheldWorldBall"
if lib.does_asset_exist(mesh_path):
    lib.delete_asset(mesh_path)
lib.duplicate_asset(SRC_MESH, mesh_path)
mesh = unreal.load_asset(mesh_path)
if mesh:
    for i in range(len(mesh.get_editor_property("static_materials"))):
        mesh.set_material(i, mi)
    lib.save_loaded_asset(mesh)
unreal.log(f"MAKE_ITEM_ASSETS mesh: {mesh} slots={len(mesh.get_editor_property('static_materials')) if mesh else 0}")
unreal.log("MAKE_ITEM_ASSETS_DONE")
