"""Build Port Alamar beyond the Las Palmas strip: streets, blocks, buildings, props, edges.

  /Applications/Blender.app/Contents/MacOS/Blender -b --python Tools/City/BuildCity.py

Reads CityPlan.py (streets, blocks, recipes) and writes:
  ArtSource/City/Meshes/SM_City_*.glb, SM_<prop>.glb   meshes
  ArtSource/City/CityLayout.json                        placements (city frame, origin 0,0,0)
  ArtSource/City/CityPlan.json                          roads, blocks and footprints (for the map)
  ArtSource/City/City.blend                             the assembled city, for editing by hand
Run BuildPawnShop.py and BuildLasPalmas.py first (props and the strip it joins).
"""
import json
import math
import random
import os
import sys

import bpy

HERE = os.path.dirname(os.path.abspath(__file__))
sys.path.insert(0, HERE)
import blender_kit  # noqa: E402
from blender_kit import Asset  # noqa: E402
import CityPlan as CP  # noqa: E402
import city_kit as CK  # noqa: E402
import lowrise_kit as LK  # noqa: E402
import Interstate as I9  # noqa: E402
import interstate_kit as I9K  # noqa: E402
import vault_kit as VK  # noqa: E402

ROOT = os.path.abspath(os.path.join(HERE, "..", ".."))
OUT = os.path.join(ROOT, "ArtSource", "City")
MESH_DIR = os.path.join(OUT, "Meshes")
SHOP_LAYOUT = json.load(open(os.path.join(OUT, "PawnShopLayout.json")))
LP_LAYOUT = json.load(open(os.path.join(OUT, "LasPalmasLayout.json")))

bpy.ops.wm.read_factory_settings(use_empty=True)
coll = bpy.data.collections.new("Assets")
layout_coll = bpy.data.collections.new("Layout")
bpy.context.scene.collection.children.link(coll)
bpy.context.scene.collection.children.link(layout_coll)
objects = {}
instances, areas, blockers, cameras, footprints = [], [], [], [], []
LPX0, LPX1, LPY0, LPY1 = CP.LP_EXTENT


def finish(asset):
    obj = asset.finish(coll)
    objects[obj.name] = obj
    return obj.name


def place(mesh, x, y, z=0.0, yaw=0.0, physics=None, cull=None, shadow=True, collision="complex", overrides=None, hlod=False, always=False):
    instances.append(dict(mesh=mesh, loc=[round(x, 3), round(y, 3), round(z, 3)], yaw=round(yaw, 2), scale=[1, 1, 1], overrides=overrides or {},
                          physics=physics, cull=cull, shadow=shadow, collision=collision, hlod=hlod, always_loaded=always))


def in_lp(x, y, pad=0.0):
    return LPX0 - pad < x < LPX1 + pad and LPY0 - pad < y < LPY1 + pad


# ===================================================================== shared props (built once)
SHARED = {}


def shared(name, builder):
    if name not in SHARED:
        a, _ = builder()
        SHARED[name] = finish(a)
    return SHARED[name]


# Parked cars: place_car() puts down stand-in names (SM_Car_<type>); every one is swapped for a car
# of the vehicle collection before export (see "Parked cars" near the end), so no stand-in mesh is built.
for v in CK.HOUSE_VARIANTS:
    shared("SM_" + v, lambda v=v: CK.house(v))
shared("SM_TrafficSignal_Long", lambda: CK.traffic_signal(10.5, (2.6, 6.0, 9.2)))
# Stage 14: yards and streetscape.
for _nm, _fn in (("SM_WoodFence_10m", lambda: CK.wood_fence(10.0)), ("SM_WoodFence_5m", lambda: CK.wood_fence(5.0)), ("SM_Pool_8x4", lambda: CK.pool(8.0, 4.0)),
                 ("SM_Pool_6x3", lambda: CK.pool(6.0, 3.0)), ("SM_Shed", CK.shed), ("SM_ShadeTree", lambda: CK.shade_tree("ShadeTree", 7.0, 1)),
                 ("SM_ShadeTree_B", lambda: CK.shade_tree("ShadeTree_B", 8.5, 7)), ("SM_SeaGrape", lambda: CK.shade_tree("SeaGrape", 4.0, 3)),
                 ("SM_Bougainvillea", CK.bougainvillea), ("SM_Mailbox", CK.mailbox), ("SM_ACCondenser", CK.ac_condenser), ("SM_Manhole", CK.manhole),
                 ("SM_StormDrain", CK.storm_drain), ("SM_Planter", CK.planter), ("SM_BikeRack", CK.bike_rack), ("SM_ParkingMeter", CK.parking_meter),
                 ("SM_StreetCornerSign", CK.street_sign_corner)):
    shared(_nm, _fn)
for nm, fn in (("SM_TrafficSignal", CK.traffic_signal), ("SM_RoyalPalm", CK.royal_palm), ("SM_CoconutPalm", CK.coconut_palm),
               ("SM_Bench", CK.bench), ("SM_Lounger", CK.lounger), ("SM_Umbrella", CK.umbrella), ("SM_PromenadeLamp", CK.promenade_lamp),
               ("SM_Boat", CK.boat), ("SM_Playground", CK.playground), ("SM_BasketballCourt", CK.basketball_court),
               ("SM_DelphineMemorial", CK.memorial)):
    shared(nm, fn)
shared("SM_Seawall_40m", lambda: CK.seawall("Seawall_40m", 40.0))
shared("SM_Dock", lambda: CK.dock("Dock", 60.0))

PAINTS = CP.CAR_PAINTS
CAR_TYPES = ["Sedan", "Sedan", "SUV", "Compact", "Pickup", "SUV", "Sedan", "Compact"]


def place_car(x, y, yaw, r, cull=120, kind=None):
    kind = kind or r.choice(CAR_TYPES)
    ov = {} if kind == "Taxi" else {"Car_White": r.choice(PAINTS)}
    place("SM_Car_" + kind, x, y, 0.0, yaw + r.uniform(-1.5, 1.5), cull=cull, overrides=ov)


# ===================================================================== transforms
YAW = {"S": 0.0, "N": 180.0, "W": -90.0, "E": 90.0}


def frame(rect, facing):
    """(origin, yaw, W, D) for a parcel rect facing a street side ('S' means the facade looks south)."""
    x0, x1, y0, y1 = rect
    if facing == "S":
        return (x0, y0), 0.0, x1 - x0, y1 - y0
    if facing == "N":
        return (x1, y1), 180.0, x1 - x0, y1 - y0
    if facing == "W":
        return (x0, y1), -90.0, y1 - y0, x1 - x0
    return (x1, y0), 90.0, y1 - y0, x1 - x0


def to_world(origin, yaw, lx, ly):
    c, s = math.cos(math.radians(yaw)), math.sin(math.radians(yaw))
    return origin[0] + lx * c - ly * s, origin[1] + lx * s + ly * c


def put(builder_result, rect, facing, name, inset=0.0, hlod=True, cull=None, overrides=None, label=None):
    """Place a typology built for `rect` (front on `facing`) plus its extras; returns the mesh name."""
    asset, extras = builder_result
    mesh = finish(asset)
    origin, yaw, W, D = frame(rect, facing)
    if inset:
        origin = to_world(origin, yaw, 0.0, inset)
    place(mesh, origin[0], origin[1], 0.0, yaw, hlod=hlod, cull=cull, overrides=overrides)
    for e in extras:
        wx, wy = to_world(origin, yaw, e["x"], e["y"])
        ov = e.get("overrides")
        if e["mesh"].startswith("SM_Car_") and "paint" in e:
            ov = {"Car_White": PAINTS[int(e["paint"] * len(PAINTS)) % len(PAINTS)]}
        place(e["mesh"], wx, wy, e.get("z", 0.0), yaw + e.get("yaw", 0.0), cull=e.get("cull"), overrides=ov)
    footprints.append(dict(name=label or name, rect=[round(v, 2) for v in rect], kind=name))
    return mesh


def split(rect, axis, f, gap=0.0):
    x0, x1, y0, y1 = rect
    if axis == "x":
        m = x0 + (x1 - x0) * f
        return (x0, m - gap / 2, y0, y1), (m + gap / 2, x1, y0, y1)
    m = y0 + (y1 - y0) * f
    return (x0, x1, y0, m - gap / 2), (x0, x1, m + gap / 2, y1)


RANK = {"arterial": 3, "collector": 2, "local": 1}


def best_side(b, sides="SNWE"):
    best, score = None, -1
    for k in sides:
        s = b.streets.get(k)
        if s is None:
            continue
        sc = RANK[s.kind] * 10 + (1 if k in "SN" else 0)
        if sc > score:
            best, score = k, sc
    return best or "S"


OPP = {"S": "N", "N": "S", "W": "E", "E": "W"}

# ===================================================================== ground: asphalt, pads, medians
GROUND = []      # (x0, x1, y0, y1, z0, z1, mat, bevel)
MARKS = []       # same, no collision
ASPH_TOP, ASPH_T = -0.15, 0.45


def g_rect(x0, x1, y0, y1, ztop, mat, thick=0.3, bevel=0.0, into=None):
    if x1 - x0 > 0.01 and y1 - y0 > 0.01:
        (GROUND if into is None else into).append((x0, x1, y0, y1, ztop - thick, ztop, mat, bevel))


def mark(x0, x1, y0, y1, mat="Paint_White", z=-0.148):
    MARKS.append((min(x0, x1), max(x0, x1), min(y0, y1), max(y0, y1), z, z + 0.004, mat, 0.0))


def subtract(r, hole):
    """Rect r minus rect hole -> up to four rects (z and material carried over)."""
    x0, x1, y0, y1 = r[:4]
    hx0, hx1, hy0, hy1 = hole
    if hx0 >= x1 or hx1 <= x0 or hy0 >= y1 or hy1 <= y0:
        return [r]
    out = []
    rest = r[4:]
    if hy0 > y0:
        out.append((x0, x1, y0, hy0) + rest)
    if hy1 < y1:
        out.append((x0, x1, hy1, y1) + rest)
    cy0, cy1 = max(y0, hy0), min(y1, hy1)
    if hx0 > x0:
        out.append((x0, hx0, cy0, cy1) + rest)
    if hx1 < x1:
        out.append((hx1, x1, cy0, cy1) + rest)
    return [o for o in out if o[1] - o[0] > 0.01 and o[3] - o[2] > 0.01]


crosses = {s.name: [] for s in CP.STREETS}
for e, n, x, y in CP.intersections():
    crosses[e.name].append(n)
    crosses[n.name].append(e)
    g_rect(n.a0, n.a1, e.a0, e.a1, ASPH_TOP, "Asphalt_Road", ASPH_T)


def segments(s):
    """(lo, hi) stretches of street s between the streets that cross it."""
    cs = sorted(crosses[s.name], key=lambda c: c.c)
    out, lo = [], s.lo
    for c in cs:
        if c.a0 > lo + 0.01:
            out.append((lo, c.a0))
        lo = max(lo, c.a1)
    if s.hi > lo + 0.01:
        out.append((lo, s.hi))
    return out


