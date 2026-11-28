"""Probe: can MetaHuman Characters be created and edited headless (no cloud)?"""
import unreal
log = lambda m: unreal.log_warning("HEIST_MH " + str(m))
tools = unreal.AssetToolsHelpers.get_asset_tools()
path = "/Game/Characters/MetaHumans/_Probe"
if unreal.EditorAssetLibrary.does_asset_exist(path + "/MHC_Probe"):
    unreal.EditorAssetLibrary.delete_asset(path + "/MHC_Probe")
ch = tools.create_asset("MHC_Probe", path, unreal.MetaHumanCharacter, unreal.new_object(type=unreal.MetaHumanCharacterFactoryNew))
log("created %s" % ch)
sub = unreal.get_editor_subsystem(unreal.MetaHumanCharacterEditorSubsystem)
ok = sub.try_add_object_to_edit(character=ch)
log("edit %s" % ok)
try:
    c = sub.get_face_model_coefficients(ch) if hasattr(sub, "get_face_model_coefficients") else None
    log("face coeffs %s" % (len(c) if c is not None else None))
    log("body constraints %s" % [str(x.name) for x in sub.get_body_constraints(ch)][:40])
    log("dir %s" % [n for n in dir(sub) if not n.startswith("_")])
    log("char props %s" % [n for n in dir(ch) if not n.startswith("_")][:80])
finally:
    sub.remove_object_to_edit(ch)
unreal.EditorAssetLibrary.delete_directory(path)
log("DONE")
