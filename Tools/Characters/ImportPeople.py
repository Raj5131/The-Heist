"""Import the people built by BuildPeople.py (Blender) into /Game/Characters/People, on SK_Mannequin.

UnrealEditor-Cmd Heist.uproject -run=pythonscript -script="$PWD/Tools/Characters/ImportPeople.py" -AllowCommandletRendering
Optional: HEIST_PEOPLE_ONLY=Name1,Name2 limits the people imported; HEIST_PEOPLE_SKIP_ANIMS=1 skips the clips.

* master materials M_Person (skin and cloth) and M_PersonHair (masked, two-sided), one instance per slot;
* textures as Character-group textures (normal maps as normal maps);
* the skeletal mesh on the mannequin's skeleton (the skeleton's own reference pose is never touched),
  the mannequin's physics asset, and generated LODs: 50 / 25 / 10 % of the triangles, shadows off on
  the last one;
* the skeleton's translation retargeting set so every body keeps its own proportions under any clip;
* mocap clips from ArtSource/Characters/Anims/*.json as A_Ped_<clip> AnimSequences.
"""
import glob
import json
import os

import unreal

ROOT = unreal.Paths.convert_relative_path_to_full(unreal.Paths.project_dir())
SRC = os.path.join(ROOT, "ArtSource", "Characters", "People")
ANIMS = os.path.join(ROOT, "ArtSource", "Characters", "Anims")
DEST = "/Game/Characters/People"
SKEL = unreal.load_asset("/Game/Characters/Mannequins/Meshes/SK_Mannequin")
PHYS = unreal.load_asset("/Game/Characters/Mannequins/Rigs/PA_Mannequin")
eal = unreal.EditorAssetLibrary
mel = unreal.MaterialEditingLibrary
tools = unreal.AssetToolsHelpers.get_asset_tools()
ONLY = [n for n in os.environ.get("HEIST_PEOPLE_ONLY", "").split(",") if n]


def log(msg):
    unreal.log_warning("HEIST_PEOPLE " + msg)


# --------------------------------------------------------------------------- materials
def tex_param(mat, name, default, x, y, normal=False):
    e = mel.create_material_expression(mat, unreal.MaterialExpressionTextureSampleParameter2D, x, y)
    e.set_editor_property("parameter_name", name)
    e.set_editor_property("texture", unreal.load_asset(default))
    if normal:
        e.set_editor_property("sampler_type", unreal.MaterialSamplerType.SAMPLERTYPE_NORMAL)
    return e


def scalar(mat, name, value, x, y):
    e = mel.create_material_expression(mat, unreal.MaterialExpressionScalarParameter, x, y)
    e.set_editor_property("parameter_name", name)
    e.set_editor_property("default_value", value)
    return e


def master(name, hair):
    path = "%s/Materials/%s" % (DEST, name)
    if eal.does_asset_exist(path):
        eal.delete_asset(path)
    mat = tools.create_asset(name, DEST + "/Materials", unreal.Material, unreal.MaterialFactoryNew())
    mat.set_editor_property("used_with_skeletal_mesh", True)
    d = tex_param(mat, "Diffuse", "/Engine/EngineResources/WhiteSquareTexture", -600, 0)
    mel.connect_material_property(d, "RGB", unreal.MaterialProperty.MP_BASE_COLOR)
    rough = scalar(mat, "Roughness", 0.75 if not hair else 0.55, -300, 300)
    mel.connect_material_property(rough, "", unreal.MaterialProperty.MP_ROUGHNESS)
    spec = scalar(mat, "Specular", 0.4, -300, 400)
    mel.connect_material_property(spec, "", unreal.MaterialProperty.MP_SPECULAR)
    if hair:
        mat.set_editor_property("blend_mode", unreal.BlendMode.BLEND_MASKED)
        mat.set_editor_property("two_sided", True)
        mat.set_editor_property("opacity_mask_clip_value", 0.4)
        mel.connect_material_property(d, "A", unreal.MaterialProperty.MP_OPACITY_MASK)
    else:
        n = tex_param(mat, "Normal", "/Engine/EngineMaterials/DefaultNormal", -600, 300, normal=True)
        mel.connect_material_property(n, "RGB", unreal.MaterialProperty.MP_NORMAL)
    mel.recompile_material(mat)
    eal.save_loaded_asset(mat)
    return mat