SEGS = {}
for s in CP.STREETS:
    SEGS[s.name] = segments(s)
    for lo, hi in SEGS[s.name]:
        if s.axis == "x":
            g_rect(lo, hi, s.a0, s.a1, ASPH_TOP, "Asphalt_Road", ASPH_T)
        else:
            g_rect(s.a0, s.a1, lo, hi, ASPH_TOP, "Asphalt_Road", ASPH_T)
        if s.median > 0 and hi - lo > 16:
            m0, m1 = s.c - s.median / 2, s.c + s.median / 2
            a0, a1 = lo + 7.0, hi - 7.0
            if s.axis == "x":
                g_rect(a0, a1, m0, m1, 0.0, "Concrete_Curb", ASPH_T, 0.02)
                g_rect(a0 + 0.2, a1 - 0.2, m0 + 0.2, m1 - 0.2, 0.01, "Grass", 0.3)
            else:
                g_rect(m0, m1, a0, a1, 0.0, "Concrete_Curb", ASPH_T, 0.02)
                g_rect(m0 + 0.2, m1 - 0.2, a0 + 0.2, a1 - 0.2, 0.01, "Grass", 0.3)

BLOCKS = CP.blocks()
INTERIOR = {}    # block -> default interior material
for b in BLOCKS:
    cw = CP.CURB
    st = b.streets
    sw = b.sidewalk
    x0, x1, y0, y1 = b.x0, b.x1, b.y0, b.y1
    has = {k: st[k] is not None for k in "WESN"}
    walk = "Pavers" if b.district == "Bayfront" else "Concrete_Sidewalk"
    if has["S"]:
        g_rect(x0, x1, y0, y0 + cw, 0.0, "Concrete_Curb", ASPH_T, 0.02)
    if has["N"]:
        g_rect(x0, x1, y1 - cw, y1, 0.0, "Concrete_Curb", ASPH_T, 0.02)
    if has["W"]:
        g_rect(x0, x0 + cw, y0 + (cw if has["S"] else 0), y1 - (cw if has["N"] else 0), 0.0, "Concrete_Curb", ASPH_T, 0.02)
    if has["E"]:
        g_rect(x1 - cw, x1, y0 + (cw if has["S"] else 0), y1 - (cw if has["N"] else 0), 0.0, "Concrete_Curb", ASPH_T, 0.02)
    if has["S"]:
        g_rect(x0 + (cw if has["W"] else 0), x1 - (cw if has["E"] else 0), y0 + cw, y0 + sw["S"], 0.0, walk)
    if has["N"]:
        g_rect(x0 + (cw if has["W"] else 0), x1 - (cw if has["E"] else 0), y1 - sw["N"], y1 - cw, 0.0, walk)
    if has["W"]:
        g_rect(x0 + cw, x0 + sw["W"], y0 + sw["S"], y1 - sw["N"], 0.0, walk)
    if has["E"]:
        g_rect(x1 - sw["E"], x1 - cw, y0 + sw["S"], y1 - sw["N"], 0.0, walk)
    INTERIOR[(b.i, b.j)] = "Grass" if b.district == "LasPalmas" else "Concrete_Sidewalk"

# ===================================================================== markings
def markings():
    for s in CP.STREETS:
        for lo, hi in SEGS[s.name]:
            a0, a1 = lo + 4.0, hi - 4.0
            if a1 - a0 < 2:
                continue

            def along(t0, t1, o0, o1, mat="Paint_White"):
                if s.axis == "x":
                    mark(t0, t1, o0, o1, mat)
                else:
                    mark(o0, o1, t0, t1, mat)
            if s.median > 0:
                hw = (s.width - s.median) / 2
                lanes = max(1, int(round(hw / 3.5)))
                for side in (-1, 1):
                    inner = s.c + side * s.median / 2
                    for k in range(1, lanes):
                        o = inner + side * k * hw / lanes
                        t = a0
                        while t < a1:
                            along(t, min(t + 3.0, a1), o - 0.06, o + 0.06)
                            t += 12.0
                    o = s.c + side * (s.width / 2 - 0.5)
                    along(a0, a1, o - 0.07, o + 0.07)
                    o = inner + side * 0.25
                    along(a0, a1, o - 0.06, o + 0.06, "Paint_Yellow")
            else:
                for d in (-0.08, 0.08):
                    along(a0, a1, s.c + d - 0.05, s.c + d + 0.05, "Paint_Yellow")
                if s.parking:
                    for side in (-1, 1):
                        o = s.c + side * (s.width / 2 - 2.3)
                        along(a0, a1, o - 0.06, o + 0.06)
    for e, n, x, y in CP.intersections():
        big = e.signal or n.signal or x < 0
        for leg, (s, other) in enumerate(((e, n), (n, e))):
            for side in (-1, 1):
                edge = other.a1 if side > 0 else other.a0
                b0, b1 = (edge + 0.4, edge + 3.2) if side > 0 else (edge - 3.2, edge - 0.4)
                bar = edge + side * 3.6
                if big:
                    k = s.a0 + 0.6
                    while k < s.a1 - 0.5:
                        if s.axis == "x":
                            mark(b0, b1, k - 0.3, k + 0.3)
                        else:
                            mark(k - 0.3, k + 0.3, b0, b1)
                        k += 1.45
                # Stop bar across the approach half (right-hand traffic).
                h0, h1 = (s.c, s.a1 - 0.2) if side > 0 else (s.a0 + 0.2, s.c)
                if s.axis == "y":
                    h0, h1 = (s.a0 + 0.2, s.c) if side > 0 else (s.c, s.a1 - 0.2)
                if s.axis == "x":
                    mark(bar - 0.2, bar + 0.2, h0, h1)
                else:
                    mark(h0, h1, bar - 0.2, bar + 0.2)


markings()

# ===================================================================== block contents
def lowrise_row(rect, facing, key, n=None, floors=1, kinds=None, signs=None, r=None):
    """A row of one/two-storey shops along a frontage (lowrise_kit), side by side."""
    origin, yaw, W, D = frame(rect, facing)
    r = r or CP.rng_for(key)
    n = n or max(1, int(W / r.uniform(14, 22)))
    x = 0.0
    names = []
    for k in range(n):
        w = W / n
        bx0, bx1 = x, x + w - 0.4
        bw = bx1 - bx0
        bays = []
        kind_seq = kinds or r.choice([["store", "door", "store"], ["store", "store", "door", "store"], ["window", "door", "window", "window"], ["office", "door", "office"], ["store", "door", "garage"]])
        tw = 0.0
        for kd in kind_seq:
            ww = {"store": 4.5, "door": 2.0, "window": 3.0, "office": 4.5, "garage": 4.5}[kd]
            bays.append((kd, ww))
            tw += ww
        bays = [("wall", 1.0)] + bays + [("wall", 1.0)]
        depth = min(D, r.uniform(12, 18))
        fl = floors if floors else r.choice([1, 1, 2])
        sign = (signs or [None])[k % len(signs or [None])]
        bd = dict(id="%s_%d" % (key, k), wall=r.choice(CP.STUCCO), trim=r.choice(CP.TRIMS), parapet=r.choice(["flat", "flat", "stepped", "mission", "tile"]),
                  ground=LK_bays(bays), floors=fl, depth=depth, x0=0, x1=bw, signs=[(sign, bw * 0.15, bw * 0.7)] if sign else [],
                  awning=r.choice([None, "Fabric_AwningRed", "Fabric_Awning", "Fabric_AwningNavy"]), roof_ac=1,
                  exposed=(k == 0, k == n - 1), upper=dict(windows=max(2, int(bw / 3.5)), shutters=r.random() < 0.6, balcony=r.random() < 0.3))
        a = LK.build_building(bd, name="City_%s_%d" % (key, k))
        mesh = finish(a)
        ox, oy = to_world(origin, yaw, bx0, 0.0)
        place(mesh, ox, oy, 0.0, yaw, hlod=True)
        roofz = LK.GROUND_H + LK.UPPER_H * (fl - 1)
        cx, cy = to_world(origin, yaw, bx0 + bw / 2, depth * 0.6)
        place("SM_RoofAC", cx, cy, roofz, yaw, cull=150)
        names.append(mesh)
        x += w
    return names


def LK_bays(items):
    return [dict(kind=k, w=w) for k, w in items]


def parking_lot(rect, key, cars=True, lights=True, axis=None, fill=0.55):
    """Surface lot: asphalt, stall lines, wheel stops, planter islands with palms, light poles, cars."""
    x0, x1, y0, y1 = rect
    r = CP.rng_for("lot", key)
    g_rect(x0, x1, y0, y1, -0.005, "Asphalt_Lot", 0.3)
    axis = axis or ("x" if (x1 - x0) >= (y1 - y0) else "y")
    rows = []
    if axis == "x":
        y = y0 + 1.0
        while y + 5.5 < y1 - 1.0:
            rows.append(("x", y, 1))
            rows.append(("x", y + 11.0, -1)) if y + 11.0 + 0.1 < y1 - 1.0 else None
            y += 17.0
        for kind, yy, sgn in rows:
            x = x0 + 3.0
            while x + 2.7 < x1 - 3.0:
                mark(x, x + 0.1, yy, yy + 5.2 * sgn, z=-0.002) if sgn > 0 else mark(x, x + 0.1, yy - 5.2, yy, z=-0.002)
                if cars and r.random() < fill:
                    cy = yy + 2.6 * sgn
                    place_car(x + 1.35, cy, 90 if sgn > 0 else -90, r)
                x += 2.7
    else:
        x = x0 + 1.0
        while x + 5.5 < x1 - 1.0:
            for sgn, xx in ((1, x), (-1, x + 11.0)):
                if xx + 0.1 > x1 - 1.0:
                    continue
                y = y0 + 3.0
                while y + 2.7 < y1 - 3.0:
                    mark(xx, xx + 5.2 * sgn, y, y + 0.1, z=-0.002)
                    if cars and r.random() < fill:
                        place_car(xx + 2.6 * sgn, y + 1.35, 0 if sgn > 0 else 180, r)
                    y += 2.7
            x += 17.0
    if lights:
        for fx in (0.3, 0.7):
            for fy in (0.3, 0.7):
                place("SM_StreetLight", x0 + (x1 - x0) * fx, y0 + (y1 - y0) * fy, 0.0, r.choice([0, 90, 180, -90]), cull=250)
    for fx in (0.0, 1.0):
        px = x0 + 1.5 if fx == 0 else x1 - 1.5
        place("SM_PalmTree_Short", px, (y0 + y1) / 2, 0.0, px * 13)
    footprints.append(dict(name="Parking", rect=[x0, x1, y0, y1], kind="parking"))


def interior(b, mat):
    INTERIOR[(b.i, b.j)] = mat


