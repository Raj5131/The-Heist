"""MetaHumans for Port Alamar's close-up cast (Eli, June, Kenji, Dominic, Mara, Alex, Harlan).

Run in the GUI editor (auto-rigging and texture download use Epic's cloud and need the owner's
sign-in, which the editor asks for):

    UnrealEditor "<project>/Heist.uproject" -ExecutePythonScript="<project>/Tools/Characters/CreateMetaHumans.py"

or from the editor's Output Log (Cmd box set to Python):  py "Tools/Characters/CreateMetaHumans.py"

Options (environment variables):
    HEIST_MH_ONLY=Eli,June     only these characters
    HEIST_MH_STAGE=shape       only shape (no cloud steps, no build)
    HEIST_MH_STAGE=cloud       shape + auto-rig + textures (works headless in a -run=pythonscript
                               commandlet; Epic's device sign-in opens in the browser the first time)
    HEIST_MH_STAGE=hair        only rewrite hair colour/shading in the built groom materials (headless)
    HEIST_MH_STAGE=build       hair/shirt colours + build of the existing MHC_ assets (GUI editor only:
                               the build opens editor tabs and crashes a commandlet)

For each character it makes /Game/Characters/MetaHumans/MHC_<Name> (a MetaHuman Character asset):
body constraints (height, masculine/feminine, fat, muscularity), a distinct face (face landmarks
blended between two of the wardrobe's preset characters, plus a seeded jitter),
skin tone, eyes, hair and clothes from the MetaHuman Creator wardrobe, then auto-rig + texture
sources (cloud) and builds it with the OPTIMIZED pipeline into
/Game/Characters/MetaHumans/Built/<Name>/BP_<Name>, which HeistPeople::AttachMetaHuman puts over the
character's Rocketbox body in the game (that body stays as the far LOD and the fallback).
"""
import os
import random
import unreal

LOG = lambda m: unreal.log_warning("HEIST_MH " + str(m))
ROOT = "/Game/Characters/MetaHumans"
BUILT = ROOT + "/Built"
WARDROBE = "/MetaHumanCharacter/Optional"

# Look of each character, matched to their Rocketbox body (Tools/Characters/README.md). Each starts from
# one of the wardrobe's preset MetaHumans (base) with a second preset blended into the face (mix, weight)
# and a seeded offset, so none of them is a stock preset face.
#   height cm; masc/fat/muscle in the constraint units (Masculine/Feminine: -2 male .. +2 female);
#   tone = skin (u: 0 light .. 1 dark, v: 0 cool .. 1 warm); melanin = hair (0.25 blond, 0.5 light
#   brown, 0.75 brown, 1 black);
#   hair/beard = wardrobe groom names; shirt = outfit colour.
CAST = {
    "Eli":     dict(base="Victor", mix="Lorenzo", w=0.35, height=180, masc=-1.2, fat=-0.4, muscle=0.3,
                    tone=(0.30, 0.50), face_tex=28, melanin=0.75, hair="WI_Hair_S_Casual",
                    beard="WI_Beard_S_Stubble", shirt=(0.05, 0.06, 0.08), seed=11),
    "June":    dict(base="Vivian", mix="Jelena", w=0.30, height=166, masc=0.6, fat=-0.3, muscle=-0.5,
                    tone=(0.22, 0.45), face_tex=17, melanin=1.0, hair="WI_Hair_M_BobStraight",
                    beard=None, shirt=(0.75, 0.74, 0.70), seed=23),
    "Kenji":   dict(base="Kelvin", mix="Aoi", w=0.35, height=174, masc=-0.8, fat=0.1, muscle=-0.2,
                    tone=(0.30, 0.30), face_tex=27, melanin=1.0, hair="WI_Hair_M_Layered",
                    beard=None, shirt=(0.10, 0.18, 0.30), seed=37),
    "Dominic": dict(base="Mateo", mix="Jorge", w=0.30, height=178, masc=-1.4, fat=-0.3, muscle=0.8,
                    tone=(0.58, 0.75), face_tex=36, melanin=0.95, hair="WI_Hair_S_CurlyFade",
                    beard="WI_Beard_S_Stubble", shirt=(0.45, 0.05, 0.06), seed=41),
    "Mara":    dict(base="Zuri", mix="Etta", w=0.30, height=172, masc=0.6, fat=-0.4, muscle=-0.3,
                    tone=(0.78, 0.75), face_tex=56, melanin=1.0, hair="WI_Hair_L_Straight",
                    beard=None, shirt=(0.02, 0.02, 0.02), seed=53),
    "Alex":    dict(base="Orlando", mix="Bruce", w=0.30, height=184, masc=-1.1, fat=-0.5, muscle=0.2,
                    tone=(0.16, 0.40), face_tex=13, melanin=0.25, hair="WI_Hair_S_Messy",
                    beard=None, shirt=(0.20, 0.42, 0.45), seed=67),
    "Harlan":  dict(base="Walter", mix="Victor", w=0.25, height=178, masc=-1.1, fat=0.9, muscle=-0.6,
                    tone=(0.22, 0.62), face_tex=121, melanin=0.45, white=0.35, hair="WI_Hair_S_BaldingStubble",
                    beard=None, shirt=(0.85, 0.85, 0.85), seed=79),
}
PRESETS = "/MetaHumanCharacter/Optional/Presets/"
GROOMS = WARDROBE + "/Grooms/Bindings/"
GARMENT = WARDROBE + "/Clothing/WI_DefaultGarment.WI_DefaultGarment"

