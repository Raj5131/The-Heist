"""Build Quintero Pawn & Loan (the starting building) and its block, export to Unreal.

  /Applications/Blender.app/Contents/MacOS/Blender -b --python Tools/City/BuildPawnShop.py

Writes:
  ArtSource/City/Meshes/SM_<Asset>.glb   one file per unique mesh (reused by many placements)
  ArtSource/City/PawnShopLayout.json     placements, lights, doors, NPCs, triggers, cameras
  ArtSource/City/PawnShop.blend          the assembled block, for editing by hand

Layout coordinates are metres in the shop frame (x east, y north, z up, yaw CCW from +x).
SHOP_ORIGIN puts the shop into the Port Alamar city frame (see Docs/CITY_DESIGN.md);
Tools/City/BuildPortAlamar.py converts everything to Unreal units and axes.
"""
import json
import math
import os
import sys

import bpy

HERE = os.path.dirname(os.path.abspath(__file__))
sys.path.insert(0, HERE)
import blender_kit  # noqa: E402
import PawnShopAssets as A  # noqa: E402

ROOT = os.path.abspath(os.path.join(HERE, "..", ".."))
OUT = os.path.join(ROOT, "ArtSource", "City")
MESH_DIR = os.path.join(OUT, "Meshes")
os.makedirs(MESH_DIR, exist_ok=True)

# Corner of Avenida Flores and 8th Street, Las Palmas (city frame, metres from the city centre).
SHOP_ORIGIN = (180.0, 10.0, 0.0)

# ---------------------------------------------------------------- scene setup
bpy.ops.wm.read_factory_settings(use_empty=True)
scene = bpy.context.scene
scene.unit_settings.system = "METRIC"
assets_coll = bpy.data.collections.new("Assets")
layout_coll = bpy.data.collections.new("Layout")
scene.collection.children.link(assets_coll)
scene.collection.children.link(layout_coll)

objects = {}
for builder in A.ALL:
    asset = builder()
    obj = asset.finish(assets_coll)
    objects[obj.name] = obj

# ---------------------------------------------------------------- layout
instances, doors, usables, npcs, lights, cameras, areas, blockers = [], [], [], [], [], [], [], []


# Orientation rule: every asset's front faces local -Y, so yaw 0 faces south (-Y), 90 faces
# east (+X, i.e. hangs on a west wall), -90 faces west (on an east wall), 180 faces north.
def place(mesh, x, y, z=0.0, yaw=0.0, overrides=None, physics=None, cull=None, shadow=True, collision="complex", scale=(1, 1, 1)):
    assert mesh in objects, mesh
    instances.append(dict(mesh=mesh, loc=[x, y, z], yaw=yaw, scale=list(scale), overrides=overrides or {},
                          physics=physics, cull=cull, shadow=shadow, collision=collision))


def leaf_yaw(dx, dy):
    """Door leaves are modelled running along -Y from the hinge; yaw that points them at (dx, dy)."""
    return math.degrees(math.atan2(dy, dx)) + 90.0


def door(leaf, frame, x, y, dx, dy, width, name, opens_into, locked=False, z=0.0):
    """opens_into: a point in the space the door swings into. Room doors swing into their room;
    doors to the outside (entrances, the back exit) swing out, away from the building."""
    doors.append(dict(leaf=leaf, frame=frame, loc=[x, y, z], yaw=leaf_yaw(dx, dy), width=width, name=name, locked=locked,
                      opens_into=list(opens_into)))


def light(kind, x, y, z, lumens, kelvin=4000, radius=8.0, shadows=False, direction=(0, 0, -1), size=(0.5, 1.1), cone=(30, 55)):
    lights.append(dict(type=kind, loc=[x, y, z], lumens=lumens, kelvin=kelvin, radius=radius, shadows=shadows,
                       dir=list(direction), size=list(size), cone=list(cone)))


def camera(name, eye, target, fov=70):
    cameras.append(dict(name=name, loc=list(eye), target=list(target), fov=fov))


