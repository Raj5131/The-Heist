"""Create /Game/Maps/MainMenu and /Game/Maps/PortAlamar (World Partition) from the layout.

Run headless after Tools/City/ImportCityAssets.py:
  UnrealEditor-Cmd Heist.uproject -run=pythonscript -script="$PWD/Tools/City/BuildPortAlamar.py" -EnablePlugins=PythonScriptPlugin -unattended

PortAlamar is a World Partition map: every actor is its own package and is streamed in
cells around the player at runtime (see Docs/TECHNICAL_DESIGN.md). It is rebuilt from
ArtSource/City/PawnShopLayout.json each run, so hand edits belong in the Blender layout
or in this script.
"""
import json
import math
import os

import unreal

ROOT = unreal.Paths.convert_relative_path_to_full(unreal.Paths.project_dir())
_SRC = os.path.join(ROOT, "ArtSource", "City")
# The pawn shop block and the Las Palmas street use the shop frame (shop_origin); the rest of the
# city (CityLayout.json) uses the city frame. Everything is moved into the city frame here.
_FILES = ("PawnShopLayout.json", "LasPalmasLayout.json", "CityLayout.json")
_LAYOUTS = [(f, json.load(open(os.path.join(_SRC, f)))) for f in _FILES if os.path.exists(os.path.join(_SRC, f))]
LAYOUT = dict(_LAYOUTS[0][1])
LAYOUT["meshes"] = {}
_KEYS = ("instances", "doors", "usables", "npcs", "areas", "blockers", "lights", "cameras", "water")
for _key in _KEYS:
    LAYOUT[_key] = []


def _shift(v, o):
    return [v[0] + o[0], v[1] + o[1], v[2] + o[2]]


for _f, _l in _LAYOUTS:
    _o = _l.get("origin", _l.get("shop_origin", [0.0, 0.0, 0.0]))
    _src = "City" if _f.startswith("City") else "LasPalmas"
    LAYOUT["meshes"].update(_l["meshes"])
    for _key in _KEYS:
        for _item in _l.get(_key, []):
            _item = dict(_item, src=_src)
            for _field in ("loc", "target", "min", "max"):
                if _field in _item:
                    _item[_field] = _shift(_item[_field], _o)
            LAYOUT[_key].append(_item)
    if "player_start" in _l:
        LAYOUT["player_start"] = dict(_l["player_start"], loc=_shift(_l["player_start"]["loc"], _o))
LAYOUT["shop_origin"] = [0.0, 0.0, 0.0]   # everything above is already in the city frame
MESH_DST = "/Game/Art/City/Meshes"
MAT_DST = "/Game/Art/City/Materials"
MAP_MENU = "/Game/Maps/MainMenu"
MAP_WORLD = "/Game/Maps/PortAlamar"

eal = unreal.EditorAssetLibrary
actors = unreal.get_editor_subsystem(unreal.EditorActorSubsystem)
levels = unreal.get_editor_subsystem(unreal.LevelEditorSubsystem)


def log(msg):
    unreal.log_warning("HEIST_BUILD " + msg)


def load_mesh(name):
    return unreal.load_asset("%s/%s/StaticMeshes/%s" % (MESH_DST, name, name)) or unreal.load_asset("%s/%s" % (MESH_DST, name))


# ------------------------------------------------------------------ axis mapping (from the import)
shell = load_mesh("SM_PawnShop_Shell")
bb = shell.get_bounding_box()
SX = 1 if bb.max.x > 800 else -1
SY = 1 if bb.max.y > 1000 else -1
YAW_SIGN = SX * SY
log("axis mapping sx=%d sy=%d (shell bounds y %.0f..%.0f)" % (SX, SY, bb.min.y, bb.max.y))
OX, OY, OZ = LAYOUT["shop_origin"]