sub = unreal.get_editor_subsystem(unreal.MetaHumanCharacterEditorSubsystem)
tools = unreal.AssetToolsHelpers.get_asset_tools()
registry = unreal.AssetRegistryHelpers.get_asset_registry()


def face_landmarks_of(name):
    ch = unreal.load_asset(PRESETS + name + "." + name)
    if not ch or not sub.try_add_object_to_edit(ch):
        raise RuntimeError("preset %s missing (MetaHuman Creator optional content not installed?)" % name)
    try:
        return list(sub.get_face_landmarks(character=ch))
    finally:
        sub.remove_object_to_edit(ch)


def groom(name):
    for folder in ("Hair", "Beards", "Mustaches", "Eyebrows"):
        path = "%s%s/%s.%s" % (GROOMS, folder, name, name)
        if unreal.load_asset(path):
            return path
    LOG("groom %s not found" % name)
    return None


def add_wardrobe(ch, slot, item_path):
    """Selects a wardrobe item as the only one in its slot (None empties the slot)."""
    coll = ch.internal_collection
    item = unreal.load_asset(item_path) if item_path else None
    if not item:
        coll.default_instance.set_single_slot_selection(slot, unreal.MetaHumanPaletteItemKey())
        return None
    keys = [k for k in unreal.MetaHumanCollectionBlueprintLibrary.get_item_keys_for_wardrobe_item(coll, item)
            if str(coll.get_item_slot_name(k)) == slot]
    key = keys[0] if keys else coll.try_add_item_from_wardrobe_item(slot, item)
    coll.default_instance.set_single_slot_selection(slot, key)
    LOG("  %s: %s" % (slot, item_path.split(".")[-1]))
    return key


def coll_name(ch, key):
    try:
        return str(ch.internal_collection.get_item_display_name(key))
    except Exception:
        return str(key)


def set_param(ch, key, names, setter):
    if key is None:
        return
    try:
        params = ch.internal_collection.default_instance.get_instance_parameters(
            item_path=unreal.MetaHumanPaletteItemPath(item_key=key))
    except Exception:
        params = []
    for p in params:
        if str(p.name) in names:
            setter(p)
            LOG("  %s = set on %s" % (p.name, coll_name(ch, key)))


