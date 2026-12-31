"""Creates the Blueprint item class (so the conveyor system finds it) and the ADA message for the snow globe unlock."""
import unreal

ROOT = "/HandheldWorld/Item"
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

dep_cls = unreal.load_class(None, "/Game/FactoryGame/AvailabilityDependencies/BP_SchematicPurchasedDependency.BP_SchematicPurchasedDependency_C")
sender = unreal.load_class(None, "/Game/FactoryGame/Interface/UI/Message/Sender/Sender_ADA_Ficsmas.Sender_ADA_Ficsmas_C")
unreal.log_warning(f"MAKE_CONTENT dep={dep_cls} sender={sender}")

MSG_ROOT = "/HandheldWorld/Message"
if not lib.does_directory_exist(MSG_ROOT):
    lib.make_directory(MSG_ROOT)
mf = unreal.DataAssetFactory()
mf.set_editor_property("data_asset_class", unreal.FGMessage)
def make_message(name, lines, trigger_delay):
    path = f"{MSG_ROOT}/{name}"
    if lib.does_asset_exist(path):
        lib.delete_asset(path)
    m = tools.create_asset(name, MSG_ROOT, unreal.FGMessage, mf)
    m.set_message(" ".join(l for _, l in lines))
    m.set_subtitles([unreal.MessageSubtitle(subtitle=t, sender_class=sender, time_stamp=ts) for ts, t in lines])
    m.set_editor_property("m_priority", 1.0)
    m.set_editor_property("m_trigger_delay", trigger_delay)
    m.set_editor_property("m_can_be_queued", True)
    return m


first = make_message("MSG_HandheldWorld_Unlock", [
    (0.0, "Congratulations, Pioneer. You have completed the FICSMAS research tree. I have checked your factory against the naughty and nice list. Twice."),
    (8.0, "Results: nice for effort, naughty for spaghetti. As compensation, FICSIT has authorised a snow globe. It shows your factory from a distance, where the mess almost looks festive."),
], 3.0)
dep = unreal.new_object(dep_cls, outer=first)
dep.set_editor_property("m_schematics", [unreal.HandheldSchematic.static_class()])
first.set_editor_property("m_trigger", dep)
lib.save_loaded_asset(first)

second = make_message("MSG_HandheldWorld_Globe", [
    (0.0, "It produces zero items per minute, and shaking it does not increase production. I checked. Twice. Please keep it away from the conveyor belts."),
], 30.0)
played_cls = unreal.load_class(None, "/Game/FactoryGame/AvailabilityDependencies/BP_MessagePlayedDependency.BP_MessagePlayedDependency_C")
dep2 = unreal.new_object(played_cls, outer=second)
dep2.set_editor_property("m_messages", [first])
second.set_editor_property("m_trigger", dep2)
lib.save_loaded_asset(second)
unreal.log_warning(f"MAKE_CONTENT msgs={first} {second}")
unreal.log("MAKE_CONTENT_DONE")