def P(v, local=False):
    """Shop-frame metres -> Unreal centimetres (city frame unless local)."""
    x, y, z = v
    if not local:
        x, y, z = x + OX, y + OY, z + OZ
    return unreal.Vector(SX * x * 100.0, SY * y * 100.0, z * 100.0)


def D(v):
    return unreal.Vector(SX * v[0], SY * v[1], v[2])


def yaw(b):
    return unreal.Rotator(0.0, 0.0, YAW_SIGN * b)  # Rotator(roll, pitch, yaw)


def rot_from_dir(d):
    return unreal.MathLibrary.make_rot_from_x(D(d))


def spawn(cls, loc, rot=None, label=None, folder=None):
    a = actors.spawn_actor_from_class(cls, loc, rot or unreal.Rotator(0, 0, 0))
    if label:
        a.set_actor_label(label)
    if folder:
        a.set_folder_path(folder)
    return a


# ------------------------------------------------------------------ main menu map
def new_map(path, partitioned):
    if eal.does_asset_exist(path):
        eal.delete_asset(path)
    try:
        ok = levels.new_level(path, partitioned)
    except TypeError:
        ok = levels.new_level(path)
    log("new_level %s partitioned=%s -> %s" % (path, partitioned, ok))
    return unreal.get_editor_subsystem(unreal.UnrealEditorSubsystem).get_editor_world()


if not eal.does_asset_exist(MAP_MENU):  # the front-end map is built once and then kept
    world = new_map(MAP_MENU, False)
    world.get_world_settings().set_editor_property("default_game_mode", unreal.HeistGameMode.static_class())
    unreal.EditorLoadingAndSavingUtils.save_map(world, MAP_MENU)
    log("MainMenu created")
else:
    log("MainMenu kept")

# ------------------------------------------------------------------ Port Alamar (World Partition)
world = new_map(MAP_WORLD, True)
ws = world.get_world_settings()
ws.set_editor_property("default_game_mode", unreal.HeistWorldGameMode.static_class())
wp = None
try:
    wp = world.get_world_partition()
except Exception:  # noqa: BLE001
    pass
log("world partition object visible to Python: %s (external actors are the real check)" % (wp is not None))

# Sky, sun, fog, exposure: late-afternoon Gulf light from the south-west.
sun = spawn(unreal.DirectionalLight, unreal.Vector(0, 0, 3000), rot_from_dir(LAYOUT["sun"]["dir"]), "Sun", "Environment")
sc = sun.light_component
sc.set_editor_property("mobility", unreal.ComponentMobility.MOVABLE)
sc.set_editor_property("intensity", LAYOUT["sun"]["lux"])
sc.set_editor_property("atmosphere_sun_light", True)
sc.set_editor_property("light_source_angle", 0.53)
# Cascaded shadow maps near the player (detail), distance-field shadows beyond them so towers
# throw long shadows across the city at almost no cost (mesh distance fields already exist).
sc.set_editor_property("dynamic_shadow_distance_movable_light", 12000.0)
sc.set_editor_property("dynamic_shadow_cascades", 3)
sc.set_editor_property("cascade_distribution_exponent", 2.4)
sc.set_editor_property("use_ray_traced_distance_field_shadows", True)
sc.set_editor_property("distance_field_shadow_distance", 60000.0)
spawn(unreal.SkyAtmosphere, unreal.Vector(0, 0, 0), label="SkyAtmosphere", folder="Environment")
sky = spawn(unreal.SkyLight, unreal.Vector(0, 0, 500), label="SkyLight", folder="Environment")
skc = sky.light_component
skc.set_editor_property("mobility", unreal.ComponentMobility.MOVABLE)
skc.set_editor_property("real_time_capture", True)
skc.set_editor_property("cast_shadows", True)  # distance-field sky occlusion keeps interiors dark
skc.set_editor_property("lower_hemisphere_is_black", True)
# Let the roof (4.4 m up) occlude the sky for rooms under it, not just nearby walls.
skc.set_editor_property("occlusion_max_distance", 3000.0)
fog = spawn(unreal.ExponentialHeightFog, unreal.Vector(0, 0, -100), label="HeightFog", folder="Environment")
fc = fog.component
fc.set_editor_property("fog_density", 0.012)       # Gulf haze: distant towers soften into the sky
fc.set_editor_property("fog_height_falloff", 0.18)
fc.set_editor_property("start_distance", 6000.0)
# Stage 14: the haze glows warm toward the low sun (directional inscattering, nearly free) and a
# thin second layer hugs the water, so the skyline sits in Gulf air instead of a clear void.
for _k, _v in (("directional_inscattering_exponent", 6.0), ("directional_inscattering_start_distance", 8000.0),
               ("directional_inscattering_luminance", unreal.LinearColor(0.42, 0.32, 0.22, 1.0)),
               ("fog_inscattering_luminance", unreal.LinearColor(0.50, 0.62, 0.78, 1.0))):
    try:
        fc.set_editor_property(_k, _v)
    except Exception as _e:  # noqa: BLE001
        log("fog property %s: %s" % (_k, _e))
