"""Build Avenida Flores through Las Palmas around the pawn shop, and export it for Unreal.

  /Applications/Blender.app/Contents/MacOS/Blender -b --python Tools/City/BuildLasPalmas.py

Every building comes from LasPalmasData.BUILDINGS through one generator, so the street has
real variety (bays, parapets, colours, signs, awnings, upper floors, damage) without
hand-modelling each block. Writes:
  ArtSource/City/Meshes/SM_LP_*.glb            buildings, ground chunks, markings, new props
  ArtSource/City/LasPalmasLayout.json          placements, triggers and the edge of the playable area
  ArtSource/City/LasPalmas.blend               the assembled street, for editing by hand
Run BuildPawnShop.py first (this street reuses its palms, streetlights and furniture).
"""
import json
import math
import os
import sys

import bpy

HERE = os.path.dirname(os.path.abspath(__file__))
sys.path.insert(0, HERE)
import blender_kit  # noqa: E402
from blender_kit import Asset  # noqa: E402
import LasPalmasData as LP  # noqa: E402
import lowrise_kit  # noqa: E402
from lowrise_kit import GROUND_H, UPPER_H  # noqa: E402

ROOT = os.path.abspath(os.path.join(HERE, "..", ".."))
OUT = os.path.join(ROOT, "ArtSource", "City")
MESH_DIR = os.path.join(OUT, "Meshes")
SHOP_LAYOUT = json.load(open(os.path.join(OUT, "PawnShopLayout.json")))

bpy.ops.wm.read_factory_settings(use_empty=True)
coll = bpy.data.collections.new("Assets")
layout_coll = bpy.data.collections.new("Layout")
bpy.context.scene.collection.children.link(coll)
bpy.context.scene.collection.children.link(layout_coll)
objects = {}
instances, areas = [], []



def finish(asset):
    obj = asset.finish(coll)
    objects[obj.name] = obj
    return obj.name


def place(mesh, x, y, z=0.0, yaw=0.0, physics=None, cull=None, shadow=True, collision="complex", overrides=None):
    instances.append(dict(mesh=mesh, loc=[x, y, z], yaw=yaw, scale=[1, 1, 1], overrides=overrides or {},
                          physics=physics, cull=cull, shadow=shadow, collision=collision))



# ===================================================================== buildings (lowrise_kit)
def exposed_sides(b):
    """(left, right) as seen from the street: True when that side wall faces a street or lot."""
    same = [o for o in LP.BUILDINGS if o["side"] == b["side"] and o is not b]
    if b["side"] == "N":
        same.append(dict(x0=0.0, x1=16.0))  # the pawn shop
    west = not any(abs(o["x1"] - b["x0"]) < 1.2 for o in same)
    east = not any(abs(o["x0"] - b["x1"]) < 1.2 for o in same)
    return (west, east) if b["side"] == "N" else (east, west)



def build_building(b):
    """Avenida Flores buildings: the kit plus this street's murals, tags and open side walls."""
    b = dict(b, exposed=exposed_sides(b), side_mural=LP.SIDE_MURALS.get(b["id"]), graffiti=LP.GRAFFITI.get(b["id"]))
    return lowrise_kit.build_building(b)



# ===================================================================== new props
def build_stop_sign():
    a = Asset("StopSign")
    a.cylinder(0.035, 2.6, loc=(0, 0, 1.3), material="Metal_Brushed", segments=10)
    a.cylinder(0.38, 0.02, loc=(0, 0.02, 2.35), material="Metal_Brushed", rot=(90, 0, 0), segments=8)
    a.quad(0.76, 0.76, loc=(0, 0.009, 2.35), material="StopSign")
    return a