def downtown_block(b, rec):
    ix0, ix1, iy0, iy1 = b.inner
    rect = (ix0 + 1.0, ix1 - 1.0, iy0 + 1.0, iy1 - 1.0)
    key = "%d_%d" % (b.i, b.j)
    r = CP.rng_for("dt", key)
    front = best_side(b)
    tall = max(0.35, 1.15 - 0.16 * b.i)
    long_axis = "x" if (rect[1] - rect[0]) >= (rect[3] - rect[2]) else "y"
    if rec == "tower_on_podium":
        origin, yaw, W, D = frame(rect, front)
        fl = int(r.uniform(22, 44) * tall)
        sw, sd = CK.q(min(W - 12, r.uniform(28, 38))), CK.q(min(D - 14, r.uniform(26, 36)))
        sx0 = CK.q((W - sw) / 2)
        sy0 = CK.q(max(7.5, (D - sd) / 2))
        res = CK.glass_tower("City_Tower_" + key, W, D, fl, glass=r.choice(CP.CURTAIN), podium_floors=r.choice([2, 3, 4]),
                             shaft=(sx0, sx0 + sw, sy0, sy0 + sd), setbacks=[(int(fl * 0.65), 3.0)] if r.random() < 0.5 else [],
                             chamfer=4.5 if r.random() < 0.25 else 0.0, crown=r.choice(["fins", "spire", "helipad", "screen"]),
                             pool=r.random() < 0.4)
        put(res, rect, front, "tower")
    elif rec in ("condo_and_garage", "condo_pair"):
        a_r, b_r = split(rect, long_axis, 0.58 if rec == "condo_and_garage" else 0.5, 2.0)
        sides = ("W", "E") if long_axis == "x" else ("S", "N")
        for k, pr in enumerate((a_r, b_r)):
            face = front if front not in sides else sides[k]
            if rec == "condo_and_garage" and k == 1:
                put(CK.garage("City_Garage_" + key, *frame(pr, face)[2:], decks=r.choice([5, 6, 7])), pr, face, "garage")
                continue
            origin, yaw, W, D = frame(pr, face)
            fl = int(r.uniform(20, 42) * tall)
            m = CK.q(3.0)
            put(CK.condo_tower("City_Condo_%s_%d" % (key, k), W, D, fl, podium_floors=r.choice([2, 3, 4]), wave=r.random() < 0.6,
                               shaft=(m, CK.q(W - m), CK.q(min(12.0, D * 0.3)), CK.q(min(D - 6.0, D * 0.3 + 20.0)))), pr, face, "condo")
    elif rec == "offices_pair":
        a_r, b_r = split(rect, long_axis, 0.5, 3.0)
        sides = ("W", "E") if long_axis == "x" else ("S", "N")
        for k, pr in enumerate((a_r, b_r)):
            face = front if front not in sides else sides[k]
            origin, yaw, W, D = frame(pr, face)
            if r.random() < 0.35 * tall:
                put(CK.glass_tower("City_Office_%s_%d" % (key, k), W, D, int(r.uniform(14, 26) * tall), glass=r.choice(CP.CURTAIN), podium_floors=1,
                                   crown=r.choice(["fins", "screen"]), fin_every=r.choice([1.5, 3.0]), band_every=r.choice([1, 2])), pr, face, "office")
            else:
                put(CK.office_grid("City_Office_%s_%d" % (key, k), min(W, 48), min(D, 40), int(r.uniform(6, 15)), wall=r.choice(["Concrete_White", "Stucco_Sand", "Concrete_White"]),
                                   glass=r.choice(CP.CURTAIN)), pr, face, "office")
    elif rec == "deco_corner":
        rows = [(rect[0], rect[1], rect[2], rect[2] + 24.0, "S"), (rect[0], rect[1], rect[3] - 24.0, rect[3], "N")] if long_axis == "x" or True else []
        for (x0, x1, y0, y1, face) in rows:
            if b.streets.get(face) is None:
                continue
            n = max(2, int((x1 - x0) / 24.0))
            for k in range(n):
                px0 = x0 + k * (x1 - x0) / n
                px1 = px0 + (x1 - x0) / n - 1.0
                origin, yaw, W, D = frame((px0, px1, y0, y1), face)
                D -= 3.4
                sign = r.choice(["Sign_Coral", "Sign_Breakers", "Sign_Tropicaire", "Sign_Seminole"])
                put(CK.deco_hotel("City_Deco_%s_%s%d" % (key, face, k), W, D, floors=r.choice([3, 3, 4]), wall=r.choice(["Stucco_White", "Stucco_Lemon", "Stucco_Pink", "Stucco_Mint", "Stucco_Lavender", "Stucco_Sky"]),
                                  trim=r.choice(["Stucco_Teal", "Stucco_Coral", "Stucco_White"]), sign=sign, corner=(k == n - 1 and r.random() < 0.5)), (px0, px1, y0, y1), face, "hotel",
                    inset=3.4)   # the terrace (3 m) stays on the lot, the sidewalk stays clear
        parking_lot((rect[0] + 2, rect[1] - 2, rect[2] + 27.0, rect[3] - 27.0), key)
    elif rec == "garage_and_lowrise":
        a_r, b_r = split(rect, long_axis, 0.45, 2.0)
        sides = ("W", "E") if long_axis == "x" else ("S", "N")
        face_g = front if front not in sides else sides[0]
        put(CK.garage("City_Garage_" + key, *frame(a_r, face_g)[2:], decks=r.choice([4, 5, 6])), a_r, face_g, "garage")
        face_l = front if front not in sides else sides[1]
        lowrise_row(b_r, face_l, "LR_" + key, floors=0, r=r, signs=[r.choice(CP.CORNER_SIGNS), None, "Sign_Bank"])
        bk = OPP[face_l]
        if b.streets.get(bk) is not None:
            o_r = list(b_r)
            if bk == "N":
                o_r[2] = o_r[3] - 16
            elif bk == "S":
                o_r[3] = o_r[2] + 16
            elif bk == "E":
                o_r[0] = o_r[1] - 16
            else:
                o_r[1] = o_r[0] + 16
            lowrise_row(tuple(o_r), bk, "LRb_" + key, floors=0, r=r)
    elif rec == "surface_lot_and_office":
        a_r, b_r = split(rect, long_axis, 0.45, 2.0)
        sides = ("W", "E") if long_axis == "x" else ("S", "N")
        face = front if front not in sides else sides[0]
        origin, yaw, W, D = frame(a_r, face)
        put(CK.office_grid("City_Office_" + key, min(W, 40), min(D, 36), int(r.uniform(5, 10)), wall="Stucco_Sand", glass=r.choice(CP.CURTAIN)), a_r, face, "office")
        parking_lot(b_r, key)
    # ---------------------------------------------------------------- landmarks
    elif rec == "calusa_trust":
        origin, yaw, W, D = frame(rect, "W")
        res = CK.glass_tower("City_CalusaTrust", W, D, 52, glass="Curtain_Blue", podium_floors=3, shaft=(CK.q(W / 2 - 18), CK.q(W / 2 + 18), 9.0, 45.0),
                             setbacks=[(34, 3.0), (46, 6.0)], crown="sign", sign="Sign_CalusaTrust", lobby_sign="Sign_Bank")
        put(res, rect, "W", "calusa_trust", label="Calusa Trust Tower")
    elif rec == "one_bayshore":
        origin, yaw, W, D = frame(rect, "W")
        put(CK.condo_tower("City_OneBayshore", W, D, 44, podium_floors=4, wave=True, lobby_sign="Sign_OneBayshore",
                           shaft=(CK.q(W / 2 - 27.0), CK.q(W / 2 + 27.0), 9.0, 33.0), side_balconies=True), rect, "W", "one_bayshore", label="One Bayshore")
    elif rec == "pavilion_plaza":
        interior(b, "Pavers")
        r2 = CP.rng_for("plaza")
        for k in range(10):
            x = rect[0] + 6 + (k % 5) * (rect[1] - rect[0] - 12) / 4
            y = rect[2] + 10 if k < 5 else rect[3] - 10
            place("SM_RoyalPalm", x, y, 0.0, x * 3)
        for k in range(6):
            place("SM_Bench", rect[0] + 10 + k * 12, (rect[2] + rect[3]) / 2 + (4 if k % 2 else -4), 0, 90 if k % 2 else -90)
        g_rect(rect[0] + 20, rect[1] - 20, (rect[2] + rect[3]) / 2 - 14, (rect[2] + rect[3]) / 2 + 14, 0.02, "Grass", 0.3)
        # A low gallery annex on the street side (ticketing and the museum shop).
        sub = (rect[1] - 26, rect[1], rect[2] + 20, rect[3] - 20)
        put(CK.office_grid("City_PavilionAnnex", 26, sub[3] - sub[2], 2, wall="Concrete_White", glass="Curtain_Silver", roof=False, cornice=False), sub, "E", "pavilion_annex")
    elif rec == "alcazar_hotel":
        put(CK.alcazar_hotel("City_Alcazar", *frame(rect, "W")[2:]), rect, "W", "alcazar", label="Hotel Alcazar")
    elif rec == "office_and_garage":
        a_r, b_r = split(rect, "y", 0.55, 2.0)
        origin, yaw, W, D = frame(a_r, "S")
        put(CK.glass_tower("City_Office_" + key, W, D, 30, glass="Curtain_Silver", podium_floors=2, crown="fins", chamfer=4.5,
                           shaft=(CK.q(W / 2 - 15), CK.q(W / 2 + 15), 7.5, CK.q(D - 4.5))), a_r, "S", "office")
        put(CK.garage("City_Garage_" + key, *frame(b_r, "N")[2:], decks=6), b_r, "N", "garage")
    elif rec == "city_hall":
        origin, yaw, W, D = frame(rect, "S")
        put(CK.city_hall("City_CityHall", W, D, plaza=20.0), rect, "S", "city_hall", inset=20.0, label="City Hall")
        interior(b, "Pavers")
    elif rec == "varga_tower":
        origin, yaw, W, D = frame(rect, "W")
        res = CK.glass_tower("City_VargaTower", W, D, 46, glass="Curtain_Bronze", podium_floors=3, chamfer=6.0, crown="sign", sign="Sign_Varga",
                             shaft=(CK.q(W / 2 - 16.5), CK.q(W / 2 + 16.5), 9.0, CK.q(9.0 + 33.0)), setbacks=[(38, 3.0)], frame="Metal_PaintedBlack")
        put(res, rect, "W", "varga_tower", label="Meridian Tower (Varga)")
    elif rec == "sandpiper_hotel":
        a_r, b_r = split(rect, "y", 0.6, 2.0)
        put(CK.mimo_hotel("City_Sandpiper", *frame(a_r, "S")[2:], floors=11, sign="Sign_Sandpiper"), a_r, "S", "sandpiper", label="The Sandpiper")
        put(CK.garage("City_Garage_" + key, *frame(b_r, "N")[2:], decks=4), b_r, "N", "garage")
    elif rec == "deco_row":
        downtown_block(b, "deco_corner")
    elif rec == "office_grid_block":
        a_r, b_r = split(rect, "x", 0.5, 3.0)
        put(CK.office_grid("City_Office_%s_0" % key, *[min(v, 46) for v in frame(a_r, "W")[2:]], 12, wall="Concrete_White", glass="Curtain_Teal"), a_r, "W", "office")
        put(CK.office_grid("City_Office_%s_1" % key, *[min(v, 46) for v in frame(b_r, "E")[2:]], 9, wall="Stucco_Sand", glass="Curtain_Bronze"), b_r, "E", "office")
    elif rec == "supermarket":
        a_r, b_r = split(rect, "y", 0.4, 0.0)
        parking_lot(a_r, key, axis="x")
        put(CK.supermarket("City_Supermarket", *frame(b_r, "S")[2:]), b_r, "S", "supermarket", label="Sunfresh Market")
    else:
        return False
    return True


