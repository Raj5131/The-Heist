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

GROUND_H = 4.2     # ground floor, floor to the next slab
UPPER_H = 3.2
T = 0.3            # facade thickness
SHOP_TOP = 3.1     # top of storefront openings


def finish(asset):
    obj = asset.finish(coll)
    objects[obj.name] = obj
    return obj.name


def place(mesh, x, y, z=0.0, yaw=0.0, physics=None, cull=None, shadow=True, collision="complex", overrides=None):
    instances.append(dict(mesh=mesh, loc=[x, y, z], yaw=yaw, scale=[1, 1, 1], overrides=overrides or {},
                          physics=physics, cull=cull, shadow=shadow, collision=collision))


# ===================================================================== buildings
def opening(kind, bx0, bx1):
    """(x0, x1, z0, z1) of the hole in the facade for a bay, or None for solid wall."""
    w = bx1 - bx0
    c = (bx0 + bx1) / 2
    if kind in ("store", "office", "boarded"):
        return bx0 + 0.2, bx1 - 0.2, 0.5, SHOP_TOP
    if kind == "door":
        dw = min(max(w - 0.5, 0.9), 1.8)
        return c - dw / 2, c + dw / 2, 0.0, 2.4
    if kind == "window":
        ww = min(w - 0.7, 1.6)
        return c - ww / 2, c + ww / 2, 1.0, 2.4
    if kind == "arch":
        return bx0 + 0.35, bx1 - 0.35, 0.0, 3.0
    if kind == "garage":
        return bx0 + 0.3, bx1 - 0.3, 0.0, 3.3
    if kind == "ventanita":
        vw = min(w - 0.6, 1.6)
        return c - vw / 2, c + vw / 2, 1.0, 2.0
    return None


def facade_wall(a, x0, x1, z0, z1, holes, mat):
    """Solid wall between z0..z1 over x0..x1, leaving rectangular holes (x0, x1, hz0, hz1)."""
    x = x0
    for hx0, hx1, hz0, hz1 in sorted(holes):
        if hx0 > x:
            a.span(x, hx0, 0, T, z0, z1, mat)
        if hz0 > z0:
            a.span(hx0, hx1, 0, T, z0, hz0, mat)
        if hz1 < z1:
            a.span(hx0, hx1, 0, T, hz1, z1, mat)
        x = hx1
    if x < x1:
        a.span(x, x1, 0, T, z0, z1, mat)


def arch_spandrel(a, ox0, ox1, z_spring, z_top, mat):
    """Wall over a semicircular arch between the piers."""
    r = (ox1 - ox0) / 2
    cx = (ox0 + ox1) / 2
    pts = [(ox1, z_spring)]
    for k in range(1, 12):
        ang = math.pi * k / 12
        pts.append((cx + r * math.cos(ang), z_spring + r * math.sin(ang)))
    pts += [(ox0, z_spring), (ox0, z_top), (ox1, z_top)]
    a.prism(list(reversed(pts)), T, loc=(0, T / 2, 0), material=mat)
    # a thin moulding around the arch
    for k in range(12):
        a0, a1 = math.pi * k / 12, math.pi * (k + 1) / 12
        p0 = (cx + (r + 0.06) * math.cos(a0), z_spring + (r + 0.06) * math.sin(a0))
        p1 = (cx + (r + 0.06) * math.cos(a1), z_spring + (r + 0.06) * math.sin(a1))
        ln = math.dist(p0, p1)
        ang = math.degrees(math.atan2(p1[1] - p0[1], p1[0] - p0[0]))
        a.box((ln + 0.02, 0.06, 0.12), ((p0[0] + p1[0]) / 2, -0.03, (p0[1] + p1[1]) / 2), "Stucco_White", rot=(0, -ang, 0), bevel=0.01)