# --------------------------------------------------------------------------- import helpers
def import_file(path, dest, name, options=None):
    t = unreal.AssetImportTask()
    t.filename = path
    t.destination_path = dest
    t.destination_name = name
    t.replace_existing = True
    t.automated = True
    t.save = True
    if options:
        t.options = options
    tools.import_asset_tasks([t])
    objs = t.get_editor_property("imported_object_paths")
    return unreal.load_asset(objs[0]) if objs else None


def import_texture(path, dest, kind):
    name = os.path.splitext(os.path.basename(path))[0]
    tex = import_file(path, dest, name)
    if not tex:
        return None
    if kind == "N":
        tex.set_editor_property("compression_settings", unreal.TextureCompressionSettings.TC_NORMALMAP)
        tex.set_editor_property("srgb", False)
        tex.set_editor_property("flip_green_channel", False)
    tex.set_editor_property("lod_group", unreal.TextureGroup.TEXTUREGROUP_CHARACTER)
    eal.save_loaded_asset(tex)
    return tex


def fbx_options():
    ui = unreal.FbxImportUI()
    ui.set_editor_property("import_mesh", True)
    ui.set_editor_property("import_as_skeletal", True)
    ui.set_editor_property("mesh_type_to_import", unreal.FBXImportType.FBXIT_SKELETAL_MESH)
    ui.set_editor_property("skeleton", SKEL)
    ui.set_editor_property("physics_asset", PHYS)
    ui.set_editor_property("create_physics_asset", False)
    ui.set_editor_property("import_materials", False)
    ui.set_editor_property("import_textures", False)
    ui.set_editor_property("import_animations", False)
    sk = ui.get_editor_property("skeletal_mesh_import_data")
    sk.set_editor_property("update_skeleton_reference_pose", False)
    sk.set_editor_property("use_t0_as_ref_pose", False)
    sk.set_editor_property("import_morph_targets", False)
    sk.set_editor_property("convert_scene", True)
    sk.set_editor_property("normal_import_method", unreal.FBXNormalImportMethod.FBXNIM_IMPORT_NORMALS)
    return ui


def set_lods(mesh):
    sub = unreal.get_editor_subsystem(unreal.SkeletalMeshEditorSubsystem) if hasattr(unreal, "SkeletalMeshEditorSubsystem") else None
    regen = sub.regenerate_lod if sub and hasattr(sub, "regenerate_lod") else unreal.SkeletalMeshEditorSubsystem.regenerate_lod
    regen(mesh, 4, True, False)
    unreal.HeistEditorTools.set_person_lods(mesh, [1.0, 0.35, 0.16, 0.06], [1.0, 0.5, 0.25, 0.1])
    regen(mesh, 4, True, False)
    n = unreal.SkeletalMeshEditorSubsystem.get_lod_count(mesh)
    try:
        for sec in range(sub.get_num_sections(mesh, n - 1)):
            sub.set_section_cast_shadow(mesh, n - 1, sec, False)
    except Exception as e:  # noqa: BLE001
        log("shadow toggle failed %s" % e)
    verts = []
    for i in range(n):
        try:
            verts.append(sub.get_num_verts(mesh, i))
        except Exception:  # noqa: BLE001
            verts.append(-1)
    return verts


def person(name, folder, m_body, m_hair):
    dest = "%s/%s" % (DEST, name)
    textures = {}
    for png in sorted(glob.glob(os.path.join(folder, "T_*.png"))):
        base = os.path.splitext(os.path.basename(png))[0]          # T_<Name>_<Slot>_<D|N>
        slot, kind = base.split("_")[-2], base.split("_")[-1]
        textures[(slot, kind)] = import_texture(png, dest, kind)
    mesh = import_file(os.path.join(folder, name + ".fbx"), dest, "SKM_" + name, fbx_options())
    if not mesh:
        log("FAILED mesh %s" % name)
        return False
    mats = mesh.get_editor_property("materials")
    for i, sm in enumerate(mats):
        full = str(sm.get_editor_property("material_slot_name"))
        slot = full.split(".")[0]                      # "Body.001": a second cloth material on the body texture
        mi_name = "MI_%s_%s" % (name, full.replace(".", "_"))
        mi_path = "%s/%s" % (dest, mi_name)
        if eal.does_asset_exist(mi_path):
            mi = unreal.load_asset(mi_path)
        else:
            mi = tools.create_asset(mi_name, dest, unreal.MaterialInstanceConstant, unreal.MaterialInstanceConstantFactoryNew())
        mi.set_editor_property("parent", m_hair if slot == "Hair" else m_body)
        if (slot, "D") in textures and textures[(slot, "D")]:
            mel.set_material_instance_texture_parameter_value(mi, "Diffuse", textures[(slot, "D")])
        if (slot, "N") in textures and textures[(slot, "N")]:
            mel.set_material_instance_texture_parameter_value(mi, "Normal", textures[(slot, "N")])
        mel.set_material_instance_scalar_parameter_value(mi, "Roughness", 0.55 if slot in ("Head", "Hair") else 0.8)
        mel.update_material_instance(mi)
        eal.save_loaded_asset(mi)
        sm.set_editor_property("material_interface", mi)
        mats[i] = sm
    mesh.set_editor_property("materials", mats)
    mesh.set_editor_property("physics_asset", PHYS)
    verts = set_lods(mesh)
    eal.save_loaded_asset(mesh)
    b = mesh.get_bounds()
    log("person %s lods %s bounds z %.0f..%.0f" % (name, verts, b.origin.z - b.box_extent.z, b.origin.z + b.box_extent.z))
    return True