def waterfront(b, rec):
    """The strip between the seawall and Bayshore Drive (the bay is to the west)."""
    ix0, ix1, iy0, iy1 = b.inner
    key = "%d_%d" % (b.i, b.j)
    r = CP.rng_for("wf", key)
    interior(b, "Pavers")
    y = iy0
    # Seawall and railing along the water.
    while y < iy1 - 1.0:
        if not (rec == "meridian_pavilion" and iy0 + 4 < y + 20 and y < iy1 - 4):
            place("SM_Seawall_40m", CP.SHORE_X + 0.4, y, 0.0, 90.0, hlod=True)
        y += 40.0
    if rec == "meridian_pavilion":
        rect = (ix0, ix1, iy0 + 2.0, iy1 - 2.0)
        origin, yaw, W, D = frame(rect, "E")
        put(CK.meridian_pavilion("City_MeridianPavilion", W, D, over_water=70.0), rect, "E", "pavilion", label="Meridian Pavilion")
        x_far = CP.SHORE_X - 70.0
        blockers.append(dict(min=[x_far - 1.0, rect[2] - 1.0, -2], max=[x_far, rect[3] + 1.0, 12]))
        blockers.append(dict(min=[x_far, rect[2] - 1.0, -2], max=[CP.SHORE_X, rect[2], 12]))
        blockers.append(dict(min=[x_far, rect[3], -2], max=[CP.SHORE_X, rect[3] + 1.0, 12]))
        areas.append(dict(id="MeridianPavilion", name="Meridian Pavilion, Bayfront", min=[x_far, rect[2], -0.5], max=[ix1, rect[3], 8.0], discoverable=True))
        return
    # Promenade: palms leaning over the water, lamps, benches.
    y = iy0 + 6.0
    k = 0
    while y < iy1 - 4.0:
        place("SM_CoconutPalm", CP.SHORE_X + 3.0, y, 0.0, 180 + r.uniform(-25, 25))
        place("SM_PromenadeLamp", CP.SHORE_X + 2.0, y + 6.0, 0.0, 0, cull=300)
        if k % 2 == 0:
            place("SM_Bench", CP.SHORE_X + 5.5, y + 3.0, 0.0, 90)
        y += 12.0
        k += 1
    if rec == "waterfront_marina":
        for k in range(3):
            yy = iy0 + 18.0 + k * 30.0
            if yy > iy1 - 10:
                break
            place("SM_Dock", CP.SHORE_X - 0.5, yy, 0.0, 180.0, hlod=True)
            for s in range(5):
                if r.random() < 0.7:
                    for side in (-1, 1):
                        if r.random() < 0.6:
                            place("SM_Boat", CP.SHORE_X - 6.5 - s * 9.0 - 4.5, yy + side * 6.0, -1.0, 90 + r.uniform(-4, 4), cull=400)
        lowrise_row((ix1 - 16, ix1, iy0 + 20, iy1 - 20), "E", "Marina_" + key, n=1, floors=2, signs=["Sign_Harbor"], r=r, kinds=["store", "door", "store", "store"])
    if rec == "bayfront_park":
        interior(b, "Grass")
        g_rect(ix0 + 2, ix1 - 2, (iy0 + iy1) / 2 - 2, (iy0 + iy1) / 2 + 2, 0.0, "Pavers", 0.3)
        for k in range(8):
            place("SM_RoyalPalm", ix0 + 8 + (k % 2) * 10, iy0 + 10 + k * (iy1 - iy0 - 20) / 7, 0.0, k * 40)
        areas.append(dict(id="BayfrontPark", name="Bayfront Park", min=[ix0, iy0, -0.5], max=[ix1, iy1, 6.0], discoverable=True))


def lasp_block(b, rec):
    """Las Palmas back streets: houses with yards, garden apartments, corner shops on Coral Way."""
    ix0, ix1, iy0, iy1 = b.inner
    key = "%d_%d" % (b.i, b.j)
    r = CP.rng_for("lp", key)
    if rec == "parque_delphine":
        interior(b, "Grass")
        cx, cy = (ix0 + ix1) / 2, (iy0 + iy1) / 2
        g_rect(ix0 + 2, ix1 - 2, cy - 1.5, cy + 1.5, 0.0, "Concrete_Sidewalk", 0.3)
        g_rect(cx - 1.5, cx + 1.5, iy0 + 2, iy1 - 2, 0.001, "Concrete_Sidewalk", 0.3)
        place("SM_DelphineMemorial", cx, cy, 0.0, 0.0)
        place("SM_Playground", ix0 + 16, iy1 - 16, 0.0, 0.0, hlod=True)
        place("SM_BasketballCourt", ix1 - 20, iy0 + 14, 0.0, 0.0, hlod=True, collision="complex")
        for k in range(16):
            x = ix0 + 4 + r.random() * (ix1 - ix0 - 8)
            y = iy0 + 4 + r.random() * (iy1 - iy0 - 8)
            if abs(x - cx) > 3 and abs(y - cy) > 3 and not (ix1 - 36 < x and y < iy0 + 24) and not (x < ix0 + 30 and y > iy1 - 30):
                place(r.choice(["SM_PalmTree", "SM_PalmTree_Short", "SM_CoconutPalm"]), x, y, 0.0, r.uniform(0, 360))
        for k in range(6):
            place("SM_Bench", cx + (k - 2.5) * 6, cy + 3.2, 0.0, 180)
        areas.append(dict(id="ParqueDelphine", name="Parque Delphine, Las Palmas", min=[ix0, iy0, -0.5], max=[ix1, iy1, 6.0], discoverable=True))
        footprints.append(dict(name="Parque Delphine", rect=[ix0, ix1, iy0, iy1], kind="park"))
        return
    edges = []
    for face in ("S", "N"):
        s = b.streets.get(face)
        if s is None:
            continue
        y0, y1 = (iy0, (iy0 + iy1) / 2 - 3.0) if face == "S" else ((iy0 + iy1) / 2 + 3.0, iy1)
        edges.append((face, s, (ix0, ix1, y0, y1)))
    # Alley down the middle of the block.
    g_rect(ix0, ix1, (iy0 + iy1) / 2 - 3.0, (iy0 + iy1) / 2 + 3.0, -0.005, "Asphalt_Lot", 0.3)
    apartments_done = False
    for face, s, rect in edges:
        x0, x1, y0, y1 = rect
        if rec == "gas_station" and face == "S":
            gs = (x0, x0 + 44.0, y0, y1)
            put(CK.gas_station("City_GasStation", *frame(gs, "S")[2:]), gs, "S", "gas", label="Calusa Gas")
            lowrise_row((x0 + 46.0, x1, y0, y1), "S", "GasRow_" + key, floors=1, r=r, signs=["Sign_Lotto", "Sign_Pollo"])
            for k in range(4):
                place_car(x0 + 11.0 + k * 7.0, y0 + 9.0, 90 if k % 2 else -90, r)
            continue
        if s.kind == "collector":   # Coral Way: a commercial frontage
            lowrise_row(rect, face, "Shops_%s_%s" % (key, face), floors=0, r=r, signs=r.sample(CP.CORNER_SIGNS, 4))
            continue
        if rec == "church_and_houses" and face == "S":
            school = (x0, x0 + min(60.0, (x1 - x0) * 0.6), y0, y1)
            lowrise_row(school, "S", "School_" + key, n=1, floors=2, r=r, signs=["Sign_Escuela"], kinds=["window", "window", "door", "window", "window", "window", "door", "window"])
            place("SM_BasketballCourt", school[1] + 18.0, (y0 + y1) / 2 + 2.0, 0.0, 90.0, hlod=True)
            continue
        if rec == "houses_and_apartments" and not apartments_done:
            apartments_done = True
            lowrise_row(rect, face, "Apts_%s_%s" % (key, face), floors=2, r=r, kinds=["window", "door", "window", "window", "door", "window"])
            continue
        # Houses on 14-16 m lots, set back behind a front yard.
        n = max(1, int((x1 - x0) / r.uniform(14.0, 16.0)))
        lw = (x1 - x0) / n
        for k in range(n):
            lx0 = x0 + k * lw
            lot = (lx0, lx0 + lw, y0, y1)
            cxl = lx0 + lw / 2
            if in_lp(cxl, y0 if face == "S" else y1, 4.0) or in_lp(cxl, (y0 + y1) / 2, 2.0):
                continue
            variant = r.choice(CK.HOUSE_VARIANTS)
            hw, hd = 11.0, 12.0
            setback = r.uniform(5.5, 8.0)
            # local frame of the lot (facade toward the street)
            origin, yaw, W, D = frame(lot, face)
            hx = (W - hw) / 2 + r.uniform(-1.0, 1.0)
            ox, oy = to_world(origin, yaw, hx, setback)
            ov = {"Stucco_Cream": r.choice(CP.STUCCO), "Stucco_White": r.choice(["Stucco_White", "Stucco_White", "Stucco_Teal", "Stucco_Cream"])}
            place("SM_" + variant, ox, oy, 0.0, yaw, overrides=ov, hlod=True, cull=600)
            c0 = to_world(origin, yaw, hx, setback)
            c1 = to_world(origin, yaw, hx + hw, setback + hd)
            footprints.append(dict(name="House", rect=[round(min(c0[0], c1[0]), 1), round(max(c0[0], c1[0]), 1), round(min(c0[1], c1[1]), 1), round(max(c0[1], c1[1]), 1)], kind="house"))
            # Driveway, a parked car, yard planting, a front fence on some lots.
            dx = hx - 1.6 if hx > 3.0 else hx + hw + 1.6
            p0 = to_world(origin, yaw, dx - 1.4, 0.0)
            p1 = to_world(origin, yaw, dx + 1.4, setback + 6.0)
            g_rect(min(p0[0], p1[0]), max(p0[0], p1[0]), min(p0[1], p1[1]), max(p0[1], p1[1]), 0.0, "Concrete_Sidewalk", 0.3)
            if r.random() < 0.65:
                cx, cy = to_world(origin, yaw, dx, setback + 1.5)
                place_car(cx, cy, yaw + 90, r, cull=150)
            if r.random() < 0.7:
                px, py = to_world(origin, yaw, r.uniform(1.5, W - 1.5), r.uniform(1.5, setback - 1.2))
                place(r.choice(["SM_PalmTree_Short", "SM_PalmTree", "SM_CoconutPalm", "SM_CrotonPlanter", "SM_Hedge"]), px, py, 0.0, r.uniform(0, 360))
            if r.random() < 0.35:
                fx, fy = to_world(origin, yaw, 0.2, 0.3)
                place("SM_ChainLink_10m", fx, fy, 0.0, yaw, shadow=False, cull=90)
            yard(r, origin, yaw, W, D, hx, hw, hd, setback)