# Architecture
place("SM_PawnShop_Shell", 0, 0)
place("SM_PawnShop_Ceiling", 0, 0, shadow=False, collision="none")
place("SM_Storefront", 0, 0)
place("SM_Awning", 0, 0)
place("SM_Lot_Ground", 0, 0)
place("SM_RoadMarkings", 0, 0, shadow=False, collision="none")

# Storefront double door (hinges at the jambs) and the interior doors.
door("SM_Door_GlassLeaf", None, 7.1, 0.12, 1, 0, 0.9, "front door", opens_into=(8.0, -2.5))          # out to the street
door("SM_Door_GlassLeaf", None, 8.9, 0.12, -1, 0, 0.9, "front door", opens_into=(8.0, -2.5))
door("SM_Door_InteriorLeaf", "SM_DoorFrame_Interior", 12.3, 13.075, 1, 0, 0.9, "back room door", opens_into=(12.7, 15.5))   # into the back hall
door("SM_Door_InteriorLeaf", "SM_DoorFrame_Interior", 11.675, 14.4, 0, 1, 0.9, "office door", opens_into=(9.5, 15.5))
door("SM_Door_InteriorLeaf", "SM_DoorFrame_Interior", 11.675, 20.5, 0, -1, 0.9, "storage room door", opens_into=(9.0, 21.0))
door("SM_Door_InteriorLeaf", "SM_DoorFrame_Narrow", 13.825, 14.3, 0, 1, 0.8, "restroom door", opens_into=(15.0, 15.2))
door("SM_Door_MetalLeaf", None, 12.25, 21.9, 1, 0, 1.0, "back door", opens_into=(12.7, 24.0))           # out to the alley

# Facade details.
for x in (5.2, 8.0, 10.8):
    place("SM_GooseneckLamp", x, -0.03, 6.75, yaw=0, cull=None)
place("SM_NeonOpen", 12.6, 0.42, 2.05, yaw=0, shadow=False)
place("SM_Downspout", 0.6, 22.0, 0, yaw=180)
place("SM_Downspout", 15.4, 22.0, 0, yaw=180)
place("SM_ElectricMeter", -0.0, 19.5, 0, yaw=-90)
place("SM_WallPack", 12.75, 22.0, 2.6, yaw=180)
place("SM_RoofAC", 4.5, 15.0, A.ROOF)
place("SM_RoofAC", 10.5, 17.5, A.ROOF)
place("SM_ExitSign", 8.0, 0.4, 3.0, yaw=180, shadow=False)
place("SM_ExitSign", 12.75, 21.6, 2.4, yaw=0, shadow=False)

# --- Showroom ---------------------------------------------------------------
place("SM_FloorMat", 8.0, 1.0, collision="none", shadow=False)
for x in (4.1, 5.9, 7.7, 9.5, 11.3):
    place("SM_DisplayCase", x, 9.6)
place("SM_DisplayCase", 2.9, 10.8, yaw=-90)
place("SM_DiveHelmet", 2.9, 10.8, 1.0, yaw=-45)
place("SM_WorkCounter", 9.4, 12.63, yaw=0)
place("SM_Register", 9.0, 12.55, 0.94, yaw=0)
for x in (2.0, 3.25, 4.5, 5.75):
    place("SM_WallCase", x, 12.73)
place("SM_CCTVMonitor", 10.0, 12.75, 0.94, yaw=0, overrides={})
place("SM_TV_Wall", 15.68, 10.2, 2.45, yaw=-90)

# Guitar wall (west): slatwall, hanging guitars, amps below.
for k in range(6):
    place("SM_SlatwallPanel", 0.27, 1.6 + k * 1.2 + 0.6, yaw=-90, collision="none")
guitar_paints = ["Guitar_Red", "Guitar_Black", "Guitar_White", "Guitar_Teal", "Guitar_Red", "Guitar_Black"]
for k in range(8):
    y = 2.0 + k * 0.85
    if k % 3 == 1:
        place("SM_Guitar_Acoustic", 0.36, y, 2.35, yaw=90)
    else:
        place("SM_Guitar_Electric", 0.36, y, 2.35, yaw=90, overrides={"Guitar_Body": guitar_paints[k % len(guitar_paints)]})
