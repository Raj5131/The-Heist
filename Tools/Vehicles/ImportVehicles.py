"""Import the vehicle collection into /Game/Art/Vehicles and build its materials.

Run headless after Tools/Vehicles/BuildVehicles.py and MakeVehicleTextures.py (and after
Tools/City/ImportCityAssets.py, whose surface/graphic masters the car materials reuse):
  UnrealEditor-Cmd Heist.uproject -run=pythonscript -script="$PWD/Tools/Vehicles/ImportVehicles.py" -EnablePlugins=PythonScriptPlugin -unattended

New masters (only what cars need beyond the city's):
  M_HeistCarPaint   clear-coat paint (Tint, Metallic, Roughness, ClearCoat, ClearCoatRoughness)
  M_HeistCarGlass   two-sided tinted glass with a fresnel edge
  M_HeistCarLight   lit lens with an emissive glow (Color, Intensity): head, tail, brake, indicator
Meshes: Nanite off, no collision (the vehicle actor carries its own box), LODs by screen size
(bodies 4, doors and wheels 3) so traffic far away costs a few hundred triangles per car.
Incremental: meshes whose Blender hash did not change are skipped (-HeistFullImport forces all).
"""
import json
import os
import sys

import unreal

ROOT = unreal.Paths.convert_relative_path_to_full(unreal.Paths.project_dir())
SRC = os.path.join(ROOT, "ArtSource", "Vehicles")
TEX_DST = "/Game/Art/Vehicles/Textures"
MAT_DST = "/Game/Art/Vehicles/Materials"
MESH_DST = "/Game/Art/Vehicles/Meshes"
CITY_TEX = "/Game/Art/City/Textures"
CITY_MAT = "/Game/Art/City/Materials"

sys.path.insert(0, os.path.join(ROOT, "Tools", "Vehicles"))
import VehicleCatalog as VC  # noqa: E402

mel = unreal.MaterialEditingLibrary
eal = unreal.EditorAssetLibrary
tools = unreal.AssetToolsHelpers.get_asset_tools()
FULL = "-HeistFullImport" in unreal.SystemLibrary.get_command_line()


def log(msg):
    unreal.log_warning("HEIST_VEH " + msg)


def import_files(files, dest):
    tasks = []
    for f in files:
        t = unreal.AssetImportTask()
        t.filename = f
        t.destination_path = dest
        t.automated = True
        t.replace_existing = True
        t.save = True
        tasks.append(t)
    if tasks:
        tools.import_asset_tasks(tasks)
    return tasks


# ------------------------------------------------------------------ textures
tex_dir = os.path.join(SRC, "Textures")
pngs = sorted(os.path.join(tex_dir, f) for f in os.listdir(tex_dir) if f.endswith(".png"))
TEX_CACHE = os.path.join(ROOT, "Saved", "ImportCacheVehicleTextures.json")
tcache = json.load(open(TEX_CACHE)) if os.path.exists(TEX_CACHE) and not FULL else {}
changed = [f for f in pngs if tcache.get(os.path.basename(f)) != int(os.path.getmtime(f)) or not eal.does_asset_exist("%s/%s" % (TEX_DST, os.path.splitext(os.path.basename(f))[0]))]
import_files(changed, TEX_DST)
for f in changed:
    name = os.path.splitext(os.path.basename(f))[0]
    t = unreal.load_asset("%s/%s" % (TEX_DST, name))
    if not t:
        log("missing texture " + name)
        continue
    t.set_editor_property("srgb", True)
    t.set_editor_property("max_texture_size", 512 if name.startswith(("T_Badge_", "T_CarGrille_", "T_CarCarbon", "T_CarDecal_")) else 1024)
    t.set_editor_property("lod_group", unreal.TextureGroup.TEXTUREGROUP_VEHICLE if hasattr(unreal.TextureGroup, "TEXTUREGROUP_VEHICLE") else unreal.TextureGroup.TEXTUREGROUP_WORLD)
    eal.save_loaded_asset(t)
    tcache[os.path.basename(f)] = int(os.path.getmtime(f))