def yard(r, origin, yaw, W, D, hx, hw, hd, setback):
    """Stage 14: a lived-in lot. A mailbox at the curb, flowering shrubs, an AC condenser by the wall,
    and behind the house a fenced back yard with a shade tree, often a pool, sometimes a shed."""
    def at(lx, ly):
        return to_world(origin, yaw, lx, ly)
    mx, my = at(hx + hw * 0.5 + r.uniform(-3, 3), 0.6)
    place("SM_Mailbox", mx, my, 0.0, yaw, cull=60, shadow=False)
    if r.random() < 0.45:
        bx, by = at(r.choice([hx - 0.8, hx + hw + 0.8]), setback + r.uniform(0.5, hd * 0.6))
        place("SM_Bougainvillea", bx, by, 0.0, r.uniform(0, 360), cull=90)
    if r.random() < 0.55:
        cx, cy = at(hx + hw + 0.7, setback + hd * 0.7)
        place("SM_ACCondenser", cx, cy, 0.0, yaw, cull=50)
    back0 = setback + hd + 0.5
    depth = D - back0 - 0.4
    if depth < 3.0:
        return
    # Privacy fence around the back yard (back line and both sides).
    for lx in (0.2,) if W < 10.5 else (0.2, W / 2):
        fx, fy = at(lx, D - 0.3)
        place("SM_WoodFence_10m" if W >= 10.5 else "SM_WoodFence_5m", fx, fy, 0.0, yaw, shadow=False, cull=90)
    for side_x in (0.2, W - 0.2):
        n = max(1, int(depth / 5.0))
        for k in range(n):
            fx, fy = at(side_x, back0 + k * 5.0)
            place("SM_WoodFence_5m", fx, fy, 0.0, yaw + 90, shadow=False, cull=90)
    if r.random() < 0.7:
        tx, ty = at(r.uniform(2.0, W - 2.0), back0 + depth * r.uniform(0.55, 0.9))
        place(r.choice(["SM_ShadeTree", "SM_ShadeTree_B", "SM_SeaGrape"]), tx, ty, 0.0, r.uniform(0, 360), cull=400, hlod=False)
    if depth > 9.0 and r.random() < 0.35:
        pl = "SM_Pool_8x4" if W > 13 else "SM_Pool_6x3"
        px, py = at(W / 2 - (4.0 if pl == "SM_Pool_8x4" else 3.0), back0 + 2.2)
        place(pl, px, py, 0.02, yaw, cull=160, collision="complex")
    elif r.random() < 0.3:
        sx, sy = at(W - 4.0, D - 3.2)
        place("SM_Shed", sx, sy, 0.0, yaw, cull=120)


def streetscape():
    """Stage 14: corner name signs at every intersection, manholes in the lanes, storm drains at the
    curbs, and downtown planters, bike racks and parking meters on the streets with parking."""
    r = CP.rng_for("streetscape", "all")
    for e, n, x, y in CP.intersections():
        if not (CP.PLAY[0] - 2 < x < CP.PLAY[1] + 2 and CP.PLAY[2] - 2 < y < CP.PLAY[3] + 2):
            continue
        if in_lp(x, y, 2.0):
            continue
        # North-west corner, set back along the sidewalk so it never meets a signal pole.
        sx, sy = n.a0 - 1.2, e.a1 + 3.2
        place("SM_StreetCornerSign", sx, sy, 0.0, 0.0, cull=120, shadow=False,
              overrides={"Sign_StreetBayshore": CP.street_sign_key(e), "Sign_StreetCoral": CP.street_sign_key(n)})
        for (dx, dy) in ((1, 1), (-1, -1)):
            place("SM_StormDrain", x + dx * (n.width / 2 + 6.0), y + dy * (e.width / 2 - 0.05), 0.0, 0.0 if dy > 0 else 180.0, cull=60, shadow=False, collision="none")
    for s in CP.STREETS:
        for lo, hi in SEGS.get(s.name, []):
            t = lo + 14.0
            while t < hi - 14.0:
                o = s.c + (r.uniform(-1.5, 1.5) if s.median == 0 else s.c * 0 + (s.median / 2 + 2.0) * r.choice([-1, 1]))
                x, y = (t, o) if s.axis == "x" else (o, t)
                if CP.PLAY[0] < x < CP.PLAY[1] and CP.PLAY[2] < y < CP.PLAY[3] and not in_lp(x, y, 1.0):
                    place("SM_Manhole", x, y, 0.0, r.uniform(0, 360), cull=70, shadow=False, collision="none")
                t += r.uniform(38.0, 60.0)
            if s.parking and s.kind != "collector":
                t = lo + 10.0
                while t < hi - 10.0:
                    for side in (-1, 1):
                        o = s.c + side * (s.width / 2 + 0.55)
                        x, y = (t, o) if s.axis == "x" else (o, t)
                        if CP.PLAY[0] < x < CP.PLAY[1] and CP.PLAY[2] < y < CP.PLAY[3] and not in_lp(x, y, 2.0) and x < -20:
                            place("SM_ParkingMeter", x, y, 0.0, 0.0, cull=60, shadow=False)
                    t += 14.0
    # Downtown sidewalks: planters and bike racks at mid-block.
    for b in BLOCKS:
        if not b.playable or b.district != "Bayfront" or b.overlaps_lp():
            continue
        for face, st in b.streets.items():
            if st is None:
                continue
            if face in "SN":
                y = b.y0 + b.sidewalk["S"] * 0.55 if face == "S" else b.y1 - b.sidewalk["N"] * 0.55
                xs = [b.x0 + (b.x1 - b.x0) * f for f in (0.33, 0.66)]
                for k, x in enumerate(xs):
                    place("SM_Planter" if k == 0 else "SM_BikeRack", x, y, 0.0, 90.0, cull=80)
            else:
                x = b.x0 + b.sidewalk["W"] * 0.55 if face == "W" else b.x1 - b.sidewalk["E"] * 0.55
                ys = [b.y0 + (b.y1 - b.y0) * f for f in (0.33, 0.66)]
                for k, y in enumerate(ys):
                    place("SM_Planter" if k == 0 else "SM_BikeRack", x, y, 0.0, 0.0, cull=80)


def backdrop_block(b):
    """Beyond the playable edge: simple masses so streets never end in a void."""
    ix0, ix1, iy0, iy1 = b.inner
    if b.centre[1] < CP.PLAY[2]:
        iy1 = min(iy1, I9.SOUTH_EDGE - 4.0)      # the strip under I-9 is part of the city now
        if iy1 - iy0 < 12:
            return
    key = "%d_%d" % (b.i, b.j)
    r = CP.rng_for("bd", key)
    north_dt = b.district == "Bayfront" and b.j >= 5
    south = b.j < 0
    east = b.centre[0] > CP.PLAY[1]
    if north_dt and r.random() < 0.6:
        # Meridian Shores: towers going up behind the construction fence.
        w, d = CK.q(min(40, ix1 - ix0 - 30)), CK.q(min(30, iy1 - iy0 - 20))
        put(CK.construction_frame("City_Construction_" + key, w, d, int(r.uniform(14, 30))), (ix0 + 6, ix0 + 6 + w, iy0 + 6, iy0 + 6 + d), "S", "construction")
        return
    tall = 1.0 if b.district == "Bayfront" else 0.0
    cells = []
    nx = max(1, int((ix1 - ix0) / 34))
    ny = max(1, int((iy1 - iy0) / 34))
    for i in range(nx):
        for j in range(ny):
            cells.append((ix0 + i * (ix1 - ix0) / nx + 1, ix0 + (i + 1) * (ix1 - ix0) / nx - 1, iy0 + j * (iy1 - iy0) / ny + 1, iy0 + (j + 1) * (iy1 - iy0) / ny - 1))
    for c in cells:
        w, d = round((c[1] - c[0]) / 6) * 6, round((c[3] - c[2]) / 6) * 6
        if b.district == "Bayfront":
            h = r.choice([18, 24, 36, 48, 60]) if not south else r.choice([9, 12, 15])
            mat = r.choice(["Punched_Grey", "Punched_Cream", "Punched_White"])
        else:
            h = r.choice([4, 4, 5, 8]) if not east else r.choice([5, 6, 9])
            mat = r.choice(["Punched_Pink", "Punched_Cream", "Punched_White", "Punched_Sand"])
        name = "City_Mass_%d_%d_%d_%s" % (w, d, h, mat.split("_")[1])
        if "SM_" + name not in objects:
            a, _ = CK.backdrop_mass(name, w, d, h, mat)
            finish(a)
        place("SM_" + name, c[0], c[2], 0.0, 0.0, hlod=True)


for b in BLOCKS:
    rec = CP.recipe(b)
    if b.i < 0:
        if b.playable:
            waterfront(b, rec)
        continue
    if not b.playable:
        backdrop_block(b)
        continue
    if b.district == "Bayfront":
        downtown_block(b, rec)
    else:
        lasp_block(b, rec)

# Interiors last (each block's default ground, minus the LP strip).
for b in BLOCKS:
    ix0, ix1, iy0, iy1 = b.inner
    g_rect(ix0, ix1, iy0, iy1, -0.02, INTERIOR[(b.i, b.j)], 0.3)

# ===================================================================== street furniture
def side_points(s, lo, hi, every, offset, start=10.0):
    """Points along both sidewalks of a segment: (x, y, facing toward the street)."""
    out = []
    t = lo + start
    k = 0
    while t < hi - 6.0:
        for side in (-1, 1):
            o = s.c + side * (s.width / 2 + offset)
            face = ("S" if side > 0 else "N") if s.axis == "x" else ("W" if side > 0 else "E")
            # alternate the two sides so lights stagger
            if (k + (side > 0)) % 2 == 0:
                out.append((t, o, face) if s.axis == "x" else (o, t, face))
        t += every
        k += 1
    return out