for y in (2.4, 4.6, 6.8):
    place("SM_Amp", 0.6, y, 0.0, yaw=90)

# Electronics wall (east).
for k in range(6):
    place("SM_WallShelf", 15.48, 1.9 + k * 1.22, yaw=-90)
tv_rows = [(1.97, "SM_TV_Flat"), (1.51, "SM_TV_Flat")]
for k in range(6):
    y = 1.9 + k * 1.22
    place("SM_TV_Flat" if k % 2 == 0 else "SM_TV_CRT", 15.45, y, 1.98 if k % 2 == 0 else 1.52, yaw=-90)
    place("SM_SpeakerTower" if k % 3 == 0 else "SM_GameConsole", 15.45, y - 0.3, 0.145, yaw=-90)
    place("SM_Laptop", 15.45, y + 0.25, 1.065, yaw=-90 + 10 * k)
    place("SM_GameConsole", 15.45, y + 0.2, 0.605, yaw=-90)

# Centre islands: tools.
for cx in (5.6, 10.4):
    for cy in (4.4, 5.6):
        place("SM_Gondola", cx, cy, yaw=90)
        for side in (-1, 1):
            place("SM_ToolCase", cx + side * 0.26, cy - 0.25, 0.47, yaw=90 if side > 0 else -90,
                  overrides={"Plastic_Case": "Plastic_CaseRed" if (cy > 5) else "Plastic_CaseTeal"})
            place("SM_PowerDrill", cx + side * 0.25, cy + 0.3, 0.92, yaw=90 + side * 90,
                  overrides={"Plastic_Case": "Plastic_CaseTeal" if cx < 8 else "Plastic_CaseRed"})
            place("SM_Box_Small", cx + side * 0.25, cy + 0.15, 0.135, yaw=90, physics=4.0)
place("SM_OutboardMotor", 13.4, 2.1, 0, yaw=-130)
for k, (x, y) in enumerate(((14.6, 11.6), (14.85, 11.35), (14.35, 11.3))):
    place("SM_DiveTank", x, y, 0, yaw=k * 40, physics=14.0)
place("SM_Jukebox", 1.0, 11.9, 0, yaw=60)
place("SM_PottedPalm", 1.05, 0.95, 0)
place("SM_PottedPalm", 14.95, 0.95, 0)
for x, y in ((2.5, 7.0), (13.5, 7.0), (8.0, 12.4)):
    place("SM_SecurityDome", x, y, A.CEIL, shadow=False, collision="none")

# Wall graphics (posters are flat cards on the walls).
POSTERS = [("Poster_WeBuy", 0.29, 10.6, 1.7, 90), ("Poster_Fight", 15.71, 12.0, 1.7, -90), ("Poster_Layaway", 7.3, 12.97, 1.8, 0),
           ("Poster_NoRefunds", 10.95, 12.97, 1.9, 0)]

# --- Back rooms ---------------------------------------------------------------
place("SM_Desk", 9.0, 17.7, yaw=180)
place("SM_OfficeChair", 9.0, 18.45, yaw=180, physics=12.0)
place("SM_Safe", 7.0, 18.45, yaw=90)
place("SM_FilingCabinet", 11.2, 18.55, yaw=-90)
place("SM_FilingCabinet", 11.2, 17.85, yaw=-90)
place("SM_CCTVMonitor", 9.55, 17.95, 0.76, yaw=200)
place("SM_DeskLamp", 8.35, 17.95, 0.76, yaw=-30)
place("SM_CorkBoard", 6.53, 16.0, 1.55, yaw=90)
place("SM_Box_Medium", 7.1, 13.7, 0, yaw=10, physics=6.0)
usables.append(dict(id="Lockbox", body="SM_Lockbox_Body", lid="SM_Lockbox_Lid", lid_offset=[0, 0.13, 0.1],
                    loc=[9.0, 17.55, 0.763], yaw=0, prompt="Open the lockbox", locked_prompt="Rosa's lockbox. Locked.",
                    required_flag="Rosa_Intro", spent_flag="Item_TruckKeys"))