try:
    _second = fc.get_editor_property("second_fog_data")
    _second.set_editor_property("fog_density", 0.02)
    _second.set_editor_property("fog_height_falloff", 0.6)
    _second.set_editor_property("fog_height_offset", -200.0)
    fc.set_editor_property("second_fog_data", _second)
except Exception as _e:  # noqa: BLE001
    log("second fog layer: %s" % _e)

ppv = spawn(unreal.PostProcessVolume, unreal.Vector(0, 0, 0), label="GlobalPostProcess", folder="Environment")
ppv.set_editor_property("unbound", True)
s = ppv.settings


def pp(name, value):
    s.set_editor_property("override_" + name, True)
    s.set_editor_property(name, value)


pp("auto_exposure_method", unreal.AutoExposureMethod.AEM_HISTOGRAM)
pp("auto_exposure_min_brightness", 4.5)     # EV100, interiors
pp("auto_exposure_max_brightness", 14.0)    # EV100, Florida sun
pp("auto_exposure_speed_up", 2.5)
pp("auto_exposure_speed_down", 2.4)
pp("auto_exposure_bias", 0.6)
pp("local_exposure_highlight_contrast_scale", 0.75)
pp("local_exposure_shadow_contrast_scale", 0.85)
pp("bloom_intensity", 0.55)
pp("vignette_intensity", 0.28)
pp("ambient_occlusion_intensity", 0.6)
pp("ambient_occlusion_radius", 90.0)
pp("color_saturation", unreal.Vector4(1.06, 1.04, 1.0, 1.0))
pp("color_contrast", unreal.Vector4(1.05, 1.05, 1.05, 1.0))
pp("white_temp", 6900.0)                    # above 6500 K warms the image (lower cools it)
pp("screen_space_reflection_intensity", 80.0)
pp("screen_space_reflection_quality", 60.0)
ppv.set_editor_property("settings", s)

# Inside the shop: the open sky is not visible, so cut sky (indirect) light that the coarse
# distance fields let through, and grade toward the warm-white of the fluorescent troffers.
inside = spawn(unreal.HeistInteriorVolume, P((188.0, 21.0, 1.7)), label="Interior_QuinteroPawn", folder="Environment")
inside.get_editor_property("box").set_box_extent(unreal.Vector(770.0, 1070.0, 170.0))

for name, loc, radius in (("Showroom", (188.0, 17.0, 1.7), 1100), ("BackRooms", (189.0, 27.5, 1.7), 900), ("Street", (188.0, 2.0, 2.0), 3000),
                          ("Bayshore", (-570.0, 50.0, 12.0), 15000), ("Calusa", (-462.0, 150.0, 12.0), 15000), ("Downtown", (-300.0, 0.0, 12.0), 15000),
                          ("DowntownEast", (-120.0, 100.0, 12.0), 12000), ("CoralWay", (250.0, 112.0, 6.0), 12000), ("Bay", (-700.0, 150.0, 4.0), 20000)):
    cap = spawn(unreal.SphereReflectionCapture, P(loc), label="Reflection_" + name, folder="Environment")
    cap.capture_component.set_editor_property("influence_radius", float(radius))