# --------------------------------------------------------------------------- clips
def get_controller(seq):
    for getter in (lambda: seq.get_editor_property("controller"), lambda: seq.controller):
        try:
            c = getter()
            if c:
                return c
        except Exception:  # noqa: BLE001
            continue
    raise RuntimeError("no animation data controller")


def import_clip(path):
    data = json.load(open(path))
    clip = data["clip"]
    name = "A_Ped_" + clip
    dest = DEST + "/Anims"
    full = "%s/%s" % (dest, name)
    if eal.does_asset_exist(full):
        eal.delete_asset(full)
    factory = unreal.AnimSequenceFactory()
    factory.set_editor_property("target_skeleton", SKEL)
    seq = tools.create_asset(name, dest, unreal.AnimSequence, factory)
    ref = unreal.AnimPoseExtensions.get_reference_pose(SKEL)
    frames = data["frames"]
    n = len(frames)
    ctrl = get_controller(seq)
    ctrl.open_bracket(unreal.Text("Heist mocap"), False)
    try:
        ctrl.initialize_model()
    except Exception:  # noqa: BLE001
        pass
    ctrl.set_frame_rate(unreal.FrameRate(int(data["fps"]), 1), False)
    ctrl.set_number_of_frames(unreal.FrameNumber(n - 1), False)
    bones = list(frames[0]["rot"].keys())
    for b in bones:
        lt = unreal.AnimPoseExtensions.get_ref_bone_pose(ref, b, unreal.AnimPoseSpaces.LOCAL).translation
        pos, rot, scl = [], [], []
        for f in frames:
            q = f["rot"][b]
            rot.append(unreal.Quat(q[0], q[1], q[2], q[3]))
            if b == "pelvis":
                pos.append(unreal.Vector(*f["pelvis"]))
            else:
                pos.append(lt)
            scl.append(unreal.Vector(1.0, 1.0, 1.0))
        try:
            ctrl.add_bone_curve(b, False)
        except Exception:  # noqa: BLE001
            try:
                ctrl.add_bone_track(b, False)
            except Exception:  # noqa: BLE001
                pass
        ctrl.set_bone_track_keys(b, pos, rot, scl, False)
    ctrl.close_bracket(False)
    seq.set_editor_property("enable_root_motion", False)
    eal.save_loaded_asset(seq)
    return name, n


# --------------------------------------------------------------------------- run
if hasattr(unreal, "HeistEditorTools"):
    unreal.HeistEditorTools.set_proportional_retargeting(SKEL)
    eal.save_loaded_asset(SKEL)
    log("skeleton retargeting: keep each body's proportions")
else:
    log("WARNING HeistEditorTools missing: retargeting modes not set")
m_body = master("M_Person", False)
m_hair = master("M_PersonHair", True)
count = 0
for folder in sorted(glob.glob(os.path.join(SRC, "*"))):
    name = os.path.basename(folder)
    if not os.path.isdir(folder) or (ONLY and name not in ONLY):
        continue
    if person(name, folder, m_body, m_hair):
        count += 1
clips = 0
if not os.environ.get("HEIST_PEOPLE_SKIP_ANIMS"):
    for path in sorted(glob.glob(os.path.join(ANIMS, "*.json"))):
        name, n = import_clip(path)
        clips += 1
        log("clip %s frames %d" % (name, n))
log("IMPORT_DONE people=%d clips=%d" % (count, clips))