def storefront_glass(a, ox0, ox1, z0, z1, y, glass="Glass_Clear"):
    m = 0.05
    for x in (ox0 + m, ox1 - m):
        a.span(x - m, x + m, y - 0.06, y + 0.06, z0, z1, "Metal_Aluminum", bevel=0.004)
    a.span(ox0, ox1, y - 0.07, y + 0.07, z0, z0 + 0.06, "Metal_Aluminum", bevel=0.004)
    a.span(ox0, ox1, y - 0.06, y + 0.06, z1 - 0.06, z1, "Metal_Aluminum", bevel=0.004)
    n = max(1, int((ox1 - ox0) / 2.4))
    for k in range(1, n):
        x = ox0 + (ox1 - ox0) * k / n
        a.span(x - m * 0.8, x + m * 0.8, y - 0.06, y + 0.06, z0, z1, "Metal_Aluminum", bevel=0.004)
    a.span(ox0 + 0.1, ox1 - 0.1, y - 0.006, y + 0.006, z0 + 0.06, z1 - 0.06, glass)


def lit_room(a, x0, x1, y0, y1, h=3.3):
    """A shallow lit shop interior seen through the glass (not enterable)."""
    a.span(x0, x1, y0, y1, -0.05, 0.01, "Vinyl_Floor")
    a.span(x0, x1, y1, y1 + 0.1, 0, h, "Paint_Interior")
    a.span(x0, x1, y0, y1, h, h + 0.05, "Ceiling_Tile")
    for xs in (x0, x1 - 0.1):
        a.span(xs, xs + 0.1, y0, y1, 0, h, "Paint_Interior")
    k = x0 + 1.2
    while k < x1 - 1.0:
        a.span(k - 0.3, k + 0.3, y0 + 1.0, y0 + 2.2, h - 0.02, h, "Light_Troffer")
        a.span(k - 0.5, k + 0.5, y1 - 0.5, y1, 0, 1.9, "Metal_PaintedGrey", bevel=0.01)   # shelving silhouette
        for z in (0.5, 1.0, 1.45):
            a.span(k - 0.45, k + 0.45, y1 - 0.45, y1 - 0.1, z, z + 0.25, ("Cardboard", "Plastic_CaseRed", "Plastic_CaseTeal")[int(k + z * 3) % 3])
        k += 2.6
    a.span(x0 + 0.6, x0 + 2.4, y0 + 1.4, y0 + 2.0, 0, 1.0, "Laminate_Black", bevel=0.01)       # counter


def exposed_sides(b):
    """(left, right) as seen from the street: True when that side wall faces a street or lot."""
    same = [o for o in LP.BUILDINGS if o["side"] == b["side"] and o is not b]
    if b["side"] == "N":
        same.append(dict(x0=0.0, x1=16.0))  # the pawn shop
    west = not any(abs(o["x1"] - b["x0"]) < 1.2 for o in same)
    east = not any(abs(o["x0"] - b["x1"]) < 1.2 for o in same)
    return (west, east) if b["side"] == "N" else (east, west)