json.dump(tcache, open(TEX_CACHE, "w"), indent=0)
log("textures %d of %d imported" % (len(changed), len(pngs)))


def tex(path):
    t = unreal.load_asset(path if path.startswith("/") else "%s/%s" % (TEX_DST, path))
    if not t:
        log("WARNING texture not found " + path)
    return t


# ------------------------------------------------------------------ masters
def new_material(name):
    path = "%s/%s" % (MAT_DST, name)
    if eal.does_asset_exist(path):
        eal.delete_asset(path)
    mat = tools.create_asset(name, MAT_DST, unreal.Material, unreal.MaterialFactoryNew())
    mat.set_editor_property("used_with_instanced_static_meshes", True)
    return mat


def scalar(mat, name, value, x, y):
    e = mel.create_material_expression(mat, unreal.MaterialExpressionScalarParameter, x, y)
    e.set_editor_property("parameter_name", name)
    e.set_editor_property("default_value", value)
    return e


def vector(mat, name, value, x, y):
    e = mel.create_material_expression(mat, unreal.MaterialExpressionVectorParameter, x, y)
    e.set_editor_property("parameter_name", name)
    e.set_editor_property("default_value", unreal.LinearColor(*value))
    return e


def build_paint():
    mat = new_material("M_HeistCarPaint")
    mat.set_editor_property("shading_model", unreal.MaterialShadingModel.MSM_CLEAR_COAT)
    mel.connect_material_property(vector(mat, "Tint", (0.6, 0.6, 0.6, 1), -500, -200), "", unreal.MaterialProperty.MP_BASE_COLOR)
    mel.connect_material_property(scalar(mat, "Metallic", 0.3, -500, -60), "", unreal.MaterialProperty.MP_METALLIC)
    mel.connect_material_property(scalar(mat, "Roughness", 0.35, -500, 20), "", unreal.MaterialProperty.MP_ROUGHNESS)
    # Clear coat and its roughness keep the material's defaults (a full, glossy coat): the Python API
    # does not expose those two inputs.
    mel.recompile_material(mat)
    eal.save_loaded_asset(mat)
    return mat


def build_glass():
    mat = new_material("M_HeistCarGlass")
    mat.set_editor_property("blend_mode", unreal.BlendMode.BLEND_TRANSLUCENT)
    mat.set_editor_property("two_sided", True)
    mat.set_editor_property("translucency_lighting_mode", unreal.TranslucencyLightingMode.TLM_SURFACE_PER_PIXEL_LIGHTING)
    mel.connect_material_property(vector(mat, "Tint", (0.02, 0.025, 0.03, 1), -500, -200), "", unreal.MaterialProperty.MP_BASE_COLOR)
    fres = mel.create_material_expression(mat, unreal.MaterialExpressionFresnel, -700, 100)
    op = mel.create_material_expression(mat, unreal.MaterialExpressionLinearInterpolate, -400, 50)
    mel.connect_material_expressions(scalar(mat, "Opacity", 0.55, -700, 0), "", op, "A")
    mel.connect_material_expressions(scalar(mat, "EdgeOpacity", 0.92, -700, 180), "", op, "B")
    mel.connect_material_expressions(fres, "", op, "Alpha")
    mel.connect_material_property(op, "", unreal.MaterialProperty.MP_OPACITY)
    mel.connect_material_property(scalar(mat, "Roughness", 0.02, -500, 300), "", unreal.MaterialProperty.MP_ROUGHNESS)
    mel.connect_material_property(scalar(mat, "Specular", 1.0, -500, 380), "", unreal.MaterialProperty.MP_SPECULAR)
    mel.recompile_material(mat)
    eal.save_loaded_asset(mat)
    return mat