# Storage room: racks along the west and north walls, boxes everywhere, a few loose.
for y in (14.3, 16.2, 18.1, 20.0):
    place("SM_StorageShelf", 0.6, y, yaw=90)
for x in (2.6, 4.5, 8.6):
    place("SM_StorageShelf", x, 21.4, yaw=180)
box_kinds = ["SM_Box_Small", "SM_Box_Medium", "SM_Box_Large", "SM_PlasticBin"]
k = 0
for y in (14.3, 16.2, 18.1, 20.0):
    for z in (0.225, 0.975, 1.725):
        for dy in (-0.5, 0.35):
            kind = box_kinds[k % 4]
            k += 1
            if kind == "SM_Box_Large" and z > 1.5:
                kind = "SM_Box_Small"
            place(kind, 0.62, y + dy, z, yaw=-90 + (k * 7) % 20 - 10, cull=30.0)
for x in (2.6, 4.5, 8.6):
    for z in (0.225, 0.975):
        for dx in (-0.45, 0.4):
            kind = box_kinds[k % 4]
            k += 1
            place(kind, x + dx, 21.38, z, yaw=180 + (k * 11) % 24 - 12, cull=30.0)
for i, (x, y, kind, mass) in enumerate(((3.4, 15.4, "SM_Box_Large", 9.0), (3.9, 15.9, "SM_Box_Medium", 6.0), (3.5, 16.6, "SM_Box_Small", 3.0),
                                        (4.2, 18.6, "SM_PlasticBin", 4.0), (3.1, 19.6, "SM_Box_Medium", 6.0), (9.8, 20.3, "SM_Box_Large", 9.0))):
    place(kind, x, y, 0.0, yaw=i * 23.0, physics=mass)
place("SM_Box_Small", 3.45, 15.4, 0.5, yaw=31, physics=3.0)
place("SM_DiveTank", 5.6, 20.9, 0, physics=14.0)
place("SM_WaterHeater", 5.9, 21.3)

# Hall, restroom and break nook.
place("SM_WaterCooler", 13.45, 17.2, yaw=-90)
place("SM_Toilet", 15.35, 15.6, yaw=-90)
place("SM_WallSink", 14.75, 16.5, yaw=0)
place("SM_Kitchenette", 15.45, 19.0, yaw=-90)
place("SM_MiniFridge", 15.45, 20.6, yaw=-90)
place("SM_Box_Small", 14.4, 21.3, 0, yaw=12, physics=3.0)

# --- Street ---------------------------------------------------------------------
for x in (-6.0, 22.0):
    place("SM_StreetLight", x, -3.0, 0, yaw=0)
for x in (-2.5, 18.5):
    place("SM_TreeGrate", x, -2.0, 0, collision="none")
    place("SM_PalmTree", x, -2.0, 0, yaw=x * 13)
for x in (-12.0, 2.0, 16.0, 30.0):
    place("SM_PalmTree_Short" if x % 4 else "SM_PalmTree", x, -18.0, 0, yaw=x * 7)
place("SM_PalmTree", -7.0, 11.0, 0.13, yaw=40)
place("SM_BusStop", 3.6, -2.75, 0, yaw=0)
place("SM_FireHydrant", 16.6, -3.05, 0)
place("SM_TrashBin", 6.4, -2.6, 0, physics=12.0)
place("SM_StreetSignPole", -13.4, -3.2, 0)
place("SM_Dumpster", 3.0, 24.4, 0, yaw=180)
place("SM_DevBillboard", 9.0, -24.0, 0, yaw=180)
for k in range(6):
    place("SM_WheelStop", -12.2 + k * 2.6, 20.0, -0.02)