def furniture():
    r = CP.rng_for("furniture")
    for s in CP.STREETS:
        for lo, hi in SEGS[s.name]:
            for (x, y, face) in side_points(s, lo, hi, 18.0, 0.65):
                if in_lp(x, y, 1.0) or not (CP.PLAY[0] - 20 < x < CP.PLAY[1] + 20 and CP.PLAY[2] - 20 < y < CP.PLAY[3] + 20):
                    continue
                place("SM_StreetLight", x, y, 0.0, YAW[face], cull=0)
            for (x, y, face) in side_points(s, lo, hi, 16.0, 1.4, start=18.0):
                if in_lp(x, y, 1.0) or not (CP.PLAY[0] < x < CP.PLAY[1] and CP.PLAY[2] < y < CP.PLAY[3]):
                    continue
                if x < -20 or s.kind != "local":
                    place("SM_TreeGrate", x, y, 0.0, collision="none")
                    place(r.choice(["SM_RoyalPalm", "SM_PalmTree"]) if x < -20 else r.choice(["SM_PalmTree", "SM_PalmTree_Short"]), x, y, 0.0, r.uniform(0, 360))
            # Median palms.
            if s.median > 0:
                t = lo + 10.0
                while t < hi - 10.0:
                    x, y = (t, s.c) if s.axis == "x" else (s.c, t)
                    if CP.PLAY[0] - 40 < x < CP.PLAY[1] + 40 and CP.PLAY[2] - 40 < y < CP.PLAY[3] + 40:
                        place("SM_CoconutPalm" if s.name == "Bayshore Dr" else "SM_RoyalPalm", x, y, 0.0, r.uniform(0, 360))
                    t += 11.0
            # Parked cars.
            if s.parking:
                for side in (-1, 1):
                    t = lo + 9.0
                    while t < hi - 9.0:
                        o = s.c + side * (s.width / 2 - 1.15)
                        x, y = (t, o) if s.axis == "x" else (o, t)
                        if CP.PLAY[0] < x < CP.PLAY[1] and CP.PLAY[2] < y < CP.PLAY[3] and not in_lp(x, y) and r.random() < 0.55:
                            yaw = (180 if side > 0 else 0) if s.axis == "x" else (90 if side > 0 else -90)
                            place_car(x, y, yaw, r)
                        t += 7.0
    # Avenida Flores through the existing strip gets parked cars too (clear of the
    # crosswalks, the bus stop, hydrants and the pawn shop's doors).
    keep_clear = [(152 - 9, 164 + 9), (244 - 9, 256 + 9), (195, 202), (183, 193), (128, 140), (86, 94), (238, 247), (296, 304), (36, 44)]
    for y, yaw in ((5.19, 180), (-4.5, 0)):
        x = 24.0
        while x < 336.0:
            if not any(a <= x <= b for a, b in keep_clear) and r.random() < 0.6:
                place_car(x, y, yaw, r)
            x += 6.4
    # Signals and stop signs.
    for e, n, x, y in CP.intersections():
        if not (CP.PLAY[0] - 2 < x < CP.PLAY[1] + 2 and CP.PLAY[2] - 2 < y < CP.PLAY[3] + 2):
            continue
        if in_lp(x, y, 2.0) and not (e.signal or n.signal):
            continue
        if e.signal or n.signal:
            # One signal per approach, on the far right corner, its arm across that approach's lanes
            # (the traffic system switches the lamps). Approaches exist where the street continues.
            for (dx, dy) in ((1, 0), (-1, 0), (0, 1), (0, -1)):
                along, cross = (e, n) if dx else (n, e)
                came_from = (x - dx * 5.0, y - dy * 5.0)
                if dx and not (CP.street("Bayshore Dr").c + 1 < came_from[0] < CP.street("12th St").c - 1):
                    continue
                if dy and not (CP.street("Pelican St").c + 1 < came_from[1] < CP.street("Royal Palm Ave").c - 1):
                    continue
                rx, ry = dy, -dx                                    # right of the travel direction
                px = x + dx * (cross.width / 2 + 1.0) + rx * (along.width / 2 + 0.9)
                py = y + dy * (cross.width / 2 + 1.0) + ry * (along.width / 2 + 0.9)
                mesh = "SM_TrafficSignal_Long" if along.median > 0 else "SM_TrafficSignal"
                place(mesh, px, py, 0.0, math.degrees(math.atan2(dy, dx)), cull=0)
                instances[-1]["signal"] = True
        else:
            place("SM_StopSign", n.a0 - 0.8, e.a1 + 1.2, 0.0, 180)
            place("SM_StopSign", n.a1 + 0.8, e.a0 - 1.2, 0.0, 0)
    # Bus stops, bins, hydrants, news boxes near corners downtown and on Coral Way.
    for e, n, x, y in CP.intersections():
        if in_lp(x, y, 8.0) or not (CP.PLAY[0] < x < CP.PLAY[1] and CP.PLAY[2] < y < CP.PLAY[3]):
            continue
        if r.random() < 0.5:
            place("SM_FireHydrant", n.a1 + 2.2, e.a1 + 4.5, 0.0)
        if r.random() < 0.45:
            place("SM_TrashBin", n.a0 - 2.2, e.a1 + 2.4, 0.0, physics=12.0)
        if x < 0 and r.random() < 0.5:
            place("SM_NewsBox", n.a1 + 2.0, e.a0 - 2.6, 0.0, 0)
        if (e.name == "Coral Way" or x < -200) and r.random() < 0.35:
            place("SM_BusStop", n.a1 + 18.0, e.a0 - 1.9, 0.0, 0)


furniture()
streetscape()
# I-9, the Port Alamar Spur (Stage 15): deck, ramps, terminals, the strip below it.
I9K.build(place, finish, Asset, parking_lot, blockers, lambda: instances[-1].__setitem__("signal", True))
# The Pavilion's vault level underground, its head-house and storm drain, the pieces the game moves.
VK.build(place, finish, Asset)

# ===================================================================== playable edge
P0, P1, Q0, Q1 = CP.PLAY
H = 14
blockers += [
    dict(min=[P1, Q0 - 1, -2], max=[P1 + 1, Q1 + 1, H]),
    dict(min=[CP.SHORE_X + 0.5, Q1, -2], max=[P1 + 1, Q1 + 1, H]),
    # (the south wall moved to the far side of I-9: interstate_kit.build)
]
# The seawall is open: the bay is swimmable (Stage 3). The swim limit offshore is below.
# Streets that leave the playable area are closed for flood repair at the edge, and the far
# side of each edge street is fenced off.
for s in CP.STREETS:
    if s.axis == "y":
        for yb, yaw in ((Q1 - 1.0, 90), (Q0 + 1.0, 90)):
            if yb < 0 and any(ic["street"] == s.name for ic in I9.INTERCHANGES):
                continue      # open to the I-9 ramps (closed further south, past the terminals)
            if s.lo < yb < s.hi and CP.PLAY[0] < s.c < CP.PLAY[1]:
                for k in range(max(1, int(s.width / 12.0 + 0.5))):
                    place("SM_RoadBarrier", s.a0 + (k + 0.5) * s.width / max(1, int(s.width / 12.0 + 0.5)), yb, 0.0, yaw)
    else:
        xb = P1 - 1.0
        if s.lo < xb < s.hi and Q0 < s.c < Q1:
            for k in range(max(1, int(s.width / 12.0 + 0.5))):
                place("SM_RoadBarrier", xb, s.a0 + (k + 0.5) * s.width / max(1, int(s.width / 12.0 + 0.5)), 0.0, 0)
fence_r = CP.rng_for("fence")
x = CP.SHORE_X + 32.0
while x < P1 - 10:
    for y, yaw in ((Q1 + 0.3, 180),):
        if not any(s.a0 - 4 < x < s.a1 + 4 for s in CP.NS):
            place("SM_ChainLink_10m", x, y, 0.0, yaw, shadow=False, cull=200)
            if fence_r.random() < 0.12:
                place("SM_FenceSign", x + 5.0, y + (-0.02 if yaw == 0 else 0.02), 1.1, yaw, shadow=False)
    x += 10.0
y = Q0 + 2.0
while y < Q1 - 10:
    if not any(s.a0 - 4 < y < s.a1 + 4 for s in CP.EW):
        place("SM_ChainLink_10m", P1 + 0.3, y, 0.0, 90, shadow=False, cull=200)
    y += 10.0

# ===================================================================== ground tiles, water, far land
TILE = 128.0


def build_tiles(rects, prefix, collision, shadow):
    tiles = {}
    clipped = []
    for r_ in rects:
        clipped += subtract(r_, CP.LP_EXTENT)
    for r_ in clipped:
        x0, x1, y0, y1 = r_[:4]
        i0, i1 = int(math.floor(x0 / TILE)), int(math.floor((x1 - 1e-6) / TILE))
        j0, j1 = int(math.floor(y0 / TILE)), int(math.floor((y1 - 1e-6) / TILE))
        for i in range(i0, i1 + 1):
            for j in range(j0, j1 + 1):
                lo_x, hi_x = max(x0, i * TILE), min(x1, (i + 1) * TILE)
                lo_y, hi_y = max(y0, j * TILE), min(y1, (j + 1) * TILE)
                if hi_x - lo_x > 0.01 and hi_y - lo_y > 0.01:
                    tiles.setdefault((i, j), []).append((lo_x, hi_x, lo_y, hi_y) + tuple(r_[4:]))
    for (i, j), rs in sorted(tiles.items()):
        a = Asset("%s_%d_%d" % (prefix, i + 20, j + 20))
        ox, oy = i * TILE, j * TILE
        for x0, x1, y0, y1, z0, z1, mat, bevel in rs:
            a.span(x0 - ox, x1 - ox, y0 - oy, y1 - oy, z0, z1, mat, bevel)
        name = finish(a)
        place(name, ox, oy, 0.0, 0.0, shadow=shadow, collision=collision, hlod=prefix.endswith("Ground"))
    return len(tiles)


# Openings for the I-9 turn-ins: no kerb, sidewalk or median between a cross street and its ramps, and
# no palm, tree grate or street light standing in the way.
_holes = I9K.ground_holes()
_cut = []
for _r in GROUND:
    _pieces = [_r]
    if _r[5] > -0.1:                     # kerbs, sidewalks, medians, grass; not the road itself
        for _h in _holes:
            _pieces = [q for p_ in _pieces for q in subtract(p_, _h)]
    _cut += _pieces
GROUND[:] = _cut
_in_way = ("SM_RoyalPalm", "SM_CoconutPalm", "SM_PalmTree", "SM_PalmTree_Short", "SM_TreeGrate", "SM_StreetLight", "SM_Bench", "SM_TrashCan", "SM_Hydrant")
instances[:] = [i for i in instances if not (i["mesh"] in _in_way and any(h[0] - 1.0 < i["loc"][0] < h[1] + 1.0 and h[2] - 1.0 < i["loc"][1] < h[3] + 1.0 for h in _holes))]
# Nothing at street level may stand on a ramp (street lights along Pelican St stood in one).
_keep = ("SM_I9_", "SM_TrafficSignal")
_n0 = len(instances)
instances[:] = [i for i in instances if i["mesh"].startswith(_keep) or i["loc"][2] > 2.0 or not I9K.in_ramp_corridor(i["loc"][0], i["loc"][1])]
print("props cleared off the ramps: %d" % (_n0 - len(instances)))
n_ground = build_tiles(GROUND, "City_Ground", "complex", False)
n_marks = build_tiles(MARKS, "City_Marks", "none", False)