def build_light():
    mat = new_material("M_HeistCarLight")
    color = vector(mat, "Color", (1, 0.97, 0.92, 1), -700, -200)
    base = mel.create_material_expression(mat, unreal.MaterialExpressionMultiply, -400, -200)
    mel.connect_material_expressions(color, "", base, "A")
    mel.connect_material_expressions(scalar(mat, "LensAlbedo", 0.45, -700, -60), "", base, "B")
    mel.connect_material_property(base, "", unreal.MaterialProperty.MP_BASE_COLOR)
    em = mel.create_material_expression(mat, unreal.MaterialExpressionMultiply, -400, 50)
    mel.connect_material_expressions(color, "", em, "A")
    mel.connect_material_expressions(scalar(mat, "Intensity", 3.0, -700, 80), "", em, "B")
    mel.connect_material_property(em, "", unreal.MaterialProperty.MP_EMISSIVE_COLOR)
    mel.connect_material_property(scalar(mat, "Roughness", 0.08, -400, 200), "", unreal.MaterialProperty.MP_ROUGHNESS)
    mel.connect_material_property(scalar(mat, "Specular", 0.9, -400, 280), "", unreal.MaterialProperty.MP_SPECULAR)
    mel.recompile_material(mat)
    eal.save_loaded_asset(mat)
    return mat


def build_atlas():
    """Flat-coloured car parts: colour from the vertex colour, roughness from its alpha."""
    mat = new_material("M_HeistCarAtlas")
    vc = mel.create_material_expression(mat, unreal.MaterialExpressionVertexColor, -700, -100)
    mel.connect_material_property(vc, "", unreal.MaterialProperty.MP_BASE_COLOR)
    mel.connect_material_property(vc, "A", unreal.MaterialProperty.MP_ROUGHNESS)
    mel.connect_material_property(scalar(mat, "Metallic", 0.0, -500, 100), "", unreal.MaterialProperty.MP_METALLIC)
    mel.connect_material_property(scalar(mat, "Specular", 0.5, -500, 180), "", unreal.MaterialProperty.MP_SPECULAR)
    mel.recompile_material(mat)
    eal.save_loaded_asset(mat)
    return mat


def build_lamps():
    """Every lamp of a car in one material: colour from the vertex colour, glow from its alpha (x Intensity)."""
    mat = new_material("M_HeistCarLamps")
    vc = mel.create_material_expression(mat, unreal.MaterialExpressionVertexColor, -900, -100)
    base = mel.create_material_expression(mat, unreal.MaterialExpressionMultiply, -500, -200)
    mel.connect_material_expressions(vc, "", base, "A")
    mel.connect_material_expressions(scalar(mat, "LensAlbedo", 0.5, -900, 60), "", base, "B")
    mel.connect_material_property(base, "", unreal.MaterialProperty.MP_BASE_COLOR)
    glow = mel.create_material_expression(mat, unreal.MaterialExpressionMultiply, -650, 100)
    mel.connect_material_expressions(vc, "A", glow, "A")
    mel.connect_material_expressions(scalar(mat, "Intensity", 50.0, -900, 160), "", glow, "B")
    em = mel.create_material_expression(mat, unreal.MaterialExpressionMultiply, -450, 50)
    mel.connect_material_expressions(vc, "", em, "A")
    mel.connect_material_expressions(glow, "", em, "B")
    mel.connect_material_property(em, "", unreal.MaterialProperty.MP_EMISSIVE_COLOR)
    mel.connect_material_property(scalar(mat, "Roughness", 0.08, -450, 220), "", unreal.MaterialProperty.MP_ROUGHNESS)
    mel.connect_material_property(scalar(mat, "Specular", 0.9, -450, 300), "", unreal.MaterialProperty.MP_SPECULAR)
    mel.recompile_material(mat)
    eal.save_loaded_asset(mat)
    return mat