def build_barber_pole():
    a = Asset("BarberPole")
    a.box((0.12, 0.16, 0.9), (0, 0.08, 0.0), "Metal_Chrome", bevel=0.02)
    for k, mat in enumerate(("Paint_Red", "Plastic_White", "Paint_Blue", "Plastic_White", "Paint_Red", "Plastic_White", "Paint_Blue")):
        a.cylinder(0.08, 0.1, loc=(0, -0.08, -0.3 + k * 0.1), material=mat, segments=16)
    a.sphere(0.09, loc=(0, -0.08, 0.42), material="Metal_Chrome", segments=16, rings=8)
    a.sphere(0.09, loc=(0, -0.08, -0.4), material="Metal_Chrome", segments=16, rings=8)
    return a


def build_tire_stack():
    a = Asset("TireStack")
    for k in range(4):
        a.torus(0.26, 0.11, loc=(0, 0, 0.11 + k * 0.22), material="Rubber_Black", seg=20, ring=8)
    return a


def build_cafe_table():
    a = Asset("CafeTable")
    a.cylinder(0.4, 0.03, loc=(0, 0, 0.74), material="Metal_PaintedBlack", segments=24)
    a.cylinder(0.03, 0.72, loc=(0, 0, 0.37), material="Metal_PaintedBlack", segments=10)
    a.cylinder(0.25, 0.03, loc=(0, 0, 0.015), material="Metal_PaintedBlack", segments=16)
    a.cylinder(0.02, 2.3, loc=(0, 0, 1.15), material="Metal_Brushed", segments=8)
    a.cylinder(1.25, 0.45, loc=(0, 0, 2.2), material="Fabric_AwningRed", radius2=0.05, segments=8)
    for ang in (0, 180):
        r = math.radians(ang)
        cx, cy = math.cos(r) * 0.65, math.sin(r) * 0.65
        a.box((0.42, 0.42, 0.04), (cx, cy, 0.45), "Metal_PaintedBlack", bevel=0.01)
        a.box((0.42, 0.04, 0.45), (cx + math.cos(r) * 0.2, cy, 0.7), "Metal_PaintedBlack", bevel=0.01, rot=(0, 0, ang + 90))
        for dx in (-0.18, 0.18):
            for dy in (-0.18, 0.18):
                a.cylinder(0.015, 0.45, loc=(cx + dx, cy + dy, 0.225), material="Metal_PaintedBlack", segments=6)
    return a


def build_news_box():
    a = Asset("NewsBox")
    a.box((0.45, 0.4, 0.95), (0, 0, 0.6), "Paint_Blue", bevel=0.02)
    a.box((0.38, 0.02, 0.3), (0, -0.2, 0.85), "Glass_Clear")
    for x in (-0.18, 0.18):
        a.box((0.05, 0.3, 0.15), (x, 0, 0.075), "Metal_PaintedBlack", bevel=0.01)
    return a


def build_fence():
    """10 m of chain-link: galvanised posts and top rail, a masked wire-mesh panel."""
    a = Asset("ChainLink_10m")
    for k in range(5):
        a.cylinder(0.035, 1.95, loc=(k * 2.5, 0, 0.975), material="Metal_Brushed", segments=10)
    a.cylinder(0.025, 10.0, loc=(5.0, 0, 1.9), material="Metal_Brushed", rot=(0, 90, 0), segments=10)
    a.quad(10.0, 1.85, loc=(5.0, 0, 0.95), material="ChainLink", uv=(0, 0, 10.0, 1.85), lift=0.0)
    return a


def build_fence_sign():
    a = Asset("FenceSign")
    a.box((1.24, 0.02, 0.64), (0, 0.02, 0), "Metal_PaintedGrey", bevel=0.005)
    a.quad(1.2, 0.6, loc=(0, 0.0, 0), material="Sign_NoTrespass")
    return a


def build_hedge():
    """A clipped sea-grape hedge, 2.4 m long."""
    a = Asset("Hedge")
    for k in range(4):
        a.sphere(0.55, loc=(-0.9 + k * 0.6, 0, 0.45), material="Foliage_Hedge", scale=(1.1, 0.75, 0.85), segments=14, rings=8)
    return a