def shape(name, spec):
    path = ROOT + "/MHC_" + name
    if unreal.EditorAssetLibrary.does_asset_exist(path):
        unreal.EditorAssetLibrary.delete_asset(path)
    base = unreal.load_asset(PRESETS + spec["base"] + "." + spec["base"])
    ch = tools.duplicate_asset("MHC_" + name, ROOT, base) if base else None
    if not ch:
        raise RuntimeError("could not copy preset " + spec["base"])
    LOG("%s: %s from preset %s + %s" % (name, path, spec["base"], spec["mix"]))
    mix = face_landmarks_of(spec["mix"])
    if not sub.try_add_object_to_edit(ch):
        raise RuntimeError("%s is open in the MetaHuman editor; close it and run again" % path)
    try:
        rnd = random.Random(spec["seed"])
        # Face: move the landmarks part of the way to the second preset's, plus a small seeded jitter.
        # (set_face_model_coefficients hits an engine ensure and crashes in 5.8, so landmarks it is.)
        own = list(sub.get_face_landmarks(character=ch))
        w = spec["w"]
        deltas = [unreal.Vector((b.x - a.x) * w + rnd.gauss(0, 0.04), (b.y - a.y) * w + rnd.gauss(0, 0.04),
                                (b.z - a.z) * w + rnd.gauss(0, 0.04)) for a, b in zip(own, mix)]
        sub.translate_face_landmarks(character=ch, landmark_indices=list(range(len(deltas))), deltas=deltas)
        sub.commit_face_state(ch)

        cons = {str(c.name): c for c in sub.get_body_constraints(ch)}
        for key, v in (("Height", spec["height"]), ("Masculine/Feminine", spec["masc"]),
                       ("Fat", spec["fat"]), ("Muscularity", spec["muscle"])):
            c = cons[key]
            c.is_active = True
            c.target_measurement = max(c.min_measurement, min(c.max_measurement, v))
        sub.set_body_constraints(ch, list(cons.values()))
        sub.commit_body_state(ch)

        settings = ch.skin_settings
        skin = settings.skin
        skin.u, skin.v = spec["tone"]
        skin.face_texture_index = spec["face_tex"]
        settings.skin = skin
        ch.preview_material_type = unreal.MetaHumanCharacterSkinPreviewMaterial.EDITABLE
        sub.commit_skin_settings(ch, settings)

        add_wardrobe(ch, "Hair", groom(spec["hair"]))
        add_wardrobe(ch, "Beard", groom(spec["beard"]) if spec["beard"] else None)
        add_wardrobe(ch, "Mustache", None)
        add_wardrobe(ch, "Outfits", GARMENT)
        unreal.EditorAssetLibrary.save_loaded_asset(ch, only_if_is_dirty=False)
    finally:
        if sub.is_object_added_for_editing(ch):
            sub.remove_object_to_edit(ch)
    return ch


def dress(ch, name, spec):
    """Hair colour and shirt colour: instance parameters exist only once the preview is assembled,
    which needs the GUI editor."""
    if not sub.try_add_object_to_edit(ch):
        raise RuntimeError("cannot edit " + name)
    try:
        sub.assemble_for_preview(character=ch)
        coll = ch.internal_collection
        for slot in ("Hair", "Beard", "Outfits"):
            for key in coll.get_item_keys_for_slot(slot):
                set_param(ch, key, ("Melanin",), lambda p: p.set_float(value=spec["melanin"]))
                set_param(ch, key, ("PrimaryColorShirt",),
                          lambda p: p.set_color(value=unreal.LinearColor(*spec["shirt"], 1.0)))
        unreal.EditorAssetLibrary.save_loaded_asset(ch, only_if_is_dirty=False)
    finally:
        sub.remove_object_to_edit(ch)


# The default hair shading (MI_Hair: Spec0 .45, Spec1 .75, roughness .37, Desat .1) turns dark hair and
# thin brows grey-white under Port Alamar's bright sky; a duller, rougher strand reads as real dark hair.
HAIR_SHADING = {"Spec0": 0.2, "Spec1": 0.35, "SpecFront": 0.25, "SpecEdge": 0.25, "HairRoughness": 0.5, "Desat": 0.0}
HAIR_ITEMS = ("Hair_", "Eyebrows", "Beard", "Mustache", "Goatee")