MASTERS = {
    "paint": build_paint(), "glass": build_glass(), "light": build_light(), "atlas": build_atlas(), "lamps": build_lamps(),
    "surface": unreal.load_asset(CITY_MAT + "/M_HeistSurface"), "graphic": unreal.load_asset(CITY_MAT + "/M_HeistGraphic"),
    "masked": unreal.load_asset(CITY_MAT + "/M_HeistGraphicMasked"), "emissive": unreal.load_asset(CITY_MAT + "/M_HeistEmissive"),
}
for k, m in MASTERS.items():
    if not m:
        log("ERROR master %s missing (run Tools/City/ImportCityAssets.py first)" % k)
log("masters built")


# ------------------------------------------------------------------ material instances
def surf(tint, texset="WallPaint", tile=1.0, rough=(0.4, 0.8), var=0.1, grime=0.1, macro=0.05, metal=0.0, nstr=0.3, spec=0.5):
    return dict(kind="surface", Tint=tint, TileSize=tile, RoughMin=rough[0], RoughMax=rough[1], AlbedoVar=var, Grime=grime, MacroVar=macro,
                Metallic=metal, NormalStrength=nstr, Specular=spec, MaskTex="%s/T_%s_M" % (CITY_TEX, texset), NormalTex="%s/T_%s_N" % (CITY_TEX, texset))


def paint(tint, metal=0.3, rough=0.35, coat=1.0, coat_rough=0.04):
    return dict(kind="paint", Tint=tint, Metallic=metal, Roughness=rough)


def light(color, intensity, albedo=0.45):
    return dict(kind="light", Color=color, Intensity=intensity, LensAlbedo=albedo)


def graphic(image, rough=0.4, masked=False, glow=0.0, tint=(1, 1, 1)):
    return dict(kind="masked" if masked else "graphic", Image="%s/%s" % (TEX_DST, image), Roughness=rough, Glow=glow, Tint=tint)


MI = {
    "Car_Atlas": dict(kind="atlas", Metallic=0.0, Specular=0.5),
    "Car_AtlasMetal": dict(kind="atlas", Metallic=1.0, Specular=0.5),
    "Car_Lamps": dict(kind="lamps", Intensity=50.0, LensAlbedo=0.5),
    "Car_Paint": paint((0.6, 0.6, 0.6)),
    "Car_Black": paint((0.012, 0.012, 0.014), metal=0.0, rough=0.25),
    "Car_Stripe": paint((0.85, 0.85, 0.85), metal=0.0, rough=0.3),
    "Car_Glass": dict(kind="glass", Tint=(0.015, 0.02, 0.024), Opacity=0.58, EdgeOpacity=0.93, Roughness=0.02, Specular=1.0),
    "Car_Chrome": surf((0.92, 0.92, 0.95), rough=(0.03, 0.08), metal=1.0, nstr=0.0),
    "Car_Mirror": surf((0.9, 0.92, 0.95), rough=(0.0, 0.02), metal=1.0, nstr=0.0),
    "Car_Trim": surf((0.028, 0.028, 0.03), "Fabric", 0.4, rough=(0.5, 0.65), nstr=0.15),
    "Car_Under": surf((0.018, 0.018, 0.02), "Concrete", 1.0, rough=(0.8, 0.95), nstr=0.4),
    "Car_Tyre": surf((0.03, 0.03, 0.032), "Asphalt", 0.3, rough=(0.75, 0.92), nstr=0.25),
    "Car_Disc": surf((0.32, 0.32, 0.33), "Concrete", 0.2, rough=(0.35, 0.6), metal=1.0, nstr=0.2),
    "Car_BedLiner": surf((0.03, 0.03, 0.032), "Asphalt", 0.5, rough=(0.85, 0.97), nstr=0.8),
    "Car_LightHousing": surf((0.03, 0.03, 0.035), rough=(0.06, 0.12), metal=0.7, nstr=0.0),
    "Car_Rim_Silver": surf((0.64, 0.65, 0.67), rough=(0.22, 0.32), metal=1.0, nstr=0.0),
    "Car_Rim_Chrome": surf((0.92, 0.92, 0.94), rough=(0.03, 0.07), metal=1.0, nstr=0.0),
    "Car_Rim_Dark": surf((0.06, 0.06, 0.065), rough=(0.28, 0.38), metal=1.0, nstr=0.0),
    "Car_Rim_Gold": surf((0.78, 0.56, 0.2), rough=(0.22, 0.32), metal=1.0, nstr=0.0),
    "Car_Rim_Steel": surf((0.36, 0.37, 0.38), rough=(0.4, 0.55), metal=0.8, nstr=0.0),
    "Car_Rim_Carbon": graphic("T_CarCarbon", 0.2),
    "Car_Carbon": graphic("T_CarCarbon", 0.2),
    "Car_Caliper_Red": paint((0.55, 0.02, 0.02), 0.0, 0.3), "Car_Caliper_Yellow": paint((0.85, 0.6, 0.02), 0.0, 0.3),
    "Car_Caliper_Black": paint((0.02, 0.02, 0.02), 0.0, 0.3), "Car_Caliper_Silver": paint((0.5, 0.5, 0.52), 0.6, 0.35),
    "Car_Caliper_Blue": paint((0.03, 0.12, 0.55), 0.0, 0.3),
    "Car_HeadLamp": light((1.0, 0.97, 0.92), 4.0, 0.7),
    "Car_DRL": light((0.92, 0.96, 1.0), 30.0, 0.8),
    "Car_TailLight": light((0.75, 0.015, 0.015), 3.0, 0.5),
    "Car_BrakeLight": light((1.0, 0.02, 0.015), 1.2, 0.45),
    "Car_Reverse": light((1.0, 1.0, 1.0), 0.25, 0.7),
    "Car_Indicator": light((1.0, 0.42, 0.02), 1.0, 0.6),
    "Car_Screen": dict(kind="emissive", Color=(0.06, 0.22, 0.32), Intensity=2.5),
    "Plate_PortAlamar": graphic("T_Plate_PortAlamar", 0.45),
}
for k in ("Honey", "Mesh", "Bars", "Egg", "Vanes"):
    MI["CarGrille_" + k] = graphic("T_CarGrille_" + k, 0.35)