# ------------------------------------------------------------------ meshes
mesh_cache = {}


def mesh(name):
    if name not in mesh_cache:
        mesh_cache[name] = load_mesh(name)
        if not mesh_cache[name]:
            log("ERROR missing mesh " + name)
    return mesh_cache[name]


FOLDERS = {"SM_LP_Ground": "LasPalmas/Ground", "SM_LP_Markings": "LasPalmas/Ground", "SM_LP_": "LasPalmas/Buildings",
           "SM_StopSign": "LasPalmas/Street", "SM_CafeTable": "LasPalmas/Street", "SM_NewsBox": "LasPalmas/Street",
           "SM_TireStack": "LasPalmas/Street", "SM_BarberPole": "LasPalmas/Street",
           "SM_PawnShop": "QuinteroPawn/Architecture", "SM_Storefront": "QuinteroPawn/Architecture", "SM_Awning": "QuinteroPawn/Architecture",
           "SM_Lot_Ground": "Street", "SM_RoadMarkings": "Street", "SM_Street": "Street", "SM_Palm": "Street", "SM_Tree": "Street",
           "SM_Bus": "Street", "SM_Fire": "Street", "SM_Trash": "Street", "SM_Dumpster": "Street", "SM_DevBill": "Street", "SM_Wheel": "Street"}

# HLOD: buildings and ground tiles are instanced into HLOD actors that stand in for them beyond
# the streaming range (their lowest LOD at that distance); props are left out (culled by distance).
hlod_layer = None
try:
    for cand in ("/Game/Maps/PortAlamar_HLODLayer_Instanced", "/Game/Maps/HLOD_CityInstanced"):
        if eal.does_asset_exist(cand):
            hlod_layer = unreal.load_asset(cand)
            break
    if hlod_layer is None:
        hlod_layer = unreal.AssetToolsHelpers.get_asset_tools().create_asset("HLOD_CityInstanced", "/Game/Maps", unreal.HLODLayer, None)
    hlod_layer.set_editor_property("layer_type", unreal.HLODLayerType.INSTANCING)
    hlod_layer.set_editor_property("is_spatially_loaded", True)
    hlod_layer.set_editor_property("cell_size", 51200)
    hlod_layer.set_editor_property("loading_range", 400000.0)
    hlod_layer.set_editor_property("parent_layer", None)
    eal.save_loaded_asset(hlod_layer)
    log("HLOD layer %s ready" % hlod_layer.get_path_name())
except Exception as e:  # noqa: BLE001
    log("WARNING HLOD layer setup failed: %s" % e)
    hlod_layer = None

CITY_FOLDERS = {"SM_City_Ground": "City/Ground", "SM_City_Marks": "City/Ground", "SM_City_Water": "City/Environment", "SM_City_FarLand": "City/Environment",
                "SM_City_Mass": "City/Backdrop", "SM_City_Construction": "City/Backdrop", "SM_City_": "City/Buildings", "SM_House": "City/Houses",
                "SM_Car_": "City/Cars", "SM_StreetLight": "City/Street", "SM_TrafficSignal": "City/Street", "SM_StopSign": "City/Street",
                "SM_Palm": "City/Trees", "SM_RoyalPalm": "City/Trees", "SM_CoconutPalm": "City/Trees", "SM_TreeGrate": "City/Trees",
                "SM_ChainLink": "City/Edge", "SM_City_Riprap": "City/Coast", "SM_City_Island": "City/Coast", "SM_City_Causeway": "City/Coast",
                "SM_City_ShoreLand": "City/Coast", "SM_RoadBarrier": "City/Edge", "SM_FenceSign": "City/Edge"}