def build_croton_planter():
    a = Asset("CrotonPlanter")
    a.box((1.2, 0.5, 0.5), (0, 0, 0.25), "Concrete_Curb", bevel=0.03)
    a.span(-0.56, 0.56, -0.21, 0.21, 0.45, 0.48, "Mulch")
    for k in range(3):
        a.sphere(0.28, loc=(-0.36 + k * 0.36, 0, 0.7), material="Foliage_Croton" if k != 1 else "Foliage_Hedge", scale=(1, 0.8, 1.1), segments=12, rings=8)
    return a


def build_road_barrier():
    """12 m of concrete jersey barriers with a ROAD CLOSED board: the edge of the built city."""
    a = Asset("RoadBarrier")
    prof = [(-0.3, 0.0), (0.3, 0.0), (0.3, 0.08), (0.12, 0.33), (0.08, 0.82), (-0.08, 0.82), (-0.12, 0.33), (-0.3, 0.08)]
    for k in range(4):
        a.prism([(z, x) for x, z in prof], 2.9, loc=(0, -4.5 + k * 3.0, 0), material="Concrete_Curb", rot=(0, -90, 0), bevel=0.02)
    for y in (-1.6, 1.6):
        a.box((0.1, 0.1, 2.0), (0.0, y, 1.0), "Metal_PaintedGrey", bevel=0.01)
    a.box((0.06, 3.3, 0.85), (0.0, 0.0, 1.75), "Metal_PaintedGrey", bevel=0.01)
    a.quad(3.2, 0.8, loc=(-0.031, 0.0, 1.75), rot=(0, 0, -90), material="Sign_RoadClosed")
    a.quad(3.2, 0.8, loc=(0.031, 0.0, 1.75), rot=(0, 0, 90), material="Sign_RoadClosed")
    return a


# ===================================================================== ground and markings
X0, X1 = LP.EXTENT_X
Y0, Y1 = LP.EXTENT_Y
C8, C9 = LP.CROSS_STREETS["8th St"], LP.CROSS_STREETS["9th St"]
FN, FS = LP.NORTH_FACE_Y, LP.SOUTH_FACE_Y
SEG = [(X0, C8[0] - 0.16), (C8[1] + 0.16, C9[0] - 0.16), (C9[1] + 0.16, X1)]   # avenue stretches between cross streets
RECTS = []


def rect(x0, x1, y0, y1, ztop, mat, thick=0.3, bevel=0.0):
    RECTS.append((x0, x1, y0, y1, ztop - thick, ztop, mat, bevel))


rect(X0, X1, *LP.AVENUE_Y, -0.15, "Asphalt_Road", 0.45)
for cx0, cx1 in (C8, C9):
    rect(cx0, cx1, Y0, LP.AVENUE_Y[0], -0.15, "Asphalt_Road", 0.45)
    rect(cx0, cx1, LP.AVENUE_Y[1], Y1, -0.15, "Asphalt_Road", 0.45)
    for side_x in ((cx0 - 0.16, cx0), (cx1, cx1 + 0.16)):
        rect(side_x[0], side_x[1], LP.AVENUE_Y[1] + 0.16, Y1, 0.0, "Concrete_Curb", 0.45, 0.02)
        rect(side_x[0], side_x[1], Y0, LP.AVENUE_Y[0] - 0.16, 0.0, "Concrete_Curb", 0.45, 0.02)
for sx0, sx1 in SEG:
    rect(sx0, sx1, LP.AVENUE_Y[1], LP.AVENUE_Y[1] + 0.16, 0.0, "Concrete_Curb", 0.45, 0.02)
    rect(sx0, sx1, LP.AVENUE_Y[0] - 0.16, LP.AVENUE_Y[0], 0.0, "Concrete_Curb", 0.45, 0.02)
    rect(sx0, sx1, LP.AVENUE_Y[1] + 0.16, FN, 0.0, "Concrete_Sidewalk")
    rect(sx0, sx1, FS, LP.AVENUE_Y[0] - 0.16, 0.0, "Concrete_Sidewalk")