def tune_hair(name, spec):
    """Hair colour and shading written straight into the built groom materials (headless is fine).
    The MetaHuman instance parameters (Melanin etc.) are not reachable from Python in 5.8."""
    mel = unreal.MaterialEditingLibrary
    folder = "%s/%s/Grooms" % (BUILT, name)
    done = []
    for a in registry.get_assets_by_path(folder, recursive=False):
        n = str(a.asset_name)
        if not n.startswith("MI_WI_") or not any(k in n for k in HAIR_ITEMS):
            continue
        mi = unreal.load_asset(str(a.package_name) + "." + n)
        if not isinstance(mi, unreal.MaterialInstanceConstant):
            continue
        values = dict(HAIR_SHADING, hairMelanin=spec["melanin"], WhiteAmount=spec.get("white", 0.0))
        for k, v in values.items():
            mel.set_material_instance_scalar_parameter_value(mi, k, v)
        mel.update_material_instance(mi)
        unreal.EditorAssetLibrary.save_loaded_asset(mi, only_if_is_dirty=False)
        done.append(n)
    LOG("%s: hair melanin %.2f on %s" % (name, spec["melanin"], ", ".join(done) or "NOTHING (not built?)"))


def cloud(ch, name):
    if not sub.try_add_object_to_edit(ch):
        raise RuntimeError("cannot edit " + name)
    try:
        rig = unreal.MetaHumanCharacterAutoRiggingRequestParams()
        rig.blocking = True
        rig.report_progress = True
        rig.rig_type = unreal.MetaHumanRigType.JOINTS_ONLY   # no facial animation in the game yet; lighter
        LOG("%s: auto-rigging (Epic cloud)" % name)
        sub.request_auto_rigging(ch, rig)
        tex = unreal.MetaHumanCharacterTextureRequestParams()
        tex.blocking = True
        tex.report_progress = True
        LOG("%s: texture sources (Epic cloud)" % name)
        sub.request_texture_sources(ch, tex)
        unreal.EditorAssetLibrary.save_loaded_asset(ch, only_if_is_dirty=False)
    finally:
        sub.remove_object_to_edit(ch)


def build(ch, name):
    if not sub.try_add_object_to_edit(ch):
        raise RuntimeError("cannot edit " + name)
    try:
        if not sub.can_build_meta_human(ch, True):
            LOG("%s: NOT BUILDABLE (rig or textures missing? see Message Log)" % name)
            return
        p = unreal.MetaHumanCharacterEditorBuildParameters()
        p.pipeline_type = unreal.MetaHumanDefaultPipelineType.OPTIMIZED
        p.pipeline_quality = unreal.MetaHumanQualityLevel.HIGH
        p.absolute_build_path = BUILT
        p.name_override = name
        p.common_folder_path = BUILT + "/Common"
        LOG("%s: building (OPTIMIZED, HIGH) into %s/%s" % (name, BUILT, name))
        sub.build_meta_human(character=ch, params=p)
    finally:
        sub.remove_object_to_edit(ch)
    # The shared rigs / anim blueprints go to Built/Common; save both or the BP loads half-empty.
    for folder in (BUILT + "/" + name, BUILT + "/Common"):
        unreal.EditorAssetLibrary.save_directory(folder, only_if_is_dirty=False, recursive=True)
    LOG("%s: built, BP exists=%s" % (name, unreal.EditorAssetLibrary.does_asset_exist(
        "%s/%s/BP_%s" % (BUILT, name, name))))


def main():
    only = [x for x in os.environ.get("HEIST_MH_ONLY", "").split(",") if x]
    stage = os.environ.get("HEIST_MH_STAGE", "all")
    gui = unreal.is_editor() and not unreal.SystemLibrary.is_unattended()  # build opens editor tabs
    for name, spec in CAST.items():
        if only and name not in only:
            continue
        try:
            if stage == "hair":
                tune_hair(name, spec)
                continue
            if stage in ("all", "shape", "cloud"):
                ch = shape(name, spec)
            else:
                ch = unreal.load_asset("%s/MHC_%s.MHC_%s" % (ROOT, name, name))
            if stage in ("all", "cloud"):
                cloud(ch, name)
            if stage in ("all", "build"):
                if not gui:
                    LOG("%s: shaped and rigged; run HEIST_MH_STAGE=build in the GUI editor to build" % name)
                    continue
                dress(ch, name, spec)
                build(ch, name)
                tune_hair(name, spec)
        except Exception as e:  # keep going with the others
            LOG("%s: FAILED %s" % (name, e))
    LOG("DONE")


main()