def vehicle_mesh(n):
    for p in ("/Game/Art/Vehicles/Meshes/%s/StaticMeshes/%s" % (n, n), "/Game/Art/Vehicles/Meshes/%s" % n):
        if eal.does_asset_exist(p):
            return unreal.load_asset(p)
    log("WARNING vehicle mesh missing %s (run Tools/Vehicles/ImportVehicles.py)" % n)
    return None


count = 0
parked = 0
signals = 0
for inst in LAYOUT["instances"]:
    if inst.get("vehicle"):
        # A parked car of the collection: swaps for a full drivable car when the player is near.
        vm = vehicle_mesh(inst["mesh"])
        if not vm:
            continue
        loc = list(inst["loc"])
        loc[2] += inst.get("lift", 0.8)
        a = spawn(unreal.HeistParkedCar, P(loc), yaw(inst["yaw"]), folder="City/Cars")
        a.set_actor_label("Parked_%s_%03d" % (inst["vehicle"], parked))
        a.set_editor_property("model_id", inst["vehicle"])
        a.set_editor_property("paint_index", int(inst.get("paint", 0)))
        mc = a.get_editor_property("mesh")
        mc.set_static_mesh(vm)
        mc.set_editor_property("ld_max_draw_distance", float(inst.get("cull") or 120.0) * 100.0)
        a.set_editor_property("enable_auto_lod_generation", False)
        parked += 1
        continue
    m = mesh(inst["mesh"])
    if not m:
        continue
    if inst.get("signal"):
        # A working signal for one approach (the traffic system switches its lamps).
        a = spawn(unreal.HeistTrafficSignal, P(inst["loc"]), yaw(inst["yaw"]), folder="City/Street")
        a.set_actor_label("Signal_%03d" % signals)
        a.get_editor_property("mesh").set_static_mesh(m)
        a.set_editor_property("enable_auto_lod_generation", False)
        signals += 1
        continue
    if inst.get("src") == "City":
        folder = next((f for k, f in CITY_FOLDERS.items() if inst["mesh"].startswith(k)), "City/Props")
    else:
        folder = next((f for k, f in FOLDERS.items() if inst["mesh"].startswith(k)), "QuinteroPawn/Props")
    a = spawn(unreal.StaticMeshActor, P(inst["loc"]), yaw(inst["yaw"]), folder=folder)
    a.set_actor_label("%s_%03d" % (inst["mesh"][3:], count))
    c = a.static_mesh_component
    c.set_static_mesh(m)
    for slot, mi_name in inst["overrides"].items():
        mi = unreal.load_asset("%s/MI_%s" % (MAT_DST, mi_name))
        if mi:
            c.set_material_by_name(slot, mi)
    size = LAYOUT["meshes"][inst["mesh"]]["size"]
    biggest = max(size)
    cull = inst.get("cull")
    if cull is None:
        cull = 25.0 if biggest < 0.35 else (50.0 if biggest < 1.0 else (120.0 if biggest < 3.0 else 0.0))
    if cull:
        c.set_editor_property("ld_max_draw_distance", cull * 100.0)
    if not inst["shadow"] or biggest < 0.12:
        c.set_editor_property("cast_shadow", False)
    if inst["collision"] == "none":
        # A named profile: plain set_collision_enabled is overwritten by the default BlockAll
        # profile when the level loads (water and markings were walkable because of that).
        c.set_collision_profile_name("NoCollision")
    if inst.get("always_loaded"):
        a.set_editor_property("is_spatially_loaded", False)
    if inst.get("hlod") and hlod_layer:
        a.set_editor_property("hlod_layer", hlod_layer)
    else:
        a.set_editor_property("enable_auto_lod_generation", False)   # not part of any HLOD
    if inst.get("physics"):
        c.set_editor_property("mobility", unreal.ComponentMobility.MOVABLE)
        c.set_collision_profile_name("PhysicsActor")
        c.set_simulate_physics(True)
        c.set_mass_override_in_kg("", float(inst["physics"]), True)
        c.set_editor_property("generate_overlap_events", False)
    count += 1