def side_and_back_details(a, b, W, D, top):
    """Side walls that face streets or lots, the back wall, window AC units and roof clutter."""
    left, right = exposed_sides(b)
    mural_side, mural = LP.SIDE_MURALS.get(b["id"], (None, None))
    tag = LP.GRAFFITI.get(b["id"])
    for side, exposed in (("left", left), ("right", right)):
        if not exposed:
            continue
        x = -0.004 if side == "left" else W + 0.004
        out = -1 if side == "left" else 1
        rotz = -90 if side == "left" else 90
        if mural_side == side:
            hm = min(top - 1.2, (D - 3.0) / 2)
            a.quad(2 * hm, hm, loc=(x, D / 2 - 0.5, 0.7 + hm / 2), rot=(0, 0, rotz), material=mural)
        else:
            if tag:
                a.quad(2.4, 1.2, loc=(x, D * 0.35, 1.4), rot=(0, 0, rotz), material=tag)
            # through-wall AC unit with its drip stain
            a.box((0.5, 0.75, 0.45), (x + out * 0.2, D * 0.62, 2.3), "Plastic_White", bevel=0.02)
            a.box((0.04, 0.6, 0.3), (x + out * 0.46, D * 0.62, 2.3), "Fabric_Grille")
        # downspout at the rear corner, electric meter and conduit
        a.box((0.1, 0.08, top), (x + out * 0.05, D - 0.4, top / 2), "Metal_PaintedGrey", bevel=0.01)
        a.box((0.32, 0.3, 0.1), (x + out * 0.12, D - 0.4 - 0.1, 0.18), "Metal_PaintedGrey", bevel=0.01, rot=(35, 0, 0))
        a.box((0.14, 0.36, 0.48), (x + out * 0.07, D - 2.6, 1.45), "Metal_PaintedGrey", bevel=0.015)
        a.box((0.06, 0.06, top - 1.7), (x + out * 0.03, D - 2.9, 1.7 + (top - 1.7) / 2), "Metal_PaintedGrey", bevel=0.01)
    # Back wall: a steel service door on a concrete stoop, a vent, downspouts.
    dx = W * 0.72
    a.span(dx - 0.5, dx + 0.5, D - 0.02, D + 0.03, 0, 2.15, "Metal_PaintedGrey", bevel=0.006)
    a.span(dx - 0.8, dx + 0.8, D, D + 1.0, -0.05, 0.18, "Concrete_Curb", bevel=0.02)
    a.box((0.3, 0.25, 0.22), (dx, D + 0.15, 2.5), "Metal_PaintedGrey", bevel=0.02)
    a.box((0.8, 0.12, 0.6), (W * 0.35, D + 0.06, top - 1.2), "Metal_PaintedGrey", bevel=0.01)
    for k in range(5):
        a.box((0.72, 0.04, 0.05), (W * 0.35, D + 0.13, top - 1.42 + k * 0.11), "Metal_PaintedBlack", rot=(-30, 0, 0))
    floors = b.get("floors", 1)
    if floors > 1:
        # Exterior concrete stair to the upper flats, with a solid stucco side wall (no thin rails).
        n, rise, run = 24, GROUND_H / 24, 0.28
        x0 = 1.0
        for k in range(n):
            a.span(x0 + k * run, x0 + (k + 1) * run, D, D + 1.2, 0, rise * (k + 1), "Concrete_Curb")
        a.prism([(x0, 0), (x0 + n * run, GROUND_H), (x0 + n * run, GROUND_H + 1.0), (x0, 1.0)], 0.15, loc=(0, D + 1.27, 0), material=b["wall"])
        a.span(x0 + n * run, x0 + n * run + 2.0, D, D + 1.4, GROUND_H - 0.2, GROUND_H, "Concrete_Curb")
        a.span(x0 + n * run, x0 + n * run + 2.0, D + 1.27, D + 1.42, GROUND_H, GROUND_H + 1.0, b["wall"])
        a.span(x0 + n * run + 0.6, x0 + n * run + 1.5, D - 0.02, D + 0.03, GROUND_H, GROUND_H + 2.1, "Paint_Door")
        # Window AC units in some of the upper windows (front facade).
        nw = b.get("upper", {}).get("windows", 3)
        for i in range(nw):
            if (i * 7 + len(b["id"])) % 3 == 0:
                cx = W * (i + 0.5) / nw
                z = GROUND_H + 0.9 + 0.22
                a.box((0.62, 0.55, 0.42), (cx, -0.12, z), "Plastic_White", bevel=0.02)
                a.box((0.5, 0.02, 0.28), (cx, -0.4, z), "Fabric_Grille")
    # Roof clutter: vent stacks, a hatch, sometimes a satellite dish.
    for k in range(3):
        a.cylinder(0.07, 0.6, loc=(W * (0.25 + 0.2 * k), D * 0.7, top + 0.3), material="Metal_PaintedGrey", segments=10)
    a.span(W * 0.6, W * 0.6 + 0.9, D * 0.3, D * 0.3 + 0.9, top, top + 0.45, "Metal_PaintedGrey", bevel=0.02)
    if len(b["id"]) % 2 == 0:
        a.box((0.2, 0.2, 0.9), (W * 0.8, D * 0.5, top + 0.45), "Metal_PaintedGrey", bevel=0.02)
        a.cylinder(0.42, 0.12, loc=(W * 0.8, D * 0.5 - 0.25, top + 1.05), material="Plastic_White", radius2=0.32, rot=(-60, 0, 0), segments=24)
        a.box((0.04, 0.5, 0.04), (W * 0.8, D * 0.5 - 0.5, top + 1.1), "Metal_PaintedGrey", rot=(-30, 0, 0))