for cx0, cx1 in (C8, C9):
    west, east = (cx0 - 3.5, cx0 - 0.16), (cx1 + 0.16, cx1 + (1.84 if cx0 == C8[0] else 3.5))
    for xx0, xx1 in (west, east):
        rect(xx0, xx1, FN, Y1, 0.0, "Concrete_Sidewalk")
    for xx0, xx1 in (west, (cx1 + 0.16, cx1 + 3.5)):
        rect(xx0, xx1, Y0, FS, 0.0, "Concrete_Sidewalk")
# Lots behind the building lines (buildings stand on them). The pawn shop parcel is its own mesh.
for xx0, xx1, yy0, yy1, mat in ((X0, C8[0] - 3.5, FN, Y1, "Asphalt_Lot"), (30.0, C9[0] - 3.5, FN, Y1, "Asphalt_Lot"), (-14.0, 30.0, 27.0, Y1, "Asphalt_Lot"),
                                 (C9[1] + 3.5, X1, FN, Y1, "Asphalt_Lot"), (X0, C8[0] - 3.5, Y0, FS, "Asphalt_Lot"), (C8[1] + 3.5, C9[0] - 3.5, Y0, FS, "Grass"),
                                 (C9[1] + 3.5, X1, Y0, FS, "Asphalt_Lot")):
    rect(xx0, xx1, yy0, yy1, -0.01, mat)


def build_ground_chunk(i, cx0, cx1):
    a = Asset("LP_Ground_%d" % i)
    for x0, x1, y0, y1, z0, z1, mat, bevel in RECTS:
        lo, hi = max(x0, cx0), min(x1, cx1)
        if hi - lo > 0.01:
            a.span(lo, hi, y0, y1, z0, z1, mat, bevel)
    return a


def build_markings():
    a = Asset("LP_Markings")
    z = -0.148
    for sx0, sx1 in ((X0, C8[0] - 4.0), (C8[1] + 4.0, C9[0] - 4.0), (C9[1] + 4.0, X1)):
        for y in (-9.57, -9.73):
            a.span(sx0, sx1, y - 0.05, y + 0.05, z, z + 0.004, "Paint_Yellow")
        for y in (-6.16, -13.15):
            a.span(sx0, sx1, y - 0.06, y + 0.06, z, z + 0.004, "Paint_White")
    for cx0, cx1 in (C8, C9):
        cm = (cx0 + cx1) / 2
        for yy0, yy1 in ((Y0, LP.AVENUE_Y[0] - 4.0), (LP.AVENUE_Y[1] + 4.0, Y1)):
            for dx in (-0.08, 0.08):
                a.span(cm + dx - 0.05, cm + dx + 0.05, yy0, yy1, z, z + 0.004, "Paint_Yellow")
        # Crosswalks across the avenue on both sides of the cross street, and across it.
        for xx0, xx1 in ((cx0 - 3.2, cx0 - 0.4), (cx1 + 0.4, cx1 + 3.2)):
            for k in range(8):
                y = LP.AVENUE_Y[1] - 0.6 - k * 1.45
                a.span(xx0, xx1, y - 0.3, y + 0.3, z, z + 0.004, "Paint_White")
        for yy in (LP.AVENUE_Y[1] + 0.6, LP.AVENUE_Y[0] - 3.2):
            for k in range(8):
                x = cx0 + 0.75 + k * 1.45
                a.span(x - 0.3, x + 0.3, yy, yy + 2.6, z, z + 0.004, "Paint_White")
        for yy in (LP.AVENUE_Y[1] + 3.6, LP.AVENUE_Y[0] - 3.6):  # stop bars
            a.span(cx0 + 0.2, cx1 - 0.2, yy - 0.2, yy + 0.2, z, z + 0.004, "Paint_White")
    for k in range(8):  # mid-block crosswalk by the pawn shop alley
        y = -4.4 - k * 1.4
        a.span(17.0, 20.0, y - 0.3, y + 0.3, z, z + 0.004, "Paint_White")
    for k in range(8):  # stalls in the small lot west of the barbershop
        x = -53.0 + k * 2.7
        a.span(x, x + 0.1, 3.0, 8.5, -0.009, -0.005, "Paint_White")
    return a