log("static meshes placed: %d, parked cars %d, traffic signals %d" % (count, parked, signals))

# ------------------------------------------------------------------ doors, usables, NPCs
for i, d in enumerate(LAYOUT["doors"]):
    a = spawn(unreal.HeistDoor, P(d["loc"]), yaw(d["yaw"]), "Door_%02d_%s" % (i, d["name"].replace(" ", "_")), "QuinteroPawn/Doors")
    leaf = mesh(d["leaf"])
    a.set_editor_property("leaf_mesh", leaf)
    a.get_editor_property("leaf").set_static_mesh(leaf)
    if d["frame"]:
        frame = mesh(d["frame"])
        a.set_editor_property("frame_mesh", frame)
        a.get_editor_property("frame").set_static_mesh(frame)
    a.set_editor_property("leaf_width", d["width"] * 100.0)
    a.set_editor_property("door_name", d["name"])
    a.set_editor_property("locked", d["locked"])
    if "opens_into" in d:
        # Which side of the door plane the leaf swings into (+1 = the actor's local +X side).
        ang = math.radians(d["yaw"])
        side = (d["opens_into"][0] - d["loc"][0]) * math.cos(ang) + (d["opens_into"][1] - d["loc"][1]) * math.sin(ang)
        a.set_editor_property("open_toward_x", 1.0 if side > 0 else -1.0)

for u in LAYOUT["usables"]:
    a = spawn(unreal.HeistUsableActor, P(u["loc"]), yaw(u["yaw"]), "Usable_" + u["id"], "QuinteroPawn/Gameplay")
    body = mesh(u["body"])
    a.set_editor_property("body_mesh", body)
    a.get_editor_property("body").set_static_mesh(body)
    if u.get("lid"):
        lid = mesh(u["lid"])
        a.set_editor_property("lid_mesh", lid)
        a.get_editor_property("lid").set_static_mesh(lid)
        off = P(u["lid_offset"], local=True)
        a.set_editor_property("lid_offset", off)
        a.get_editor_property("lid").set_editor_property("relative_location", off)
    a.set_editor_property("objective_only", bool(u.get("objective_only", False)))
    for key in ("prompt", "locked_prompt"):
        a.set_editor_property(key, u[key])
    a.set_editor_property("usable_id", u["id"])
    a.set_editor_property("required_flag", u["required_flag"])
    a.set_editor_property("spent_flag", u["spent_flag"])

for n in LAYOUT["npcs"]:
    loc = P(n["loc"])
    loc.z += 90.5  # capsule half height: NPCs do not simulate gravity, so feet must touch the floor
    a = spawn(unreal.HeistNPC, loc, yaw(n["yaw"]), "NPC_" + n["id"], "QuinteroPawn/Gameplay")
    a.set_editor_property("npc_id", n["id"])
    a.set_editor_property("display_name", n["name"])
    t = n.get("tint", [0.36, 0.12, 0.10])
    a.set_editor_property("body_tint", unreal.LinearColor(t[0], t[1], t[2], 1.0))
    if n.get("always"):
        a.set_editor_property("is_spatially_loaded", False)   # walks out of his own cell (tailing)

ps = LAYOUT["player_start"]
loc = P(ps["loc"])
loc.z += 92.0
start = spawn(unreal.PlayerStart, loc, yaw(ps["yaw"]), "PlayerStart_NewGame", "QuinteroPawn/Gameplay")
start.set_editor_property("player_start_tag", "NewGame")