for make in VC.MAKERS:
    MI["Badge_" + make] = graphic("T_Badge_" + make, 0.2)
for v in VC.VEHICLES:
    MI["CarName_" + v["id"]] = graphic("T_CarName_" + v["id"], 0.15, masked=True)
    MI["CarDecal_" + v["id"]] = graphic("T_CarDecal_" + v["id"], 0.2, masked=True)
for key, (seat, trim) in VC.INTERIORS.items():
    MI["Car_Seat_" + key] = surf(seat, "Fabric", 0.25, rough=(0.45, 0.7), var=0.15, nstr=0.5)
    MI["Car_Int_" + key] = surf(trim, "Fabric", 0.3, rough=(0.6, 0.85), var=0.1, nstr=0.3)


def make_mi(name, cfg):
    path = "%s/MI_%s" % (MAT_DST, name)
    mi = unreal.load_asset(path) if eal.does_asset_exist(path) else \
        tools.create_asset("MI_" + name, MAT_DST, unreal.MaterialInstanceConstant, unreal.MaterialInstanceConstantFactoryNew())
    mel.set_material_instance_parent(mi, MASTERS[cfg["kind"]])
    for k, val in cfg.items():
        if k == "kind":
            continue
        if isinstance(val, str):
            t = tex(val)
            if t:
                mel.set_material_instance_texture_parameter_value(mi, k, t)
        elif isinstance(val, (tuple, list)):
            mel.set_material_instance_vector_parameter_value(mi, k, unreal.LinearColor(val[0], val[1], val[2], 1.0))
        else:
            mel.set_material_instance_scalar_parameter_value(mi, k, float(val))
    mel.update_material_instance(mi)
    eal.save_loaded_asset(mi)
    return mi


for name, cfg in MI.items():
    make_mi(name, cfg)
log("material instances %d" % len(MI))