# ---------------------------------------------------------------- lights
# Showroom: 2x4 fluorescent troffers on the 0.6 x 1.2 grid. Each has a mesh; the light comes
# from rect lights (one per pair of fixtures keeps the count low for performance).
for x in (2.95, 7.75, 12.55):
    for y in (2.45, 5.45, 8.45, 11.45):
        place("SM_CeilingTroffer", x, y, A.CEIL, shadow=False, collision="none")
for x in (2.95, 7.75, 12.55):
    for y in (3.95, 9.95):
        light("rect", x, y, A.CEIL - 0.03, 7600, kelvin=4300, radius=9.0, shadows=(x == 7.75), size=(0.55, 3.0))
# Counter accent so Rosa reads well, and the case LEDs.
light("spot", 7.6, 8.6, A.CEIL - 0.05, 900, kelvin=3500, radius=6.0, shadows=True, direction=(0, 0.45, -1), cone=(25, 50))
light("point", 7.7, 9.6, 0.95, 120, kelvin=5000, radius=3.0)
# Back rooms.
for x, y in ((9.0, 16.0), (12.75, 15.6), (12.75, 20.4), (3.3, 15.6), (3.3, 19.8), (14.8, 14.9), (14.8, 19.0)):
    place("SM_CeilingTroffer", x, y, A.CEIL, shadow=False, collision="none")
    light("rect", x, y, A.CEIL - 0.03, 3800, kelvin=4000, radius=6.0, shadows=(x, y) in ((9.0, 16.0), (3.3, 15.6)), size=(0.55, 1.1))
light("point", 8.55, 17.95, 1.1, 300, kelvin=2700, radius=3.0, shadows=True)  # desk lamp
# Exterior: sign lamps, wall pack, streetlights.
for x in (5.2, 8.0, 10.8):
    light("spot", x, -0.62, 6.62, 1400, kelvin=3000, radius=5.0, direction=(0, 0.55, -1), cone=(20, 45))
light("spot", 12.75, 21.8, 2.5, 1800, kelvin=4500, radius=10.0, direction=(0, 1, -0.6), cone=(40, 70))
for x in (-6.0, 22.0):
    light("spot", x, -5.45, 8.35, 12000, kelvin=4000, radius=24.0, shadows=False, direction=(0, 0, -1), cone=(55, 75))
light("point", 12.6, 0.3, 2.05, 200, kelvin=2200, radius=3.5)  # neon glow spill

# ---------------------------------------------------------------- gameplay actors
npcs.append(dict(id="Rosa", name="Rosa Quintero", loc=[7.2, 10.85, 0.0], yaw=-90))
player_start = dict(loc=[8.0, 1.7, 0.0], yaw=90)
areas.append(dict(id="QuinteroPawn", name="Quintero Pawn & Loan, Las Palmas", min=[0.4, 0.4, 0], max=[15.6, 12.9, 3.2], discoverable=True))
# The whole avenue counts as "outside on Avenida Flores", whichever door Eli leaves by.
areas.append(dict(id="AvenidaFlores", name="Avenida Flores, Las Palmas", min=[-160, -19.0, -0.6], max=[160, -0.7, 4], discoverable=True))
areas.append(dict(id="BackAlley", name="Back alley, Las Palmas", min=[-14, 22.3, -0.4], max=[30, 27, 4], discoverable=False))
# The edge of the playable area is defined by the Las Palmas street (BuildLasPalmas.py).

# ---------------------------------------------------------------- review cameras
camera("HeistShot_01_Street", (-6.0, -13.5, 1.7), (8.0, 0.0, 3.4), 72)
camera("HeistShot_02_Entrance", (8.4, 1.0, 1.65), (6.5, 11.0, 1.1), 78)
camera("HeistShot_03_GuitarWall", (6.0, 2.6, 1.6), (0.4, 5.4, 1.7), 70)
camera("HeistShot_04_Counter", (10.2, 7.0, 1.55), (6.8, 12.3, 1.0), 70)
camera("HeistShot_05_Electronics", (9.0, 3.0, 1.6), (15.5, 6.5, 1.3), 72)
camera("HeistShot_06_Office", (11.3, 13.7, 1.7), (8.0, 18.2, 0.8), 80)
camera("HeistShot_07_Storage", (6.0, 20.8, 1.8), (1.0, 15.0, 0.9), 80)
camera("HeistShot_08_Aerial", (-22.0, -32.0, 15.0), (8.0, 8.0, 2.0), 60)
camera("HeistShot_09_Mural", (31.0, -8.0, 1.8), (16.0, 11.0, 2.6), 70)