# ---- Calusa Bay: one flat plane under everything (always loaded, to the horizon), wave tiles along
# every shore (spatially loaded; they carry the moving waves and the foam line), the shore land strip,
# seawalls on the new coasts, the barrier island and the causeway on the horizon.
LX0, LX1, LY0, LY1 = CP.LAND
WZ = CP.WATER_Z
water = Asset("City_WaterFar")
water.span(-12000.0, 12000.0, -12000.0, 12000.0, WZ - 0.45, WZ - 0.4, "Water_Far")
place(finish(water), 0, 0, 0, 0, shadow=False, collision="none", always=True)


def water_tile(size=200.0, n=40):
    a = Asset("City_WaterTile")
    verts, faces = [], []
    for j in range(n + 1):
        for i in range(n + 1):
            verts.append((size * i / n, size * j / n, 0.0))
    for j in range(n):
        for i in range(n):
            k = j * (n + 1) + i
            faces.append((k, k + 1, k + n + 2, k + n + 1))
    a.mesh(verts, faces, "Water_Bay")
    return a


WT = finish(water_tile())
band = 320.0
tiles = 0
y = LY0 - band
while y < LY1 + band:
    x = LX0 - band - 200.0
    while x < LX1 + band:
        cx, cy = x + 100.0, y + 100.0
        inside_land = (LX0 + 20 < x and x + 200 < LX1 and LY0 < y and y + 200 < LY1)
        if not inside_land:
            place(WT, x, y, WZ, 0.0, shadow=False, collision="none")
            tiles += 1
        x += 200.0
    y += 200.0
land = Asset("City_ShoreLand")
bx0, bx1, by0, by1 = CP.BACKDROP
for (x0, x1, y0, y1) in ((LX0, LX1, LY0, by0), (LX0, LX1, by1, LY1), (bx1, LX1, by0, by1)):
    land.span(x0, x1, y0, y1, -0.6, -0.3, "Grass")
place(finish(land), 0, 0, 0, 0, shadow=False, collision="complex", hlod=True)
# Seawall and riprap along the north, east and south coasts, and the west coast beyond the strip.
riprap = Asset("City_Riprap_40m")
riprap.span(0, 40.0, -0.2, 0.6, -2.4, -0.25, "Concrete_Curb", bevel=0.03)
r_ = CP.rng_for("riprap")
for k in range(26):
    riprap.box((r_.uniform(0.8, 1.6), r_.uniform(0.8, 1.4), r_.uniform(0.5, 0.9)), (r_.uniform(0, 40), r_.uniform(0.9, 2.6), -1.3 + r_.uniform(-0.2, 0.3)),
               "Concrete_Raw", bevel=0.12, rot=(r_.uniform(-20, 20), r_.uniform(-20, 20), r_.uniform(0, 90)))
RR = finish(riprap)
x = LX0
while x < LX1:
    place(RR, x, LY1, 0, 0.0, hlod=True)                 # north coast, water at +y
    place(RR, x + 40.0, LY0, 0, 180.0, hlod=True)        # south coast, water at -y
    x += 40.0
y = LY0
while y < LY1:
    place(RR, LX1, y + 40.0, 0, -90.0, hlod=True)        # east coast, water at +x
    if not (by0 - 1 < y < by1 + 1):
        place("SM_Seawall_40m", CP.SHORE_X + 0.4, y, 0.0, 90.0, hlod=True)   # west coast beyond the strip
    y += 40.0
# Shore strip: low houses and palms so the coast reads as town, not a flat edge.
for k in range(90):
    side = k % 3
    if side == 0:
        px, py = r_.uniform(LX0 + 40, LX1 - 40), r_.uniform(by1 + 12, LY1 - 30)
    elif side == 1:
        px, py = r_.uniform(LX0 + 40, LX1 - 40), r_.uniform(LY0 + 20, by0 - 18)
    else:
        px, py = r_.uniform(bx1 + 15, LX1 - 30), r_.uniform(by0, by1)
    if r_.random() < 0.6:
        w, d, h = r_.choice([(12, 12, 4), (18, 12, 4), (24, 18, 5), (18, 18, 8)])
        mat = r_.choice(["Punched_Pink", "Punched_Cream", "Punched_White", "Punched_Sand"])
        name = "City_Mass_%d_%d_%d_%s" % (w, d, h, mat.split("_")[1])
        if "SM_" + name not in objects:
            a_, _ = CK.backdrop_mass(name, w, d, h, mat)
            finish(a_)
        place("SM_" + name, px, py, -0.3, r_.choice([0, 90]), hlod=True)
    else:
        place(r_.choice(["SM_PalmTree", "SM_CoconutPalm", "SM_RoyalPalm"]), px, py, -0.3, r_.uniform(0, 360), hlod=True)
# Gulf Strand on the horizon: a low island of beach hotels, and the causeway out to it.
IX0, IX1, IY0, IY1 = CP.ISLAND
island = Asset("City_Island")
island.span(IX0, IX1, IY0, IY1, -2.0, 0.4, "Grass")
island.span(IX1, IX1 + 40.0, IY0, IY1, -1.6, -0.6, "Mulch")          # the beach facing the city
k = 0
yy = IY0 + 60.0
while yy < IY1 - 60.0:
    h = r_.choice([12, 18, 24, 30, 42, 60])
    w = r_.choice([20, 28, 36])
    island.span(IX0 + 60, IX0 + 60 + w, yy, yy + r_.choice([16, 24, 30]), 0.4, h, r_.choice(["Punched_White", "Punched_Cream", "Punched_Pink"]))
    yy += r_.uniform(45, 90)
    k += 1
place(finish(island), 0, 0, 0, 0, shadow=False, collision="none", always=True)
causeway = Asset("City_Causeway")
cy0, cy1 = 196.0, 212.0
causeway.span(IX1 + 30.0, CP.SHORE_X - 150.0, cy0, cy1, 3.0, 4.0, "Concrete_White")
causeway.span(IX1 + 30.0, CP.SHORE_X - 150.0, cy0, cy0 + 0.4, 4.0, 5.0, "Concrete_White")
causeway.span(IX1 + 30.0, CP.SHORE_X - 150.0, cy1 - 0.4, cy1, 4.0, 5.0, "Concrete_White")
x = IX1 + 40.0
while x < CP.SHORE_X - 150.0:
    causeway.span(x, x + 1.6, cy0 + 3.0, cy1 - 3.0, -2.0, 3.0, "Concrete_Raw")
    x += 30.0
place(finish(causeway), 0, 0, 0, 0, shadow=False, collision="none", always=True)
# Swimmable water (AHeistWaterBody boxes, city frame, z from the bay floor to the surface) and the
# swim limit: invisible walls SWIM_LIMIT metres off the coast.
SL = CP.SWIM_LIMIT
water_bodies = [
    dict(min=[LX0 - SL - 5, LY0 - SL - 5, WZ - 12], max=[LX0, LY1 + SL + 5, WZ]),               # west (the bay)
    dict(min=[LX0, LY1, WZ - 12], max=[LX1 + SL + 5, LY1 + SL + 5, WZ]),                          # north
    dict(min=[LX0, LY0 - SL - 5, WZ - 12], max=[LX1 + SL + 5, LY0, WZ]),                          # south
    dict(min=[LX1, LY0, WZ - 12], max=[LX1 + SL + 5, LY1, WZ]),                                   # east
]
for (mn, mx) in (([LX0 - SL - 1, LY0 - SL, -12], [LX0 - SL, LY1 + SL, 12]), ([LX1 + SL, LY0 - SL, -12], [LX1 + SL + 1, LY1 + SL, 12]),
                 ([LX0 - SL, LY0 - SL - 1, -12], [LX1 + SL, LY0 - SL, 12]), ([LX0 - SL, LY1 + SL, -12], [LX1 + SL, LY1 + SL + 1, 12])):
    blockers.append(dict(min=mn, max=mx))

# ===================================================================== story cast (Chapter 1)
# Mission givers and people met along the way (AHeistNPC). yaw: facing direction (deg, CCW from +x).
npcs = [
    dict(id="June", name="June Lindquist", loc=[128.2, -7.9, 0.0], yaw=90.0, tint=[0.55, 0.50, 0.42]),       # Café Marisol ventanita
    dict(id="SalesRep", name="Brent", loc=[-447.5, 171.0, 0.0], yaw=180.0, tint=[0.08, 0.10, 0.16]),         # Meridian Tower entrance
    dict(id="Kenji", name="Kenji Mori", loc=[270.8, 11.2, 0.0], yaw=-90.0, tint=[0.05, 0.30, 0.30]),          # Fix-It Cell arcade
    dict(id="Dominic", name="Dominic Reyes", loc=[57.0, -8.4, 0.0], yaw=90.0, tint=[0.30, 0.22, 0.12]),       # Taller Ruiz
    dict(id="Benny", name="Benny Salas", loc=[288.6, 8.4, 0.0], yaw=-90.0, tint=[0.35, 0.03, 0.04]),          # Bodega La Esquina
    dict(id="Ortega", name="Mrs. Ortega", loc=[293.8, 172.4, 0.0], yaw=-90.0, tint=[0.42, 0.32, 0.45]),       # side job: Parque Delphine
    # Chapters 2 and 3
    dict(id="Mara", name="Mara Okafor", loc=[-556.5, 276.0, 0.0], yaw=180.0, tint=[0.42, 0.08, 0.26]),       # Hotel Alcazar, Bayshore Dr
    dict(id="Harlan", name="Wade Harlan", loc=[-603.0, -42.0, 0.0], yaw=90.0, tint=[0.19, 0.20, 0.21], always=True),  # marina; walks (tail)
    dict(id="SentinelGuard", name="Sentinel guard", loc=[-604.2, 220.6, 0.0], yaw=-90.0, tint=[0.03, 0.035, 0.05]),  # Pavilion north gate
    dict(id="Alex", name="Alex Kessler", loc=[-606.0, -70.0, 0.0], yaw=180.0, tint=[0.08, 0.16, 0.30]),     # marina
]
# Story objects: only usable while their step is active (bObjectiveOnly).
usables = []


def usable(uid, mesh, x, y, yaw, prompt):
    usables.append(dict(id=uid, body=mesh, lid=None, lid_offset=[0, 0, 0], loc=[x, y, 0.0], yaw=yaw, prompt=prompt, locked_prompt="",
                        required_flag="", spent_flag="", objective_only=True))