def build_building(b):
    a = Asset("LP_" + b["id"])
    W = b["x1"] - b["x0"]
    D = b["depth"]
    wall, trim = b["wall"], b["trim"]
    top = GROUND_H + UPPER_H * (b.get("floors", 1) - 1)
    par = top + 0.9
    sb = b.get("setback", 0.0)

    # Normalise bay widths to the frontage.
    total = sum(x["w"] for x in b["ground"])
    xs, x = [], 0.0
    for bay in b["ground"]:
        w = bay["w"] * W / total
        xs.append((bay["kind"], x, x + w))
        x += w

    holes, has_room, arch_bays = [], False, []
    for kind, bx0, bx1 in xs:
        o = opening(kind, bx0, bx1)
        if not o:
            continue
        ox0, ox1, oz0, oz1 = o
        if kind == "arch":
            arch_bays.append((ox0, ox1))
            holes.append((ox0, ox1, 0.0, oz1 - (ox1 - ox0) / 2))
            continue
        holes.append(o)
        if kind == "store":
            storefront_glass(a, ox0, ox1, oz0, oz1, T * 0.6)
            a.span(ox0, ox1, 0.02, T * 0.6, 0, oz0, trim, bevel=0.01)       # bulkhead
            has_room = True
        elif kind == "office":
            storefront_glass(a, ox0, ox1, oz0, oz1, T * 0.6, "Glass_Storefront")
            a.span(ox0, ox1, 0.02, T * 0.6, 0, oz0, trim, bevel=0.01)
        elif kind == "boarded":
            a.span(ox0, ox1, T * 0.5, T * 0.7, oz0, oz1, "Paint_Interior")
            half = (ox1 - ox0) / 2
            for k in range(2):
                a.box((half - 0.04, 0.02, oz1 - oz0 - 0.05), (ox0 + half * (k + 0.5), -0.02, (oz0 + oz1) / 2), "Plywood", rot=(0, 1.5 - 3 * k, 0), bevel=0.003)
            a.span(ox0, ox1, 0.02, T * 0.6, 0, oz0, trim, bevel=0.01)
            if LP.GRAFFITI.get(b["id"]) and ox1 - ox0 > 3.0:
                a.quad(min(ox1 - ox0 - 0.4, 3.0), 1.4, loc=((ox0 + ox1) / 2, -0.035, 1.6), material=LP.GRAFFITI[b["id"]])
        elif kind == "door":
            a.span(ox0, ox1, T * 0.55, T * 0.75, oz0, oz1, "Paint_Door", bevel=0.005)
            a.span(ox0 + 0.15, ox1 - 0.15, T * 0.55 - 0.006, T * 0.55, 1.3, 2.2, "Glass_Storefront")
            a.box((0.03, 0.06, 0.25), (ox1 - 0.12, T * 0.5, 1.05), "Metal_Brushed", bevel=0.01)
            if oz1 < SHOP_TOP - 0.2:  # transom
                storefront_glass(a, ox0, ox1, oz1, SHOP_TOP, T * 0.6)
                holes[-1] = (ox0, ox1, oz0, SHOP_TOP)
        elif kind == "window":
            a.span(ox0, ox1, T * 0.6, T * 0.7, oz0, oz1, "Glass_Window")
            a.span(ox0 - 0.08, ox1 + 0.08, -0.06, T * 0.6, oz0 - 0.08, oz0, "Stucco_White", bevel=0.01)  # sill
            for xx in (ox0, ox1 - 0.05):
                a.span(xx, xx + 0.05, T * 0.55, T * 0.6, oz0, oz1, "Paint_Trim")
            a.span(ox0, ox1, T * 0.55, T * 0.6, (oz0 + oz1) / 2 - 0.025, (oz0 + oz1) / 2 + 0.025, "Paint_Trim")
        elif kind == "garage":
            a.span(ox0, ox1, T * 0.6, T * 0.8, oz0, oz1, "Metal_Shutter")
            a.span(ox0 - 0.1, ox1 + 0.1, -0.25, 0.0, oz1, oz1 + 0.35, "Metal_PaintedGrey", bevel=0.02)
        elif kind == "ventanita":
            a.span(ox0, ox1, T * 0.6, T * 0.65, oz0, oz1, "Glass_Clear")
            a.span(ox0 - 0.15, ox1 + 0.15, -0.38, T * 0.6, oz0 - 0.06, oz0, "Wood_Counter", bevel=0.01)  # coffee ledge
            for xx in (ox0 + 0.25, ox1 - 0.25):
                a.box((0.04, 0.3, 0.06), (xx, -0.2, oz0 - 0.12), "Metal_PaintedBlack", bevel=0.01)
            has_room = True

    # Ground-floor facade (with holes), arches, upper floors and the parapet.
    facade_wall(a, 0, W, 0, GROUND_H, holes, wall)
    for ox0, ox1 in arch_bays:
        spring = 3.0 - (ox1 - ox0) / 2
        arch_spandrel(a, ox0, ox1, spring, GROUND_H, wall)
    if b["parapet"] == "church":
        for ox0, ox1 in arch_bays:  # carved wooden doors set into the arch
            a.span(ox0, ox1, T * 0.6, T * 0.9, 0, 3.0, "Wood_Door")
            a.span((ox0 + ox1) / 2 - 0.01, (ox0 + ox1) / 2 + 0.01, T * 0.55, T * 0.6, 0, 2.6, "Metal_PaintedBlack")
    elif arch_bays:
        # Arcade: walkway under the arches, shopfronts set back behind it.
        a.span(0.3, W - 0.3, T, 2.2, -0.05, 0.0, "Concrete_Sidewalk")
        a.span(0.3, W - 0.3, T, 2.2, 3.3, 3.4, "Paint_Wall")
        storefront_glass(a, 0.4, W - 0.4, 0.4, 3.0, 2.2)
        a.span(0.3, W - 0.3, 2.1, 2.3, 0, 0.4, trim)
        a.span(0.3, W - 0.3, 2.1, 2.3, 3.0, 3.4, wall)
        lit_room(a, 0.4, W - 0.4, 2.35, 5.6)
    elif has_room:
        lit_room(a, 0.35, W - 0.35, T + 0.05, T + 3.8)
    a.span(-0.02, W + 0.02, -0.05, T, 0, 0.45, trim, bevel=0.01)              # plinth band
    for k in range(b.get("floors", 1) - 1):
        z0 = GROUND_H + UPPER_H * k
        a.span(-0.05, W + 0.05, -0.18, T, z0 - 0.1, z0 + 0.12, trim, bevel=0.02)   # floor band
        up = b.get("upper", {})
        n = up.get("windows", 3)
        win = []
        for i in range(n):
            cx = W * (i + 0.5) / n
            win.append((cx - 0.6, cx + 0.6, z0 + 0.9, z0 + 2.4))
        facade_wall(a, 0, W, z0, z0 + UPPER_H, win, wall)
        for wx0, wx1, wz0, wz1 in win:
            a.span(wx0, wx1, T * 0.6, T * 0.7, wz0, wz1, "Glass_Window")
            a.span(wx0 - 0.08, wx1 + 0.08, -0.06, T * 0.6, wz0 - 0.08, wz0, "Stucco_White", bevel=0.01)
            a.span(wx0, wx1, T * 0.55, T * 0.6, (wz0 + wz1) / 2 - 0.025, (wz0 + wz1) / 2 + 0.025, "Paint_Trim")
            if up.get("shutters"):
                # Bahama shutter: louvred panel hinged at the head, propped out at 25 degrees.
                h = wz1 - wz0 + 0.1
                ang = 25.0
                cy = -math.sin(math.radians(ang)) * h / 2
                cz = wz1 + 0.05 - math.cos(math.radians(ang)) * h / 2
                a.box((wx1 - wx0 + 0.16, 0.04, h), ((wx0 + wx1) / 2, cy - 0.02, cz), "Paint_Shutter", rot=(-ang, 0, 0), bevel=0.01)
                for s in range(6):
                    zz = wz1 + 0.05 - (s + 0.5) * h / 6
                    yy = -math.tan(math.radians(ang)) * (wz1 + 0.05 - zz) - 0.05
                    a.box((wx1 - wx0 + 0.12, 0.025, 0.05), ((wx0 + wx1) / 2, yy, zz), "Paint_Shutter", rot=(-ang - 25, 0, 0))
        if up.get("balcony"):
            a.span(W * 0.12, W * 0.88, -1.1, 0.0, z0 - 0.02, z0 + 0.18, trim, bevel=0.02)
            a.span(W * 0.12, W * 0.88, -1.1, -0.92, z0 + 0.18, z0 + 1.15, wall, bevel=0.02)
            for xx in (W * 0.12, W * 0.88 - 0.18):
                a.span(xx, xx + 0.18, -1.1, 0.0, z0 + 0.18, z0 + 1.15, wall, bevel=0.02)
            a.span(W * 0.12 - 0.03, W * 0.88 + 0.03, -1.14, -0.88, z0 + 1.15, z0 + 1.22, trim, bevel=0.015)
            for k2 in range(int(W * 0.76 / 1.5)):
                xb = W * 0.12 + 0.75 + k2 * 1.5
                a.box((0.18, 0.18, 0.4), (xb, -0.6, z0 - 0.2), trim, bevel=0.02)  # corbels
    # Side walls, back wall, roof slab.
    a.span(0, T, T, D, 0, par - 0.4, wall)
    a.span(W - T, W, T, D, 0, par - 0.4, wall)
    a.span(T, W - T, D - T, D, 0, par - 0.4, wall)
    a.span(T, W - T, T, D - T, top - 0.25, top, "Roof_Membrane")

    style = b["parapet"]
    if style in ("flat", "broken"):
        if style == "broken":  # a chunk of the parapet was torn off in the storm
            gap0, gap1 = W * 0.55, W * 0.72
            a.span(0, gap0, 0, T, top, par, wall)
            a.span(gap1, W, 0, T, top, par, wall)
            a.span(gap0, gap1, 0, T, top, top + 0.25, wall)
            for k in range(5):
                a.box((0.3 + 0.1 * k, 0.25, 0.2), (gap0 + 0.4 + k * 0.35, 1.0 + 0.3 * k, top + 0.1), wall, rot=(0, 10 * k, 25 * k), bevel=0.02)
            a.span(-0.06, gap0, -0.15, T, par - 0.12, par + 0.05, trim, bevel=0.02)
            a.span(gap1, W + 0.06, -0.15, T, par - 0.12, par + 0.05, trim, bevel=0.02)
        else:
            a.span(0, W, 0, T, top, par, wall)
            a.span(-0.08, W + 0.08, -0.18, T, par - 0.14, par + 0.06, trim, bevel=0.02)
            a.span(-0.05, W + 0.05, -0.12, T, top - 0.3, top - 0.12, trim, bevel=0.015)
    elif style == "stepped":
        a.span(0, W, 0, T, top, par, wall)
        for k, (f, hgt) in enumerate(((0.6, 0.5), (0.36, 1.0))):
            a.span(W * (1 - f) / 2, W * (1 + f) / 2, 0, T, par - 0.02, par + hgt, wall)
            a.span(W * (1 - f) / 2 - 0.06, W * (1 + f) / 2 + 0.06, -0.12, T, par + hgt - 0.1, par + hgt + 0.05, trim, bevel=0.02)
        a.span(-0.08, W + 0.08, -0.15, T, par - 0.12, par + 0.04, trim, bevel=0.02)
    elif style == "mission":
        a.span(0, W, 0, T, top, par, wall)
        cw = min(W * 0.55, 9.0)
        c0 = (W - cw) / 2
        pts = [(c0, par - 0.01), (c0 + cw, par - 0.01), (c0 + cw, par + 0.35)]
        for k in range(1, 12):
            t = k / 12
            pts.append((c0 + cw - t * cw / 2, par + 0.35 + 1.0 * math.sin(t * math.pi / 2) ** 1.5))
        pts.append((c0 + cw / 2, par + 1.4))
        pts += [(W - x_, z_) for x_, z_ in reversed(pts[3:-1])] + [(c0, par + 0.35)]
        a.prism(pts, T, loc=(0, T / 2, 0), material=wall)
        a.span(-0.08, W + 0.08, -0.15, T, par - 0.12, par + 0.04, trim, bevel=0.02)
        for k in range(len(pts) - 1):
            (x0_, z0_), (x1_, z1_) = pts[k], pts[k + 1]
            if z0_ < par + 0.3 and z1_ < par + 0.3:
                continue
            ln = math.hypot(x1_ - x0_, z1_ - z0_)
            ang = math.degrees(math.atan2(z1_ - z0_, x1_ - x0_))
            a.cylinder(0.09, ln + 0.02, loc=((x0_ + x1_) / 2, T / 2, (z0_ + z1_) / 2 + 0.03), material="Tile_Barrel", rot=(0, 90 - ang, 0), segments=10)
    elif style == "tile":
        a.span(0, W, 0, T, top, top + 0.5, wall)
        # Barrel-tile visor along the facade top (Spanish revival).
        a.box((W + 0.4, 0.9, 0.1), (W / 2, -0.35, top + 0.62), "Tile_Barrel", rot=(-22, 0, 0))
        n = int((W + 0.4) / 0.26)
        for k in range(n):
            xx = -0.2 + (k + 0.5) * (W + 0.4) / n
            a.cylinder(0.075, 0.95, loc=(xx, -0.36, top + 0.7), material="Tile_Barrel", rot=(68, 0, 0), segments=8)
        for k in range(int(W / 1.2)):
            a.box((0.14, 0.5, 0.14), (0.6 + k * 1.2, -0.15, top + 0.38), "Wood_Door", bevel=0.02)  # rafter tails
    elif style == "church":
        peak = top + 4.5
        a.prism([(0, top), (W, top), (W / 2, peak)], T, loc=(0, T / 2, 0), material=wall)
        for side in (-1, 1):
            ln = math.hypot(W / 2, peak - top) + 0.4
            ang = math.degrees(math.atan2(peak - top, W / 2))
            a.box((ln, D, 0.2), (W / 2 - side * W / 4, D / 2, (top + peak) / 2 + 0.12), "Tile_Barrel", rot=(0, side * ang, 0))
        a.prism([(-0.1, top - 0.05), (W + 0.1, top - 0.05), (W / 2, peak + 0.12)], 0.12, loc=(0, -0.06, 0), material=trim)
        a.cylinder(1.0, 0.2, loc=(W / 2, -0.02, top + 1.6), material="Stucco_White", rot=(90, 0, 0), segments=32)
        a.cylinder(0.8, 0.22, loc=(W / 2, -0.03, top + 1.6), material="Glass_Window", rot=(90, 0, 0), segments=32)
        # Bell tower on the left with a belfry and a pyramid cap.
        tw, th = 4.2, 15.0
        a.span(-0.2, tw - 0.2, -0.3, tw - 0.3, 0, th, wall, bevel=0.03)
        for side in range(4):
            r = side * 90
            cx = tw / 2 - 0.2 + (0 if side % 2 == 0 else (tw / 2 + 0.01) * (1 if side == 1 else -1))
            cy = tw / 2 - 0.3 + (0 if side % 2 == 1 else (tw / 2 + 0.01) * (1 if side == 2 else -1))
            a.box((1.4, 0.05, 2.2) if side % 2 == 0 else (0.05, 1.4, 2.2), (cx, cy, th - 2.6), "Plastic_Black")
        a.span(-0.35, tw - 0.05, -0.45, tw - 0.15, th - 0.2, th + 0.1, trim, bevel=0.03)
        a.cylinder(2.95, 2.2, loc=(tw / 2 - 0.2, tw / 2 - 0.3, th + 1.2), material="Tile_Barrel", radius2=0.05, segments=4, rot=(0, 0, 45))
        a.box((0.16, 0.16, 1.3), (tw / 2 - 0.2, tw / 2 - 0.3, th + 2.9), "Metal_PaintedBlack", bevel=0.02)
        a.box((0.7, 0.16, 0.16), (tw / 2 - 0.2, tw / 2 - 0.3, th + 3.2), "Metal_PaintedBlack", bevel=0.02)
        if sb:  # plaza and steps in front of the church
            a.span(-0.5, W + 0.5, -sb, 0, -0.05, 0.12, "Concrete_Sidewalk")
            for k in range(3):
                a.span(W * 0.3, W * 0.7, -sb - 0.35 * (k + 1), -sb - 0.35 * k, -0.05, 0.12 - 0.04 * (k + 1), "Concrete_Curb")

    # Signs (keep the image's 4:1 shape; the band above the shopfronts limits the height).
    band_h = (par - SHOP_TOP - 0.25) if b.get("floors", 1) == 1 else (GROUND_H - SHOP_TOP - 0.25)
    band_z = (SHOP_TOP + 0.12 + (par if b.get("floors", 1) == 1 else GROUND_H) - 0.12) / 2
    for sign, sx, sw in b.get("signs", []):
        aspect = 1.5 if sign == "Sign_ForSale" else 4.0
        h = min(sw / aspect, band_h)
        w = h * aspect
        cx = sx + sw / 2
        if sign == "Sign_ForSale":
            a.box((w + 0.1, 0.05, h + 0.1), (cx, -0.03, band_z), "Wood_Board", bevel=0.01)
            a.quad(w, h, loc=(cx, -0.056, band_z), material=sign)
        else:
            a.box((w + 0.12, 0.08, h + 0.12), (cx, -0.04, band_z), trim, bevel=0.02)
            a.quad(w, h, loc=(cx, -0.081, band_z), material=sign)
    if b.get("mural"):
        a.quad(8.0, 3.6, loc=(W - 4.9, -0.004, 2.1), material="Mural")

    # Awning over the shopfront bays.
    if b.get("awning"):
        spans = [(bx0, bx1) for kind, bx0, bx1 in xs if kind in ("store", "door", "ventanita")]
        if spans:
            ax0, ax1 = spans[0][0] + 0.1, spans[-1][1] - 0.1
            depth, zw, zf = 1.3, SHOP_TOP + 0.6, SHOP_TOP + 0.05
            slope = math.degrees(math.atan2(zw - zf, depth))
            ln = math.hypot(depth, zw - zf)
            mat = b["awning"]
            a.box((ax1 - ax0, ln, 0.02), ((ax0 + ax1) / 2, -depth / 2, (zw + zf) / 2), mat, rot=(-slope, 0, 0))
            a.box((ax1 - ax0, 0.02, 0.26), ((ax0 + ax1) / 2, -depth, zf - 0.12), mat, bevel=0.006)
            for xx in (ax0, ax1):
                a.prism([(-depth, zf - 0.25), (0, zw), (0, zf - 0.25)], 0.02, loc=(xx, 0, 0), material=mat, rot=(0, 0, 90))
    side_and_back_details(a, b, W, D, top)
    if b.get("tarp"):
        for k in range(3):
            a.box((W * 0.3, D * 0.5, 0.05), (W * (0.2 + 0.3 * k), D * 0.45, top + 0.06 + 0.04 * k), "Fabric_Tarp", rot=(2 - 2 * k, 3 * k - 3, 0), bevel=0.02)
        for k in range(8):
            a.box((0.5, 0.3, 0.2), (W * (0.1 + 0.1 * k), D * (0.22 + 0.5 * (k % 2)), top + 0.18), "Fabric_Sandbag", bevel=0.06)
    return a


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