# ---------------------------------------------------------------- posters as tiny meshes
# A poster is a 0.6 x 0.8 card; build one mesh per image so it can reuse the graphic slot.
for slot, x, y, z, yaw in POSTERS:
    name = "Poster_" + slot.split("_", 1)[1]
    if "SM_" + name not in objects:
        a = blender_kit.Asset(name)
        a.box((0.62, 0.006, 0.82), (0, 0.003, 0), "Paper")
        a.quad(0.6, 0.8, loc=(0, -0.001, 0), material=slot)
        objects["SM_" + name] = a.finish(assets_coll)
    place("SM_" + name, x, y, z, yaw=yaw, shadow=False, collision="none")

# ---------------------------------------------------------------- export
def export(obj):
    for o in bpy.context.view_layer.objects:
        o.select_set(False)
    obj.select_set(True)
    bpy.context.view_layer.objects.active = obj
    path = os.path.join(MESH_DIR, obj.name + ".glb")
    bpy.ops.export_scene.gltf(filepath=path, export_format="GLB", use_selection=True, export_apply=True,
                              export_yup=True, export_materials="EXPORT", export_normals=True, export_texcoords=True,
                              export_tangents=False, export_animations=False, export_cameras=False, export_lights=False)
    return path


used = {i["mesh"] for i in instances} | {d["leaf"] for d in doors} | {d["frame"] for d in doors if d["frame"]}
used |= {u["body"] for u in usables} | {u["lid"] for u in usables}
mesh_info = {}
for name in sorted(used):
    obj = objects[name]
    export(obj)
    mesh_info[name] = dict(tris=blender_kit.tri_count(obj), hash=blender_kit.mesh_hash(obj), slots=[m.name for m in obj.data.materials],
                           size=[round(v, 3) for v in obj.dimensions])

# Assemble the block in the .blend (linked duplicates share mesh data).
for inst in instances:
    o = objects[inst["mesh"]].copy()
    o.location = inst["loc"]
    o.rotation_euler = (0, 0, math.radians(inst["yaw"]))
    layout_coll.objects.link(o)
for d in doors:
    for key in ("leaf", "frame"):
        if d[key]:
            o = objects[d[key]].copy()
            o.location = d["loc"]
            o.rotation_euler = (0, 0, math.radians(d["yaw"]))
            layout_coll.objects.link(o)
assets_coll.hide_viewport = True
assets_coll.hide_render = True

manifest = dict(
    units="metres; shop frame x east, y north, z up; yaw degrees counter-clockwise from +x",
    shop_origin=list(SHOP_ORIGIN), meshes=mesh_info, instances=instances, doors=doors, usables=usables, npcs=npcs,
    player_start=player_start, areas=areas, blockers=blockers, lights=lights, cameras=cameras,
    sun=dict(dir=[0.42, 0.78, -0.46], lux=75000.0, kelvin=5200),
)
with open(os.path.join(OUT, "PawnShopLayout.json"), "w") as f:
    json.dump(manifest, f, indent=1)
bpy.ops.wm.save_as_mainfile(filepath=os.path.join(OUT, "PawnShop.blend"))

total = sum(mesh_info[i["mesh"]]["tris"] for i in instances)
print("HEIST_BLENDER meshes=%d instances=%d doors=%d lights=%d placed_tris=%d" % (len(mesh_info), len(instances), len(doors), len(lights), total))
for n, info in sorted(mesh_info.items(), key=lambda kv: -kv[1]["tris"])[:12]:
    print("HEIST_MESH %-28s tris=%6d size=%s" % (n, info["tris"], info["size"]))