usable("GalaBinder", shared("SM_CateringCart", CK.catering_cart), -604.0, 109.0, 0.0, "Take the guest binder")
usable("PavilionPlan", shared("SM_FloorPlanEasel", CK.floor_plan_easel), -593.0, 152.0, 90.0, "Study the floor plan")
usable("CameraBox", shared("SM_CameraCabinet", CK.camera_cabinet), -607.5, 210.0, 90.0, "Photograph the camera cabinet")
usable("ServiceKeypad", shared("SM_GateKeypad", CK.gate_keypad), -601.5, 221.0, 0.0, "Look at the keypad")
areas += [
    dict(id="PavilionForecourt", name="Meridian Pavilion forecourt", min=[-598.0, 140.0, -0.5], max=[-586.0, 200.0, 4.0], discoverable=False),
    dict(id="Marina", name="The marina", min=[-612.0, -112.0, -0.5], max=[-571.0, -22.0, 5.0], discoverable=False),
    dict(id="PavilionGate", name="Pavilion service gate", min=[-612.0, 212.0, -0.5], max=[-571.0, 240.0, 5.0], discoverable=False),
    dict(id="I9Deck", name="I-9 at Calusa Boulevard", min=[-236.0, -284.0, 6.0], max=[-220.0, -268.0, 14.0], discoverable=False),
    dict(id="Exit2", name="I-9 Exit 2, 11th St", min=[425.0, -300.0, -0.5], max=[452.0, -280.0, 5.0], discoverable=False),
]
areas.append(dict(id="VargaPlaza", name="Meridian Tower, Calusa Boulevard", min=[-462.0, 140.0, -0.5], max=[-436.0, 200.0, 6.0], discoverable=True))

# ===================================================================== areas and review cameras
areas += [
    dict(id="Bayfront", name="Downtown Bayfront", min=[CP.SHORE_X, Q0, -0.5], max=[-20.0, Q1, 40.0], discoverable=True),
    dict(id="CoralWay", name="Coral Way, Las Palmas", min=[0.0, 104.0, -0.5], max=[P1, 120.0, 6.0], discoverable=True),
    dict(id="CityHall", name="City Hall", min=[-450.0, 6.0, -0.5], max=[-361.0, 40.0, 6.0], discoverable=True),
    dict(id="CalusaTrust", name="Calusa Trust Tower, Bayfront", min=[-559.0, -110.0, -0.5], max=[-474.0, -5.0, 6.0], discoverable=True),
]
cameras += [
    dict(name="HeistShot_20_SkylineFromLP", loc=[30.0, 0.5, 1.7], target=[-400.0, 40.0, 60.0], fov=70),
    dict(name="HeistShot_21_BayshoreDr", loc=[-560.0, -60.0, 1.7], target=[-570.0, 200.0, 25.0], fov=75),
    dict(name="HeistShot_22_CalusaBlvd", loc=[-455.0, -96.0, 1.8], target=[-460.0, 200.0, 30.0], fov=72),
    dict(name="HeistShot_23_CityHall", loc=[-405.0, -6.0, 1.7], target=[-405.0, 60.0, 18.0], fov=75),
    dict(name="HeistShot_24_Pavilion", loc=[-572.0, 150.0, 2.0], target=[-640.0, 170.0, 10.0], fov=78),
    dict(name="HeistShot_25_DecoRow", loc=[-200.0, 0.5, 1.7], target=[-160.0, 30.0, 8.0], fov=72),
    dict(name="HeistShot_26_LasPalmasHouses", loc=[110.0, -116.0, 1.7], target=[150.0, -150.0, 2.0], fov=75),
    dict(name="HeistShot_27_CoralWay", loc=[200.0, 112.0, 1.7], target=[320.0, 118.0, 4.0], fov=70),
    dict(name="HeistShot_28_Aerial", loc=[-150.0, -420.0, 160.0], target=[-300.0, 80.0, 0.0], fov=60),
    dict(name="HeistShot_29_ParqueDelphine", loc=[262.0, 160.0, 1.7], target=[300.0, 170.0, 2.0], fov=78),
    dict(name="HeistShot_30_EdgeEast", loc=[530.0, 0.4, 1.7], target=[600.0, 0.4, 3.0], fov=70),
    dict(name="HeistShot_31_Alcazar", loc=[-565.0, 205.0, 1.7], target=[-515.0, 280.0, 60.0], fov=70),
    dict(name="HeistShot_32_Sandpiper", loc=[-300.0, -4.0, 1.7], target=[-300.0, 40.0, 18.0], fov=78),
    dict(name="HeistShot_33_VargaCalusa", loc=[-380.0, 225.0, 1.7], target=[-410.0, 160.0, 110.0], fov=75),
    dict(name="HeistShot_34_Marina", loc=[-600.0, -100.0, 2.5], target=[-650.0, -60.0, 0.0], fov=75),
    dict(name="HeistShot_35_GasStation", loc=[380.0, -0.5, 1.7], target=[385.0, 25.0, 3.0], fov=78),
    dict(name="HeistShot_37_BayFromPavilion", loc=[-676.0, 160.0, 2.2], target=[-1400.0, 120.0, 4.0], fov=75),
    dict(name="HeistShot_38_SeawallWaves", loc=[-606.0, 40.0, 1.8], target=[-640.0, 20.0, -1.0], fov=70),
    dict(name="HeistShot_39_SouthCoast", loc=[-200.0, -575.0, 6.0], target=[150.0, -560.0, 0.0], fov=70),
    dict(name="HeistShot_36_CalusaTrustBase", loc=[-466.0, -44.0, 1.7], target=[-520.0, -55.0, 40.0], fov=75),
]

# ===================================================================== export
def export(obj):
    for o in bpy.context.view_layer.objects:
        o.select_set(False)
    obj.select_set(True)
    bpy.context.view_layer.objects.active = obj
    bpy.ops.export_scene.gltf(filepath=os.path.join(MESH_DIR, obj.name + ".glb"), export_format="GLB", use_selection=True, export_apply=True,
                              export_yup=True, export_materials="EXPORT", export_normals=True, export_texcoords=True,
                              export_tangents=False, export_animations=False, export_cameras=False, export_lights=False)


# Parked cars (streets, lots, garage decks) become cars of the vehicle collection: one
# AHeistParkedCar each (a merged mesh that swaps for a full drivable car when Eli is near).
sys.path.insert(0, os.path.join(ROOT, "Tools", "Vehicles"))
import VehicleCatalog as VC  # noqa: E402
_vl = os.path.join(ROOT, "ArtSource", "Vehicles", "VehicleLayout.json")
VEH = json.load(open(_vl))["vehicles"] if os.path.exists(_vl) else {}


def _parked_weight(v):
    c = v["cls"]
    if c in ("Supercar", "Hypercar", "Track supercar", "Electric hypercar"):
        return 0.4
    if c in ("SUV", "Crossover", "Luxury SUV", "Off-road", "Electric crossover", "Pickup"):
        return 7.0
    if c in ("Sedan", "Hatchback", "Compact"):
        return 10.0
    return 3.5


_pool = [(v["id"], _parked_weight(v)) for v in VC.VEHICLES if v["id"] in VEH]
_rp = random.Random(4517)
converted = 0
for inst in instances:
    if not inst["mesh"].startswith("SM_Car_") or not _pool:
        continue
    vid = _rp.choices([p[0] for p in _pool], weights=[p[1] for p in _pool])[0]
    spec = VEH[vid]
    inst["mesh"] = "SM_Veh_%s_Parked" % vid
    inst["vehicle"] = vid
    inst["paint"] = _rp.randrange(len(spec["paints"]))
    # The actor origin is the centre of its collision box (as for AHeistVehicle).
    inst["lift"] = round(spec["ride"] + 0.04 + (spec["H"] - spec["ride"] - 0.04) / 2, 3)
    inst["overrides"] = {}
    converted += 1
print("parked cars converted to the collection:", converted)
# Export only what is placed (the stand-in cars above are all swapped for the collection;
# props that no block uses this time are skipped instead of imported for nothing).
_placed = {i["mesh"] for i in instances} | {u["body"] for u in usables} | {u["lid"] for u in usables if u.get("lid")}
_unused = sorted(n for n in objects if n not in _placed)
print("built but not placed, not exported:", _unused)
for _n in _unused:
    del objects[_n]
known = {}
known.update(SHOP_LAYOUT["meshes"])
known.update(LP_LAYOUT["meshes"])
mesh_info = {}
for name, obj in objects.items():
    export(obj)
    mesh_info[name] = dict(tris=blender_kit.tri_count(obj), slots=[m.name for m in obj.data.materials], size=[round(v, 3) for v in obj.dimensions],
                          hash=blender_kit.mesh_hash(obj))
missing = set()
for inst in instances:
    if inst["mesh"].startswith("SM_Veh_"):
        continue      # vehicle meshes come from the vehicle pipeline (ImportVehicles.py)
    if inst["mesh"] not in mesh_info:
        if inst["mesh"] in known:
            mesh_info[inst["mesh"]] = known[inst["mesh"]]
        else:
            missing.add(inst["mesh"])
coll.hide_viewport = True
layout = dict(units="metres; city frame x east, y north, z up; yaw degrees counter-clockwise from +x", origin=[0.0, 0.0, 0.0],
              meshes=mesh_info, instances=instances, doors=[], usables=usables, npcs=npcs, areas=areas, blockers=blockers, lights=[], cameras=cameras,
              water=water_bodies)
with open(os.path.join(OUT, "CityLayout.json"), "w") as f:
    json.dump(layout, f, indent=0)
plan = dict(frame="city metres, x east, y north", shore_x=CP.SHORE_X, play=CP.PLAY, lp_extent=CP.LP_EXTENT,
            streets=[dict(name=s.name, axis=s.axis, c=s.c, width=s.width, lo=s.lo, hi=s.hi, kind=s.kind, median=s.median) for s in CP.STREETS],
            blocks=[dict(i=b.i, j=b.j, rect=[b.x0, b.x1, b.y0, b.y1], recipe=CP.recipe(b), district=b.district, playable=b.playable) for b in BLOCKS],
            footprints=footprints)
with open(os.path.join(OUT, "CityPlan.json"), "w") as f:
    json.dump(plan, f, indent=0)
bpy.ops.wm.save_as_mainfile(filepath=os.path.join(OUT, "City.blend"))
tris = sum(mesh_info[n]["tris"] for n in objects)
print("HEIST_CITY water_tiles=%d" % tiles)
print("HEIST_CITY meshes=%d instances=%d ground_tiles=%d mark_tiles=%d tris_unique=%d missing=%s" % (len(objects), len(instances), n_ground, n_marks, tris, sorted(missing)))
for n in sorted(objects, key=lambda n: -mesh_info[n]["tris"])[:12]:
    print("HEIST_CITY_MESH %-34s tris=%7d size=%s" % (n, mesh_info[n]["tris"], mesh_info[n]["size"]))