for ar in LAYOUT["areas"]:
    lo, hi = P(ar["min"]), P(ar["max"])
    mn = unreal.Vector(min(lo.x, hi.x), min(lo.y, hi.y), min(lo.z, hi.z))
    mx = unreal.Vector(max(lo.x, hi.x), max(lo.y, hi.y), max(lo.z, hi.z))
    centre = unreal.Vector((mn.x + mx.x) / 2, (mn.y + mx.y) / 2, (mn.z + mx.z) / 2)
    a = spawn(unreal.HeistAreaVolume, centre, label="Area_" + ar["id"], folder="Gameplay")
    a.get_editor_property("box").set_box_extent(unreal.Vector((mx.x - mn.x) / 2, (mx.y - mn.y) / 2, (mx.z - mn.z) / 2))
    a.set_editor_property("area_id", ar["id"])
    a.set_editor_property("display_name", ar["name"])
    a.set_editor_property("discoverable", ar["discoverable"])

cube = unreal.load_asset("/Engine/BasicShapes/Cube")
for i, b in enumerate(LAYOUT["blockers"]):
    lo, hi = P(b["min"]), P(b["max"])
    centre = unreal.Vector((lo.x + hi.x) / 2, (lo.y + hi.y) / 2, (lo.z + hi.z) / 2)
    a = spawn(unreal.StaticMeshActor, centre, label="EdgeBlocker_%d" % i, folder="Gameplay")
    a.static_mesh_component.set_static_mesh(cube)
    a.set_actor_scale3d(unreal.Vector(abs(hi.x - lo.x) / 100, abs(hi.y - lo.y) / 100, abs(hi.z - lo.z) / 100))
    a.set_actor_hidden_in_game(True)
    a.static_mesh_component.set_editor_property("cast_shadow", False)
    a.static_mesh_component.set_collision_profile_name("BlockAll")

# Swimmable water: AHeistWaterBody boxes (the top is the surface), always loaded.
for i, w in enumerate(LAYOUT["water"]):
    lo, hi = P(w["min"]), P(w["max"])
    mn = unreal.Vector(min(lo.x, hi.x), min(lo.y, hi.y), min(lo.z, hi.z))
    mx = unreal.Vector(max(lo.x, hi.x), max(lo.y, hi.y), max(lo.z, hi.z))
    a = spawn(unreal.HeistWaterBody, unreal.Vector((mn.x + mx.x) / 2, (mn.y + mx.y) / 2, (mn.z + mx.z) / 2), label="Water_%d" % i, folder="City/Environment")
    a.get_editor_property("bounds").set_box_extent(unreal.Vector((mx.x - mn.x) / 2, (mx.y - mn.y) / 2, (mx.z - mn.z) / 2))
    a.set_editor_property("is_spatially_loaded", False)
log("water bodies: %d" % len(LAYOUT["water"]))

# Map data for the minimap and the pause map: every NPC, area and usable object, and the street grid
# for routes. Always loaded, so markers work for parts of the city that have not streamed in.
import sys as _sys
_sys.path.insert(0, os.path.join(ROOT, "Tools", "City"))
import CityPlan as _CP  # noqa: E402
_kind = unreal.HeistMapPointKind
_K_NPC = getattr(_kind, "NPC", None) or getattr(_kind, "Npc")
_K_AREA = getattr(_kind, "AREA", None) or getattr(_kind, "Area")
_K_OBJ = getattr(_kind, "OBJECT", None) or getattr(_kind, "Object")


def _point(pid, name, loc, kind):
    p = unreal.HeistMapPoint()
    p.set_editor_property("id", pid)
    p.set_editor_property("name", name)
    p.set_editor_property("location", loc)
    p.set_editor_property("kind", kind)
    return p


_points = []
for n in LAYOUT["npcs"]:
    _points.append(_point(n["id"], n["name"], P(n["loc"]), _K_NPC))
for ar in LAYOUT["areas"]:
    c = [(ar["min"][i] + ar["max"][i]) / 2 for i in range(3)]
    _points.append(_point(ar["id"], ar["name"], P(c), _K_AREA))