# ------------------------------------------------------------------ meshes
layout = json.load(open(os.path.join(SRC, "VehicleLayout.json")))
mesh_dir = os.path.join(SRC, "Meshes")
CACHE = os.path.join(ROOT, "Saved", "ImportCacheVehicles.json")
cache = json.load(open(CACHE)) if os.path.exists(CACHE) and not FULL else {}


def asset_path(n):
    for p in ("%s/%s/StaticMeshes/%s" % (MESH_DST, n, n), "%s/%s" % (MESH_DST, n)):
        if eal.does_asset_exist(p):
            return p
    return None


names = [n for n in sorted(layout["meshes"]) if cache.get(n) != layout["meshes"][n]["hash"] or not asset_path(n)]
log("meshes to import: %d of %d" % (len(names), len(layout["meshes"])))
import_files([os.path.join(mesh_dir, n + ".glb") for n in names], MESH_DST)
sm_sub = unreal.get_editor_subsystem(unreal.StaticMeshEditorSubsystem) or unreal.EditorStaticMeshLibrary
missing = set()
for n in names:
    p = asset_path(n)
    mesh = unreal.load_asset(p) if p else None
    if not mesh:
        log("ERROR mesh not imported " + n)
        continue
    nanite = mesh.get_editor_property("nanite_settings")
    if nanite.enabled:
        nanite.enabled = False
        mesh.set_editor_property("nanite_settings", nanite)
    for i, slot in enumerate(mesh.static_materials):
        sname = str(slot.material_slot_name)
        mi = unreal.load_asset("%s/MI_%s" % (MAT_DST, sname))
        if mi:
            mesh.set_material(i, mi)
        else:
            missing.add(sname)
    # No collision on the mesh: AHeistVehicle adds a box sized from the catalog.
    sm_sub.remove_collisions(mesh)
    body = mesh.get_editor_property("body_setup")
    if body:
        body.set_editor_property("collision_trace_flag", unreal.CollisionTraceFlag.CTF_USE_SIMPLE_AS_COMPLEX)
    try:
        bs = sm_sub.get_lod_build_settings(mesh, 0)
        bs.set_editor_property("distance_field_resolution_scale", 0.0)     # cars cast normal shadows only
        sm_sub.set_lod_build_settings(mesh, 0, bs)
    except Exception as e:  # noqa: BLE001
        log("build settings %s: %s" % (n, e))
    is_body = n.endswith(("_Body", "_Parked"))
    opts = unreal.EditorScriptingMeshReductionOptions()
    opts.set_editor_property("auto_compute_lod_screen_size", False)
    if is_body:
        red = [(1.0, 1.0), (0.4, 0.3), (0.15, 0.12), (0.05, 0.04)]
    elif n.endswith("_Steer"):
        red = [(1.0, 1.0), (0.3, 0.08)]
    else:
        red = [(1.0, 1.0), (0.35, 0.2), (0.1, 0.06)]
    opts.set_editor_property("reduction_settings", [unreal.EditorScriptingMeshReductionSettings(a, b) for a, b in red])
    if hasattr(sm_sub, "set_lods_with_notification"):
        sm_sub.set_lods_with_notification(mesh, opts, True)
    else:
        sm_sub.set_lods(mesh, opts)
    eal.save_loaded_asset(mesh)
    cache[n] = layout["meshes"][n]["hash"]

removed = 0
for n in names:
    folder = "%s/%s/Materials" % (MESH_DST, n)
    if eal.does_directory_exist(folder):
        eal.delete_directory(folder)
        removed += 1
json.dump(cache, open(CACHE, "w"), indent=0)
probe = unreal.load_asset(asset_path("SM_Veh_CorvanAvera_Body") or "")
if probe:
    b = probe.get_bounding_box()
    log("AXIS CorvanAvera body min=(%.0f, %.0f, %.0f) max=(%.0f, %.0f, %.0f)" % (b.min.x, b.min.y, b.min.z, b.max.x, b.max.y, b.max.z))
log("meshes %d imported, %d temp folders removed, missing slots: %s" % (len(names), removed, sorted(missing)))
log("IMPORT_DONE")