# ===================================================================== assemble
for b in LP.BUILDINGS:
    name = finish(build_building(b))
    sb = b.get("setback", 0.0)
    if b["side"] == "N":
        place(name, b["x0"], LP.NORTH_FACE_Y + sb, 0.0, 0.0)
    else:
        place(name, b["x1"], LP.SOUTH_FACE_Y - sb, 0.0, 180.0)
    W = b["x1"] - b["x0"]
    roofz = GROUND_H + UPPER_H * (b.get("floors", 1) - 1)
    for k in range(b.get("roof_ac", 0)):
        fx = b["x0"] + W * (k + 0.6) / (b["roof_ac"] + 0.4)
        fy = (LP.NORTH_FACE_Y + b["depth"] * 0.6) if b["side"] == "N" else (LP.SOUTH_FACE_Y - b["depth"] * 0.6)
        place("SM_RoofAC", fx, fy, roofz, yaw=k * 90, cull=150)
    face = LP.NORTH_FACE_Y if b["side"] == "N" else LP.SOUTH_FACE_Y
    out = -1 if b["side"] == "N" else 1  # direction from the facade to the street
    if b.get("barber_pole"):
        place("SM_BarberPole", b["x0"] + 0.6, face + out * 0.1, 2.1, yaw=0 if b["side"] == "N" else 180)
    if b.get("tires"):
        for k in range(3):
            place("SM_TireStack", b["x0"] + 1.0 + k * 0.7 if b["side"] == "N" else b["x1"] - 1.0 - k * 0.7, face + out * 0.6, 0.0, yaw=k * 30)
    if b.get("cafe_tables"):
        for k in range(3):
            place("SM_CafeTable", b["x1"] - 4.0 - k * 4.2, face + out * 1.4, 0.0, yaw=k * 35)
    if b.get("place"):
        sb_ = b.get("setback", 0.0)
        y_lo, y_hi = (face - 3.5, face + 1.0) if b["side"] == "N" else (face - 1.0 - sb_, face + 3.5)
        areas.append(dict(id=b["place"], name=b["place_name"] + ", Las Palmas", min=[b["x0"], y_lo, -0.5], max=[b["x1"], y_hi, 4.0], discoverable=True))

chunks = [(-160, -80), (-80, 0), (0, 80), (80, 160)]
for i, (cx0, cx1) in enumerate(chunks):
    place(finish(build_ground_chunk(i, cx0, cx1)), 0, 0, shadow=False)
place(finish(build_markings()), 0, 0, shadow=False, collision="none")
for builder in (build_stop_sign, build_barber_pole, build_tire_stack, build_cafe_table, build_news_box,
                build_fence, build_fence_sign, build_hedge, build_croton_planter, build_road_barrier):
    finish(builder())

# Street furniture. Palms and lights alternate along both sidewalks; the pawn shop block keeps its own.
def in_shop_block(x):
    return -31.5 < x < 47.0


def clear_of_cross(x, pad=6.0):
    return all(not (c0 - pad < x < c1 + pad) for c0, c1 in (C8, C9))


x = X0 + 8.0
k = 0
while x < X1 - 4.0:
    if clear_of_cross(x) and not in_shop_block(x):
        if k % 2 == 0:
            place("SM_TreeGrate", x, -2.0, 0, collision="none")
            place("SM_PalmTree" if k % 4 else "SM_PalmTree_Short", x, -2.0, 0, yaw=x * 17)
            place("SM_TreeGrate", x + 8.0, -17.5, 0, collision="none")
            place("SM_PalmTree_Short" if k % 4 else "SM_PalmTree", x + 8.0, -17.5, 0, yaw=x * 11)
        else:
            place("SM_StreetLight", x, -3.0, 0, yaw=0)
            place("SM_StreetLight", x + 8.0, -16.45, 0, yaw=180)
    x += 16.0
    k += 1