for u in LAYOUT["usables"]:
    _points.append(_point(u["id"], u.get("prompt", u["id"]), P(u["loc"]), _K_OBJ))
_streets = []
for st in _CP.STREETS:
    m = unreal.HeistMapStreet()
    if st.axis == "x":
        m.set_editor_property("along_x", True)
        m.set_editor_property("c", -st.c * 100.0)
        m.set_editor_property("lo", st.lo * 100.0)
        m.set_editor_property("hi", st.hi * 100.0)
    else:
        m.set_editor_property("along_x", False)
        m.set_editor_property("c", st.c * 100.0)
        m.set_editor_property("lo", -st.hi * 100.0)
        m.set_editor_property("hi", -st.lo * 100.0)
    _streets.append(m)
md = spawn(unreal.HeistMapData, unreal.Vector(0, 0, 0), label="MapData", folder="Gameplay")
md.set_editor_property("points", _points)
md.set_editor_property("streets", _streets)
md.set_editor_property("world_rect", unreal.Box2D(unreal.Vector2D(-120000.0, -135000.0), unreal.Vector2D(130000.0, 115000.0)))
md.set_editor_property("is_spatially_loaded", False)
log("map data: %d points, %d streets" % (len(_points), len(_streets)))

# ------------------------------------------------------------------ lights
for i, l in enumerate(LAYOUT["lights"]):
    cls = {"rect": unreal.RectLight, "spot": unreal.SpotLight, "point": unreal.PointLight}[l["type"]]
    rot = rot_from_dir(l["dir"]) if l["type"] != "point" else unreal.Rotator(0, 0, 0)
    a = spawn(cls, P(l["loc"]), rot, "Light_%02d_%s" % (i, l["type"]), "Lights")
    c = a.light_component
    c.set_editor_property("mobility", unreal.ComponentMobility.MOVABLE)
    c.set_editor_property("intensity_units", unreal.LightUnits.LUMENS)
    c.set_editor_property("intensity", float(l["lumens"]))
    c.set_editor_property("attenuation_radius", l["radius"] * 100.0)
    c.set_editor_property("use_temperature", True)
    c.set_editor_property("temperature", float(l["kelvin"]))
    c.set_editor_property("cast_shadows", bool(l["shadows"]))
    # Interior lights switch off when the player is far away (outdoor ones reach further).
    ly = l["loc"][1] - 10.0  # shop frame y (the shop lights are authored in that frame)
    outdoor = l.get("src") == "City" or ly < 0.3 or ly > 21.7 or l["loc"][2] > 4.0
    c.set_editor_property("max_draw_distance", 9000.0 if outdoor else 4500.0)
    c.set_editor_property("max_distance_fade_range", 1000.0)
    if l["type"] == "rect":
        c.set_editor_property("source_width", l["size"][0] * 100.0)
        c.set_editor_property("source_height", l["size"][1] * 100.0)
        c.set_editor_property("barn_door_angle", 75.0)
    if l["type"] == "spot":
        c.set_editor_property("inner_cone_angle", float(l["cone"][0]))
        c.set_editor_property("outer_cone_angle", float(l["cone"][1]))

# ------------------------------------------------------------------ review cameras (-HeistShots)
for cam in LAYOUT["cameras"]:
    eye, target = P(cam["loc"]), P(cam["target"])
    a = spawn(unreal.CameraActor, eye, unreal.MathLibrary.find_look_at_rotation(eye, target), cam["name"], "Review")
    a.camera_component.set_editor_property("field_of_view", float(cam["fov"]))
    a.camera_component.set_editor_property("constrain_aspect_ratio", False)
    a.tags = [cam["name"]]
    a.set_editor_property("is_spatially_loaded", False)  # review cameras are always loaded

unreal.EditorLoadingAndSavingUtils.save_dirty_packages(True, True)
log("PortAlamar saved")
log("BUILD_DONE")