# Street ends: the rest of Port Alamar is not built yet, so the roads are closed for flood repair.
for x, y, yaw in ((X0 + 1.0, -9.65, 0), (X1 - 1.0, -9.65, 0)):
    place("SM_RoadBarrier", x, y, 0, yaw=yaw)
for cx0, cx1 in (C8, C9):
    for y in (Y1 - 1.0, Y0 + 1.0):
        place("SM_RoadBarrier", (cx0 + cx1) / 2, y, 0, yaw=90)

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
    mesh_info[name] = dict(tris=blender_kit.tri_count(obj), slots=[m.name for m in obj.data.materials], size=[round(v, 3) for v in obj.dimensions])
for inst in instances:  # reused pawn-shop props keep their size info for culling
    if inst["mesh"] not in mesh_info:
        mesh_info[inst["mesh"]] = SHOP_LAYOUT["meshes"][inst["mesh"]]
    if inst["mesh"] in objects:
        o = objects[inst["mesh"]].copy()
        o.location = inst["loc"]
        o.rotation_euler = (0, 0, math.radians(inst["yaw"]))
        layout_coll.objects.link(o)
coll.hide_viewport = True

pad = 1.0
blockers = [dict(min=[X0 - pad, Y0 - pad, -2], max=[X0, Y1 + pad, 12]), dict(min=[X1, Y0 - pad, -2], max=[X1 + pad, Y1 + pad, 12]),
            dict(min=[X0, Y0 - pad, -2], max=[X1, Y0, 12]), dict(min=[X0, Y1, -2], max=[X1, Y1 + pad, 12])]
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