for sx, sy, yaw in ((C8[0] - 0.8, 1.2, 180), (C8[1] + 0.8, -20.5, 0), (C9[0] - 0.8, 1.2, 180), (C9[1] + 0.8, -20.5, 0)):
    place("SM_StopSign", sx, sy, 0, yaw=yaw)
# Bins stand well clear of the curb edge so physics never tips them into the road.
for x, y in ((-74.0, -2.6), (88.0, -2.6), (-120.0, -17.2), (110.0, -17.2), (-40.0, -17.2)):
    place("SM_TrashBin", x, y, 0, physics=12.0)
for x, y, yaw in ((-62.0, -3.0, 0), (-60.0, -3.0, 0), (101.0, -3.0, 0), (-36.0, -16.4, 180)):
    place("SM_NewsBox", x, y, 0, yaw=yaw)
for x, y in ((-90.0, -3.1), (70.0 - 7.5, -3.1), (120.0, -16.4), (-140.0, -16.4)):
    place("SM_FireHydrant", x, y, 0)
place("SM_BusStop", -46.0, -16.6, 0, yaw=180)
place("SM_StreetSignPole", C9[0] - 0.6, -3.2, 0)
place("SM_StreetSignPole", C8[0] - 0.6, -16.2, 0, yaw=180)
for k in range(8):
    place("SM_WheelStop", -52.5 + k * 2.7, 8.0, -0.01)

# Detail pass: dumpsters behind the shops, the fenced cleared lots, hedges and planters.
for i, b in enumerate(LP.BUILDINGS):
    if b["parapet"] == "church" or i % 2:
        continue
    W = b["x1"] - b["x0"]
    if b["side"] == "N":
        place("SM_Dumpster", b["x0"] + W * 0.3, LP.NORTH_FACE_Y + b["depth"] + 2.0, 0, yaw=180, cull=80)
    else:
        place("SM_Dumpster", b["x1"] - W * 0.3, LP.SOUTH_FACE_Y - b["depth"] - 2.0, 0, yaw=0, cull=80)
x = C8[1] + 3.6
while x < C9[0] - 3.6 - 2.0:
    if not (22.0 < x < 26.0):  # gate gap for the billboard crew
        place("SM_ChainLink_10m", x, FS - 0.25, 0, yaw=0, shadow=False, cull=120)
    x += 10.0
place("SM_FenceSign", 30.5, FS - 0.27, 1.1, yaw=0, shadow=False)
place("SM_FenceSign", -2.0, FS - 0.27, 1.1, yaw=0, shadow=False)
for b_id, count in (("AptCoral", 4), ("Gomez", 2), ("FloresInn", 5)):
    b = next(o for o in LP.BUILDINGS if o["id"] == b_id)
    W = b["x1"] - b["x0"]
    for k in range(count):
        if b["side"] == "N":
            place("SM_Hedge", b["x0"] + W * (k + 0.5) / count, LP.NORTH_FACE_Y - 0.55, 0, cull=60)
        else:
            place("SM_Hedge", b["x1"] - W * (k + 0.5) / count, LP.SOUTH_FACE_Y + 0.55, 0, yaw=180, cull=60)
for x, y, yaw in ((-95.0, -0.45, 0), (-89.5, -0.45, 0), (133.0, -0.45, 0), (149.0, -0.45, 0), (-152.0, -20.0, 180), (-142.0, -20.0, 180)):
    place("SM_CrotonPlanter", x, y, 0, yaw=yaw, cull=60)

# The street ends join the rest of Port Alamar (BuildCity.py builds the roads beyond this
# footprint, edge to edge, and closes the city's outer streets instead).

areas.append(dict(id="EighthSt", name="8th Street & Avenida Flores", min=[C8[0], -15.6, -0.5], max=[C8[1], -3.7, 4.0], discoverable=False))

# ---------------------------------------------------------------- export
def export(obj):
    for o in bpy.context.view_layer.objects:
        o.select_set(False)
    obj.select_set(True)
    bpy.context.view_layer.objects.active = obj
    bpy.ops.export_scene.gltf(filepath=os.path.join(MESH_DIR, obj.name + ".glb"), export_format="GLB", use_selection=True, export_apply=True,
                              export_yup=True, export_materials="EXPORT", export_normals=True, export_texcoords=True,
                              export_tangents=False, export_animations=False, export_cameras=False, export_lights=False)


mesh_info = {}
for name, obj in objects.items():
    export(obj)
    mesh_info[name] = dict(tris=blender_kit.tri_count(obj), slots=[m.name for m in obj.data.materials], size=[round(v, 3) for v in obj.dimensions],
                          hash=blender_kit.mesh_hash(obj))
for inst in instances:  # reused pawn-shop props keep their size info for culling
    if inst["mesh"] not in mesh_info:
        mesh_info[inst["mesh"]] = SHOP_LAYOUT["meshes"][inst["mesh"]]
    if inst["mesh"] in objects:
        o = objects[inst["mesh"]].copy()
        o.location = inst["loc"]
        o.rotation_euler = (0, 0, math.radians(inst["yaw"]))
        layout_coll.objects.link(o)
coll.hide_viewport = True

blockers = []  # the playable edge is the city's (CityLayout.json)
layout = dict(units=SHOP_LAYOUT["units"], shop_origin=SHOP_LAYOUT["shop_origin"], meshes=mesh_info, instances=instances,
              doors=[], usables=[], npcs=[], areas=areas, blockers=blockers, lights=[], cameras=[
                  dict(name="HeistShot_10_AvenidaWest", loc=[-24.0, -10.0, 1.7], target=[-80.0, -6.0, 3.0], fov=70),
                  dict(name="HeistShot_11_CafeMarisol", loc=[-38.0, -11.0, 1.7], target=[-46.0, -20.0, 2.6], fov=72),
                  dict(name="HeistShot_12_AvenidaEast", loc=[70.0, -11.0, 1.7], target=[130.0, -6.0, 3.0], fov=70),
                  dict(name="HeistShot_13_Iglesia", loc=[-124.0, -10.5, 1.7], target=[-147.0, -26.0, 6.5], fov=70),
                  dict(name="HeistShot_14_StreetAerial", loc=[-40.0, -70.0, 40.0], target=[20.0, -5.0, 0.0], fov=65),
                  dict(name="HeistShot_15_NinthSt", loc=[70.0, -6.0, 1.7], target=[70.0, 20.0, 2.5], fov=80),
                  dict(name="HeistShot_16_RearStairs", loc=[-98.0, 31.0, 2.0], target=[-118.0, 16.0, 2.5], fov=75),
                  dict(name="HeistShot_17_FencedLot", loc=[22.0, -11.0, 1.7], target=[22.0, -26.0, 1.4], fov=75),
                  dict(name="HeistShot_18_ProtestMural", loc=[-38.0, -1.5, 1.7], target=[-56.0, 7.5, 2.4], fov=75)])
with open(os.path.join(OUT, "LasPalmasLayout.json"), "w") as f:
    json.dump(layout, f, indent=1)
bpy.ops.wm.save_as_mainfile(filepath=os.path.join(OUT, "LasPalmas.blend"))
print("HEIST_LP meshes=%d instances=%d areas=%d tris_new=%d" % (len(objects), len(instances), len(areas), sum(mesh_info[n]["tris"] for n in objects)))
for n in sorted(objects, key=lambda n: -mesh_info[n]["tris"])[:6]:
    print("HEIST_LP_MESH %-22s tris=%6d size=%s" % (n, mesh_info[n]["tris"], mesh_info[n]["size"]))
