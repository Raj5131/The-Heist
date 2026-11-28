"""Build the vehicle collection in Blender.

  /Applications/Blender.app/Contents/MacOS/Blender -b --python Tools/Vehicles/BuildVehicles.py [-- --only Id,Id --preview --noexport]

For every car in VehicleCatalog.py writes to ArtSource/Vehicles/Meshes:
  SM_Veh_<Id>_Body.glb        shell, glass, lights, grille, badges, trim, interior, calipers
  SM_Veh_<Id>_Door_FL/FR(/RL/RR).glb   doors (pivot on the hinge; mirrors and handles included)
  SM_Veh_<Id>_Wheel.glb       tyre + rim + disc (pivot on the hub, outer face toward +Y)
  SM_Veh_<Id>_Steer.glb       steering wheel (pivot on the hub, column along +X)
and ArtSource/Vehicles/VehicleLayout.json (mesh info + hinge/seat/wheel data) and
Source/Heist/HeistVehicleCatalog.inl (the same specs compiled into the game).
--preview renders each car (and a doors-open view) to Saved/VehiclePreviews for review.
"""
import json
import math
import os
import sys

import bmesh
import bpy
from mathutils import Matrix, Vector

HERE = os.path.dirname(os.path.abspath(__file__))
ROOT = os.path.abspath(os.path.join(HERE, "..", ".."))
sys.path.insert(0, HERE)
sys.path.insert(0, os.path.join(ROOT, "Tools", "City"))
import blender_kit  # noqa: E402
import VehicleCatalog as VC  # noqa: E402
import vehicle_kit as VK  # noqa: E402
from vehicle_kit import CarAsset, lerp, ellipse, rounded_rect, mirror_u  # noqa: E402

OUT = os.path.join(ROOT, "ArtSource", "Vehicles")
MESH_DIR = os.path.join(OUT, "Meshes")
PREVIEW_DIR = os.path.join(ROOT, "Saved", "VehiclePreviews")
os.makedirs(MESH_DIR, exist_ok=True)

ARGS = sys.argv[sys.argv.index("--") + 1:] if "--" in sys.argv else []
ONLY = None
if "--only" in ARGS:
    ONLY = set(ARGS[ARGS.index("--only") + 1].split(","))
PREVIEW = "--preview" in ARGS
EXPORT = "--noexport" not in ARGS

SUPER = ("Supercar", "Hypercar", "Track supercar", "Electric hypercar")
TALL = ("SUV", "Crossover", "Luxury SUV", "Off-road", "Electric crossover", "Pickup")

# Viewport colours for the preview renders (Workbench uses material colours).
PREVIEW_COLORS = {
    "Car_Glass": (0.05, 0.07, 0.08), "Car_Trim": (0.03, 0.03, 0.03), "Car_Chrome": (0.8, 0.8, 0.82), "Car_Under": (0.02, 0.02, 0.02),
    "Car_Carbon": (0.06, 0.06, 0.07), "Car_Black": (0.01, 0.01, 0.01), "Car_LightHousing": (0.08, 0.08, 0.09), "Car_HeadLamp": (0.95, 0.95, 1.0),
    "Car_DRL": (1, 1, 1), "Car_TailLight": (0.6, 0.02, 0.02), "Car_BrakeLight": (0.9, 0.05, 0.05), "Car_Reverse": (0.9, 0.9, 0.9),
    "Car_Indicator": (1.0, 0.5, 0.05), "Car_Tyre": (0.03, 0.03, 0.03), "Car_Disc": (0.35, 0.35, 0.36), "Car_BedLiner": (0.05, 0.05, 0.05),
    "Car_Mirror": (0.7, 0.75, 0.8), "Car_Screen": (0.05, 0.1, 0.18), "Car_Rim_Silver": (0.7, 0.7, 0.72), "Car_Rim_Chrome": (0.9, 0.9, 0.92),
    "Car_Rim_Dark": (0.12, 0.12, 0.13), "Car_Rim_Gold": (0.7, 0.55, 0.2), "Car_Rim_Steel": (0.35, 0.36, 0.37), "Car_Rim_Carbon": (0.05, 0.05, 0.06),
    "Car_Caliper_Red": (0.7, 0.05, 0.05), "Car_Caliper_Yellow": (0.9, 0.7, 0.05), "Car_Caliper_Black": (0.05, 0.05, 0.05),
    "Car_Caliper_Silver": (0.6, 0.6, 0.6), "Car_Caliper_Blue": (0.1, 0.2, 0.7), "Car_Stripe": (0.9, 0.9, 0.9), "Car_Plate": (0.9, 0.9, 0.9),
}

# ============================================================================ per-car geometry


def stations_for(shape, v, extra):
    L = shape.L
    ds = set()
    d = 0.0
    while d < L:
        step = 0.02 if (d < 0.25 or d > L - 0.25) else 0.055
        ds.add(round(d, 4))
        d += step
    ds.add(L)
    for k in list(v["glass"]) + extra:
        for o in (-0.012, 0.0, 0.012):
            if 0 < k + o < L:
                ds.add(round(k + o, 4))
    for a in shape.axles:
        for o in (-shape.arch_r - 0.01, -shape.arch_r * 0.92, -shape.arch_r * 0.7, -shape.arch_r * 0.4, 0.0, shape.arch_r * 0.4,
                  shape.arch_r * 0.7, shape.arch_r * 0.92, shape.arch_r + 0.01):
            ds.add(round(a + o, 4))
    for t in shape.tub:
        for k in (t[0], t[1]):
            for o in (-0.02, -0.006, 0.006, 0.02):
                if 0 < k + o < L:
                    ds.add(round(k + o, 4))
    out = sorted(ds)
    merged = [out[0]]
    for x in out[1:]:
        if x - merged[-1] > 0.004:
            merged.append(x)
    return merged


def door_ranges(shape, v):
    fo, wb = v["fo"], v["wb"]
    front_arch_end = fo + shape.arch_r + 0.03
    rear_arch_start = fo + wb - shape.arch_r - 0.03
    ws, rf, rr, rg = v["glass"]
    if "cockpit" in v:
        return [("F", max(front_arch_end, v["cockpit"][0] - 0.05), min(rear_arch_start - 0.05, v["cockpit"][0] + 1.05))]
    d0 = max(front_arch_end, ws - 0.02)
    if v["doors"] == 4:
        b = rf + (rr - rf) * 0.45
        end = rear_arch_start
        if "bed" in v:
            end = min(end, v["bed"][0] - 0.12)
        else:
            end = min(end, shape.side_glass_end + 0.06)
        return [("F", d0, b - 0.03), ("R", b + 0.03, end)]
    return [("F", d0, min(rear_arch_start - 0.04, rf + (rr - rf) * 0.88))]


def b_pillar(v):
    ws, rf, rr, rg = v["glass"]
    return rf + (rr - rf) * 0.45 if v["doors"] == 4 else None


def classify(v, shape, dmid, tag, side, zc=0.0):
    ws, rf, rr, rg = v["glass"]
    ex = v["extras"]
    sup = v["cls"] in SUPER
    paint = "Car_Paint"
    if tag in ("under", "well"):
        return "Car_Under"
    if tag in ("cap_front", "cap_rear"):
        return "Car_Trim" if tag == "cap_rear" and "diffuser" in ex else paint
    if tag == "rocker":
        over_arch = shape.arch(dmid) > shape.bottom_center(dmid) + 0.01
        if over_arch and not ("cladding" in ex or "fender_flares" in ex or v["cls"] in ("Off-road", "Pickup")):
            return paint
        if "cladding" in ex or "fender_flares" in ex or v["cls"] in ("Off-road", "Pickup"):
            return "Car_Trim"
        return "Car_Carbon" if sup else paint
    if tag == "side_low":
        return "Car_Trim" if ("cladding" in ex or "fender_flares" in ex) and zc < v["ride"] + 0.3 else paint
    if tag == "side":
        return paint
    if tag == "rail":
        return paint
    if tag == "tub":
        return "Car_BedLiner" if "bed" in v else "Car_Int_%s" % v["interior"]
    gh = shape.top(dmid) - shape.belt(dmid)
    in_gh = ws < dmid < rg and gh > 0.06
    b = b_pillar(v)
    if tag == "sill":
        if in_gh and ws + 0.08 < dmid < shape.side_glass_end:
            return "Car_Chrome" if "chrome_window" in ex else "Car_Trim"
        return paint
    if tag == "gh":
        if not in_gh:
            return paint
        if b is not None and abs(dmid - b) < 0.045:
            return "Car_Trim"
        if rf + 0.03 < dmid < shape.side_glass_end - 0.03:
            return "Car_Glass"
        if ws < dmid <= rf + 0.03 and dmid > ws + 0.6 * (rf - ws):
            return "Car_Glass"
        return "Car_Black" if v.get("two_tone") else paint
    if tag == "roof_edge":
        if in_gh and ("carbon_roof" in ex) and rf < dmid < rr:
            return "Car_Carbon"
        return "Car_Black" if (v.get("two_tone") and in_gh) else paint
    if tag == "roof":
        if ws + 0.03 < dmid < rf - 0.01 and in_gh:
            return "Car_Glass"
        if rf - 0.01 <= dmid <= rr and in_gh:
            if "glass_roof" in ex:
                return "Car_Glass"
            if "carbon_roof" in ex:
                return "Car_Carbon"
            return "Car_Black" if v.get("two_tone") else paint
        if rr < dmid < rg - 0.02 and gh > 0.04:
            return "Car_Glass"
        return paint
    return paint


def door_of(v, shape, doors, dmid, tag, side):
    if side == 0:
        return None
    ok_tags = ("side_low", "side", "sill", "gh", "roof_edge") if v.get("door") != "conv" or v["cls"] in SUPER else ("side_low", "side", "sill", "gh", "roof_edge")
    if "cockpit" in v:
        ok_tags = ("side_low", "side", "sill", "rail")
    if tag not in ok_tags:
        return None
    ws, rf, rr, rg = v["glass"]
    if tag == "roof_edge" and dmid < rf - 0.02:
        return None          # the A-pillar stays on the body
    for name, d0, d1 in doors:
        if d0 < dmid < d1:
            return name + ("L" if side > 0 else "R")
    return None


def solidify(bm, faces, thickness, inner_mat_index):
    if not faces:
        return
    before = set(bm.faces)
    bmesh.ops.solidify(bm, geom=faces, thickness=thickness)
    for f in bm.faces:
        if f not in before:
            f.material_index = inner_mat_index


def split_faces(bm, faces):
    """Copy faces into a new bmesh (material indices kept) and delete them from bm."""
    out = bmesh.new()
    me = bpy.data.meshes.new("tmp")
    tmp = bm.copy()
    keep = {f.index for f in faces}
    tmp.faces.ensure_lookup_table()
    bmesh.ops.delete(tmp, geom=[f for f in tmp.faces if f.index not in keep], context="FACES")
    tmp.to_mesh(me)
    tmp.free()
    out.from_mesh(me)
    bpy.data.meshes.remove(me)
    bmesh.ops.delete(bm, geom=list(faces), context="FACES")
    return out


# ---------------------------------------------------------------------------- details
def lights_and_face(a, P, v, shape):
    """Headlights, grille, intakes, badges, taillights, plate, exhausts: projected onto the shell."""
    L, hw = shape.L, shape.hw
    make = v["make"]
    ex = v["extras"]
    head, tail, grille = v["head"], v["tail"], v["grille"]
    zh = shape.top(0.12)                      # hood front height
    wf = shape.half_width(0.18) * 0.93        # usable half width at the front
    zr = shape.top(L - 0.12)                  # deck height at the tail
    wr = shape.half_width(L - 0.16) * 0.93
    zb = shape.bottom_center(0.05) + 0.06
    chrome_trim = "chrome_bumper" in ex or grille.startswith("chrome")
    top_z = zh - 0.035

    def both(outline, mat, plane="front", **k):
        a.decal(P, plane, outline, mat, **k)
        a.decal(P, plane, mirror_u(outline), mat, **k)

    def both_tube(points_uv, radius, mat, plane="front", offset=0.01):
        for pts in (points_uv, [(-u, vv) for (u, vv) in points_uv]):
            path = a.path(P, plane, pts, offset)
            if len(path) > 1:
                a.tube_path(path, radius, mat, segments=8)

    # --------------------------------------------------------------- headlights
    hh = 0.11
    u_in, u_out = wf * 0.42, wf * 0.98
    if head in ("swept", "slim_swept"):
        hh = 0.11 if head == "swept" else 0.065
        o = [(u_in, top_z - hh), (u_out - 0.06, top_z - hh * 0.6), (u_out, top_z - 0.01), (u_in + 0.05, top_z)]
        both(o, "Car_LightHousing", offset=0.008, sides=0.007)
        both(ellipse(u_in + (u_out - u_in) * 0.42, top_z - hh * 0.5, hh * 0.32, hh * 0.32, 16), "Car_HeadLamp", offset=0.012, res=0.01)
        both(ellipse(u_in + (u_out - u_in) * 0.72, top_z - hh * 0.42, hh * 0.28, hh * 0.28, 16), "Car_HeadLamp", offset=0.012, res=0.01)
        both([(u_in + 0.02, top_z - 0.012), (u_out - 0.04, top_z - 0.02), (u_out - 0.03, top_z - 0.032), (u_in + 0.03, top_z - 0.022)], "Car_DRL", offset=0.012, res=0.008)
    elif head in ("angular",):
        o = [(u_in, top_z - 0.10), (u_out - 0.1, top_z - 0.11), (u_out, top_z - 0.04), (u_out - 0.04, top_z), (u_in + 0.1, top_z - 0.005), (u_in - 0.02, top_z - 0.05)]
        both(o, "Car_LightHousing", offset=0.008, sides=0.007)
        for k in range(3):
            both(rounded_rect(u_in + 0.06 + k * 0.075, top_z - 0.075, u_in + 0.115 + k * 0.075, top_z - 0.035, 0.01), "Car_HeadLamp", offset=0.012, res=0.008)
        both([(u_in - 0.01, top_z - 0.055), (u_out - 0.03, top_z - 0.015), (u_out - 0.04, top_z - 0.003), (u_in, top_z - 0.042)], "Car_DRL", offset=0.013, res=0.008)
    elif head in ("square", "square_c"):
        hh = 0.15 if head == "square_c" else 0.12
        o = rounded_rect(u_in + 0.05, top_z - hh, u_out - 0.03, top_z - 0.005, 0.012)
        both(o, "Car_LightHousing", offset=0.008, sides=0.007)
        both(rounded_rect(u_in + 0.09, top_z - hh + 0.03, u_in + 0.22, top_z - 0.035, 0.02), "Car_HeadLamp", offset=0.012, res=0.01)
        if head == "square_c":
            c = [(u_out - 0.06, top_z - 0.03), (u_in + 0.25, top_z - 0.03), (u_in + 0.25, top_z - hh + 0.03), (u_out - 0.06, top_z - hh + 0.03)]
            both_tube(c, 0.008, "Car_DRL", offset=0.014)
        else:
            both(rounded_rect(u_in + 0.25, top_z - hh + 0.03, u_out - 0.07, top_z - 0.035, 0.02), "Car_HeadLamp", offset=0.012, res=0.01)
        if chrome_trim:
            both_tube(o + [o[0]], 0.007, "Car_Chrome", offset=0.012)
    elif head in ("round", "round_twin", "quad_round"):
        rr_ = 0.09 if head == "round" else 0.068
        cs = [(wf * 0.7, top_z - 0.1)] if head == "round" else [(wf * 0.58, top_z - 0.085), (wf * 0.8, top_z - 0.085)]
        if head == "quad_round":
            both(rounded_rect(wf * 0.42, top_z - 0.17, wf * 0.97, top_z - 0.01, 0.02), "Car_Trim", offset=0.005, res=0.02)
        for cu, cv in cs:
            both(ellipse(cu, cv, rr_, rr_, 20), "Car_LightHousing", offset=0.009, sides=0.008)
            both(ellipse(cu, cv, rr_ * 0.55, rr_ * 0.55, 16), "Car_HeadLamp", offset=0.013, res=0.008)
            ring = ellipse(cu, cv, rr_ * 1.04, rr_ * 1.04, 20)
            both_tube(ring + [ring[0]], 0.009, "Car_Chrome", offset=0.012)
    elif head == "stacked":
        both([(u_in, top_z - 0.03), (u_out, top_z - 0.02), (u_out - 0.01, top_z - 0.005), (u_in, top_z - 0.012)], "Car_DRL", offset=0.01, res=0.008)
        o = rounded_rect(u_in + 0.1, top_z - 0.26, u_out - 0.04, top_z - 0.14, 0.02)
        both(o, "Car_LightHousing", offset=0.008, sides=0.007)
        for k in range(3):
            both(ellipse(u_in + 0.16 + k * 0.09, top_z - 0.2, 0.03, 0.03, 12), "Car_HeadLamp", offset=0.012, res=0.008)
    elif head == "slim_line":
        a.decal(P, "front", rounded_rect(-wf * 0.96, top_z - 0.032, wf * 0.96, top_z - 0.008, 0.01), "Car_DRL", offset=0.008, res=0.012, sides=0.006)
        both(rounded_rect(wf * 0.62, top_z - 0.09, wf * 0.92, top_z - 0.045, 0.015), "Car_LightHousing", offset=0.006)
        both(ellipse(wf * 0.77, top_z - 0.067, 0.02, 0.02, 12), "Car_HeadLamp", offset=0.01, res=0.008)
    elif head == "z_blade":
        o = [(u_in - 0.05, top_z - 0.06), (u_out - 0.02, top_z - 0.1), (u_out + 0.01, top_z - 0.02), (u_in + 0.05, top_z - 0.005)]
        both(o, "Car_LightHousing", offset=0.006, sides=0.006)
        z = [(u_in, top_z - 0.025), (u_out - 0.06, top_z - 0.04), (u_in + 0.12, top_z - 0.075), (u_out - 0.03, top_z - 0.08)]
        both_tube(z, 0.007, "Car_DRL", offset=0.011)
        both(ellipse(u_in + 0.2, top_z - 0.055, 0.025, 0.025, 12), "Car_HeadLamp", offset=0.01, res=0.008)
    elif head == "eye_socket":
        o = ellipse(wf * 0.66, top_z - 0.06, wf * 0.3, 0.075, 24, rot=-0.18)
        both(o, "Car_Black", offset=0.004, res=0.012)
        both(ellipse(wf * 0.7, top_z - 0.045, wf * 0.2, 0.03, 18, rot=-0.18), "Car_LightHousing", offset=0.009, sides=0.006)
        both(ellipse(wf * 0.76, top_z - 0.042, 0.022, 0.022, 12), "Car_HeadLamp", offset=0.012, res=0.008)
        both_tube([(wf * 0.45, top_z - 0.06), (wf * 0.62, top_z - 0.028), (wf * 0.88, top_z - 0.05)], 0.006, "Car_DRL", offset=0.013)
    elif head == "quad_dot":
        both(ellipse(wf * 0.7, top_z - 0.06, wf * 0.24, 0.07, 22, rot=-0.08), "Car_LightHousing", offset=0.008, sides=0.007)
        for du, dv in ((-0.04, 0.02), (0.04, 0.02), (-0.04, -0.02), (0.04, -0.02)):
            both(ellipse(wf * 0.7 + du, top_z - 0.06 + dv, 0.016, 0.016, 10), "Car_DRL", offset=0.012, res=0.006)
    elif head == "quad_bar":
        for k in range(4):
            both(rounded_rect(wf * 0.5 + k * 0.006, top_z - 0.03 - k * 0.022, wf * 0.95 - k * 0.012, top_z - 0.016 - k * 0.022, 0.006), "Car_DRL", offset=0.01, res=0.007)
        both(rounded_rect(wf * 0.48, top_z - 0.12, wf * 0.97, top_z - 0.005, 0.02), "Car_LightHousing", offset=0.006)
    # indicators at the front corners
    if head not in ("slim_line", "eye_socket", "z_blade"):
        both(rounded_rect(wf * 0.86, top_z - hh - 0.05, wf * 0.98, top_z - hh - 0.02, 0.008), "Car_Indicator", offset=0.009, res=0.008)

    # --------------------------------------------------------------- grille and intakes
    gz1 = top_z - 0.03
    gw = wf * 0.4
    if grille in ("bars_wide", "chrome_frame_bars", "truck_bars", "boxy_bars", "chrome_egg", "chrome_grid_tall", "chrome_vertical"):
        tall = {"truck_bars": 0.32, "boxy_bars": 0.22, "chrome_grid_tall": 0.42, "chrome_vertical": 0.24, "chrome_frame_bars": 0.2, "chrome_egg": 0.16}.get(grille, 0.14)
        w = {"truck_bars": wf * 0.62, "boxy_bars": wf * 0.48, "chrome_grid_tall": wf * 0.5, "chrome_vertical": wf * 0.34, "chrome_frame_bars": wf * 0.36}.get(grille, gw)
        o = rounded_rect(-w, gz1 - tall, w, gz1, 0.03)
        tex = {"truck_bars": "CarGrille_Bars", "boxy_bars": "CarGrille_Bars", "chrome_grid_tall": "CarGrille_Egg", "chrome_egg": "CarGrille_Egg",
               "chrome_vertical": "CarGrille_Vanes"}.get(grille, "CarGrille_Bars")
        a.decal(P, "front", o, tex, offset=0.006, res=0.02, uv=lambda uu, vv: (uu / 0.25, vv / 0.25))
        if grille.startswith("chrome") or chrome_trim:
            a.tube_path(a.path(P, "front", o + [o[0]], 0.012), 0.012, "Car_Chrome", segments=8)
        else:
            a.tube_path(a.path(P, "front", o + [o[0]], 0.010), 0.010, "Car_Trim", segments=8)
        if grille == "truck_bars":
            for vv in (gz1 - tall * 0.33, gz1 - tall * 0.66):
                a.tube_path(a.path(P, "front", [(-w, vv), (w, vv)], 0.02), 0.02, "Car_Chrome", segments=8)
    elif grille in ("slot_honey", "trapezoid_mesh", "mesh_big", "hex_black", "split_mesh", "oval_mesh", "oval_wide", "mouth_mesh", "diamond_mesh"):
        if grille in ("slot_honey", "trapezoid_mesh"):
            a.decal(P, "front", rounded_rect(-gw, gz1 - 0.045, gw, gz1, 0.015), "Car_Trim", offset=0.005, res=0.015)
            lo = [(-wf * 0.58, zb + 0.05), (wf * 0.58, zb + 0.05), (wf * 0.45, zb + 0.2), (-wf * 0.45, zb + 0.2)]
            a.decal(P, "front", lo, "CarGrille_Honey", offset=0.004, res=0.02, uv=lambda uu, vv: (uu / 0.15, vv / 0.15))
        elif grille == "mesh_big" or grille == "hex_black":
            o = [(-gw * 1.1, gz1), (gw * 1.1, gz1), (gw * 1.3, gz1 - 0.15), (gw * 0.8, zb + 0.08), (-gw * 0.8, zb + 0.08), (-gw * 1.3, gz1 - 0.15)]
            a.decal(P, "front", o, "CarGrille_Honey", offset=0.006, res=0.02, uv=lambda uu, vv: (uu / 0.15, vv / 0.15))
            a.tube_path(a.path(P, "front", o + [o[0]], 0.01), 0.01, "Car_Trim", segments=8)
        elif grille == "split_mesh":
            for s in (-1, 1):
                o = rounded_rect(min(s * 0.03, s * wf * 0.4), gz1 - 0.15, max(s * 0.03, s * wf * 0.4), gz1, 0.02)
                a.decal(P, "front", o, "CarGrille_Mesh", offset=0.006, res=0.02, uv=lambda uu, vv: (uu / 0.12, vv / 0.12))
        elif grille in ("oval_mesh", "oval_wide", "mouth_mesh"):
            ru = {"oval_mesh": wf * 0.3, "oval_wide": wf * 0.42, "mouth_mesh": wf * 0.62}[grille]
            rv = {"oval_mesh": 0.1, "oval_wide": 0.1, "mouth_mesh": 0.075}[grille]
            cz = gz1 - rv - 0.04 if grille != "mouth_mesh" else zb + 0.12
            o = ellipse(0, cz, ru, rv, 32)
            a.decal(P, "front", o, "CarGrille_Mesh", offset=0.006, res=0.018, uv=lambda uu, vv: (uu / 0.12, vv / 0.12))
            a.tube_path(a.path(P, "front", o + [o[0]], 0.01), 0.009, "Car_Chrome" if grille != "mouth_mesh" else "Car_Trim", segments=8)
        elif grille == "diamond_mesh":
            o = [(0, gz1 + 0.02), (wf * 0.2, gz1 - 0.1), (0, zb + 0.08), (-wf * 0.2, gz1 - 0.1)]
            a.decal(P, "front", o, "CarGrille_Mesh", offset=0.006, res=0.015, uv=lambda uu, vv: (uu / 0.1, vv / 0.1))
            a.tube_path(a.path(P, "front", o + [o[0]], 0.012), 0.012, "Car_Chrome", segments=8)
            both([(wf * 0.3, zb + 0.06), (wf * 0.85, zb + 0.06), (wf * 0.9, zb + 0.2), (wf * 0.4, zb + 0.18)], "CarGrille_Mesh", offset=0.005, res=0.02,
                 uv=lambda uu, vv: (uu / 0.1, vv / 0.1))
    elif grille in ("none_intakes", "none"):
        if grille == "none_intakes":
            both([(wf * 0.35, zb + 0.04), (wf * 0.92, zb + 0.06), (wf * 0.96, zb + 0.22), (wf * 0.45, zb + 0.18)], "CarGrille_Honey", offset=0.004, res=0.02,
                 uv=lambda uu, vv: (uu / 0.15, vv / 0.15))
            a.decal(P, "front", rounded_rect(-wf * 0.28, zb + 0.04, wf * 0.28, zb + 0.13, 0.03), "CarGrille_Honey", offset=0.004, res=0.02,
                    uv=lambda uu, vv: (uu / 0.15, vv / 0.15))
        else:
            a.decal(P, "front", rounded_rect(-wf * 0.45, zb + 0.03, wf * 0.45, zb + 0.09, 0.025), "CarGrille_Honey", offset=0.004, res=0.02,
                    uv=lambda uu, vv: (uu / 0.15, vv / 0.15))
    # lower intake / splitter on everything but trucks and classics
    if v["cls"] in SUPER or "canards" in ex:
        lip = a.path(P, "front", [(-wf * 0.9, zb - 0.02), (0, zb - 0.025), (wf * 0.9, zb - 0.02)], 0.03)
        if len(lip) > 1:
            a.tube_path(lip, 0.018, "Car_Carbon", segments=6)
    if "canards" in ex:
        for s in (-1, 1):
            loc, nrm = P.hit("front", s * wf * 0.95, zb + 0.18)
            if loc is not None:
                a.box((0.2, 0.012, 0.05), tuple(loc + Vector((-0.04, s * 0.03, 0))), "Car_Carbon", rot=(0, -8, s * 12))
    if "chrome_bumper" in ex:
        for plane, uu in (("front", wf), ("rear", wr)):
            z0 = zb + 0.12
            pts = a.path(P, plane, [(-uu * 0.98, z0), (0, z0), (uu * 0.98, z0)], 0.03)
            if len(pts) > 1:
                a.tube_path(pts, 0.035, "Car_Chrome", segments=10)

    # front badge
    badge_r = 0.055 if v["cls"] not in TALL else 0.07
    bz = gz1 - 0.06 if grille not in ("none", "none_intakes") else top_z - 0.02
    a.decal(P, "front", ellipse(0, bz, badge_r, badge_r, 20), "Badge_" + make, offset=0.016, res=0.01,
            uv=lambda uu, vv: ((uu / badge_r + 1) / 2, ((vv - bz) / badge_r + 1) / 2))

    # --------------------------------------------------------------- rear
    tz = zr - 0.04
    ui, uo = wr * 0.45, wr * 0.99
    if tail in ("split_wrap", "bar_split", "slim_l", "slim_wrap"):
        h = {"split_wrap": 0.11, "bar_split": 0.06, "slim_l": 0.05, "slim_wrap": 0.035}[tail]
        o = [(ui, tz - h), (uo - 0.02, tz - h - 0.01), (uo, tz), (ui + 0.03, tz + 0.005)]
        both(o, "Car_TailLight", plane="rear", offset=0.008, sides=0.007)
        both(rounded_rect(ui + 0.04, tz - h * 0.8, ui + 0.16, tz - h * 0.2, 0.01), "Car_BrakeLight", plane="rear", offset=0.011, res=0.008)
        if tail == "slim_l":
            both([(uo - 0.05, tz - 0.02), (uo - 0.02, tz - 0.02), (uo - 0.02, tz - 0.16), (uo - 0.05, tz - 0.16)], "Car_TailLight", plane="rear", offset=0.009, res=0.008)
        if tail == "bar_split":
            both(rounded_rect(0.09, tz - 0.03, ui, tz - 0.01, 0.008), "Car_TailLight", plane="rear", offset=0.008, res=0.01)
    elif tail == "bar_full":
        a.decal(P, "rear", rounded_rect(-uo, tz - 0.035, uo, tz - 0.005, 0.012), "Car_TailLight", offset=0.008, res=0.012, sides=0.006)
        both(rounded_rect(uo - 0.2, tz - 0.06, uo, tz, 0.012), "Car_BrakeLight", plane="rear", offset=0.011, res=0.01)
    elif tail in ("vertical", "vertical_tall", "truck_vertical"):
        h = {"vertical": 0.22, "vertical_tall": 0.42, "truck_vertical": 0.36}[tail]
        zt = tz + (0.25 if tail == "vertical_tall" else 0.0)
        both(rounded_rect(uo - 0.11, zt - h, uo, zt, 0.015), "Car_TailLight", plane="rear", offset=0.009, sides=0.008)
        both(rounded_rect(uo - 0.09, zt - h * 0.45, uo - 0.02, zt - h * 0.15, 0.01), "Car_BrakeLight", plane="rear", offset=0.012, res=0.008)
        both(rounded_rect(uo - 0.09, zt - h * 0.85, uo - 0.02, zt - h * 0.6, 0.01), "Car_Reverse", plane="rear", offset=0.012, res=0.008)
    elif tail in ("square_wide", "square_small"):
        w = 0.42 if tail == "square_wide" else 0.14
        o = rounded_rect(uo - w, tz - 0.14, uo - 0.01, tz - 0.01, 0.012)
        both(o, "Car_TailLight", plane="rear", offset=0.008, sides=0.007)
        both(rounded_rect(uo - w + 0.03, tz - 0.1, uo - w + 0.12, tz - 0.05, 0.01), "Car_Reverse", plane="rear", offset=0.011, res=0.008)
        if chrome_trim:
            both_tube(o + [o[0]], 0.007, "Car_Chrome", plane="rear", offset=0.011)
    elif tail in ("quad_round", "round_twin", "ring_round"):
        cs = [(wr * 0.62, tz - 0.06), (wr * 0.84, tz - 0.06)] if tail != "ring_round" else [(wr * 0.74, tz - 0.06)]
        for cu, cv in cs:
            rad = 0.055 if tail != "ring_round" else 0.075
            both(ellipse(cu, cv, rad, rad, 20), "Car_TailLight", plane="rear", offset=0.009, sides=0.008)
            if tail == "ring_round":
                both(ellipse(cu, cv, rad * 0.6, rad * 0.6, 16), "Car_Black", plane="rear", offset=0.012, res=0.008)
            else:
                both(ellipse(cu, cv, rad * 0.45, rad * 0.45, 14), "Car_BrakeLight", plane="rear", offset=0.012, res=0.008)
    elif tail == "z_blade":
        both([(ui, tz - 0.08), (uo - 0.04, tz - 0.1), (uo, tz - 0.01), (ui + 0.06, tz)], "Car_Black", plane="rear", offset=0.006, sides=0.006)
        both_tube([(ui + 0.02, tz - 0.02), (uo - 0.05, tz - 0.03), (ui + 0.12, tz - 0.07), (uo - 0.03, tz - 0.08)], 0.008, "Car_TailLight", plane="rear", offset=0.011)
    # third brake light
    if v["cls"] not in SUPER and "bed" not in v and not v.get("open_top"):
        a.decal(P, "rear", rounded_rect(-0.16, shape.top(v["glass"][2] + 0.06) - 0.03, 0.16, shape.top(v["glass"][2] + 0.06) - 0.012, 0.006),
                "Car_BrakeLight", offset=0.006, res=0.01)
    # rear badge, model name, plate
    rbz = tz - 0.1
    a.decal(P, "rear", ellipse(0, rbz, 0.045, 0.045, 18), "Badge_" + make, offset=0.012, res=0.008,
            uv=lambda uu, vv: ((-uu / 0.045 + 1) / 2, ((vv - rbz) / 0.045 + 1) / 2))
    nz = rbz - 0.075
    a.decal(P, "rear", rounded_rect(wr * 0.3, nz - 0.02, wr * 0.3 + 0.26, nz + 0.02, 0.001), "CarName_" + v["id"], offset=0.008, res=0.012,
            uv=lambda uu, vv: (1 - (uu - wr * 0.3) / 0.26, (vv - nz + 0.02) / 0.04))
    pz = shape.bottom_center(L - 0.05) + 0.2
    if "bed" in v:
        pz = v["ride"] + 0.55
    a.decal(P, "rear", rounded_rect(-0.153, pz, 0.153, pz + 0.153, 0.008), "Plate_PortAlamar", offset=0.006, res=0.02,
            uv=lambda uu, vv: (1 - (uu + 0.153) / 0.306, (vv - pz) / 0.153))
    # exhausts
    ez = shape.bottom_center(L - 0.05) + 0.07
    tips = []
    if "dual_exhaust" in ex:
        tips = [(s * wr * 0.7, ez) for s in (-1, 1)]
    elif "quad_exhaust" in ex:
        tips = [(s * (wr * 0.6 + k * 0.11), ez) for s in (-1, 1) for k in (0, 1)]
    elif "center_exhaust" in ex:
        tips = [(-0.06, ez + 0.2), (0.06, ez + 0.2)]
    elif "hex_exhaust" in ex:
        tips = [(0.0, ez + 0.14)]
    elif not v.get("ev"):
        tips = [(-wr * 0.65, ez)]
    for u, vv in tips:
        loc, nrm = P.hit("rear", u, vv)
        if loc is not None:
            rad = 0.045 if "hex_exhaust" not in ex else 0.07
            a.cylinder(rad, 0.14, loc=(loc.x - 0.02, loc.y, loc.z), material="Car_Chrome", rot=(0, 90, 0), segments=16 if "hex_exhaust" not in ex else 6)
            a.cylinder(rad * 0.8, 0.02, loc=(loc.x - 0.085, loc.y, loc.z), material="Car_Under", rot=(0, 90, 0), segments=16 if "hex_exhaust" not in ex else 6)
    if "diffuser" in ex:
        for k in range(-3, 4):
            loc, nrm = P.hit("rear", k * wr * 0.18, shape.bottom_center(L - 0.1) + 0.05)
            if loc is not None:
                a.box((0.35, 0.012, 0.14), (loc.x + 0.12, loc.y, loc.z), "Car_Carbon")


def body_extras(a, P, v, shape):
    L, hw = shape.L, shape.hw
    ex = v["extras"]
    ws, rf, rr, rg = v["glass"]
    X = lambda d: L / 2 - d  # noqa: E731

    # wipers
    if not v.get("open_top"):
        for s, ln in ((1, 0.55), (-1, 0.48)):
            d = ws + 0.04
            z = shape.top(d) + 0.012
            a.box((0.03, ln, 0.012), (X(d), s * 0.18, z), "Car_Trim", rot=(0, 0, s * 6))
    # side mirrors are on the doors (see door assets); side vents / intakes
    for side, plane in ((1, "left"), (-1, "right")):
        if "side_vents" in ex:
            d0 = v["fo"] + shape.arch_r + 0.05
            o = [(X(d0), shape.belt(d0) - 0.16), (X(d0 + 0.22), shape.belt(d0) - 0.13), (X(d0 + 0.22), shape.belt(d0) - 0.09), (X(d0), shape.belt(d0) - 0.07)]
            a.decal(P, plane, o if side > 0 else list(reversed(o)), "CarGrille_Honey", offset=0.004, res=0.012, uv=lambda uu, vv: (uu / 0.1, vv / 0.1),
                    flip=side < 0)
        if "side_intakes" in ex:
            dr = v["fo"] + v["wb"] - shape.arch_r - 0.08
            zt = shape.belt(dr - 0.2) - 0.1
            o = [(X(dr - 0.55), zt - 0.03), (X(dr), zt), (X(dr), zt - 0.24), (X(dr - 0.18), zt - 0.2)]
            a.decal(P, plane, o if side > 0 else list(reversed(o)), "CarGrille_Honey", offset=0.003, res=0.02, uv=lambda uu, vv: (uu / 0.15, vv / 0.15),
                    flip=side < 0)
        if "side_blade" in ex:
            pts = [(X(d), shape.belt(d) - 0.2) for d in (ws, (ws + rr) / 2, rr + 0.3)]
            path = a.path(P, plane, pts, 0.01)
            if len(path) > 1:
                a.tube_path(path, 0.016, "Car_Chrome", segments=8)
        if "fender_flares" in ex:
            for ax in shape.axles:
                arc = []
                for k in range(13):
                    t = math.radians(10 + 160 * k / 12)
                    arc.append((X(ax) + math.cos(t) * (shape.arch_r + 0.02), shape.r + math.sin(t) * (shape.arch_r + 0.02)))
                path = a.path(P, plane, arc, 0.012)
                if len(path) > 1:
                    a.tube_path(path, 0.035, "Car_Trim", segments=8)
        if "step_bars" in ex:
            d0, d1 = v["fo"] + shape.arch_r + 0.08, v["fo"] + v["wb"] - shape.arch_r - 0.08
            y = side * (shape.half_width((d0 + d1) / 2) - 0.02)
            a.tube_path([(X(d0), y, v["ride"] + 0.05), (X(d1), y, v["ride"] + 0.05)], 0.035, "Car_Chrome" if v["cls"] == "SUV" else "Car_Trim", segments=10)
        if "stripes" in ex:
            pass
        if "chrome_belt" in ex:
            pts = [(X(d), shape.belt(d) - 0.07) for d in (ws - 0.05, (ws + rr) / 2, min(rg, L - 0.4))]
            path = a.path(P, plane, pts, 0.004)
            if len(path) > 1:
                a.tube_path(path, 0.005, "Car_Chrome", segments=6)
    # roof rails / rack
    if "roof_rails" in ex or "roof_rack" in ex:
        for s in (-1, 1):
            d0, d1 = rf + 0.08, rr - 0.04
            y = s * (shape.ring((d0 + d1) / 2)[0][13][0] - 0.03)
            z0, z1 = shape.top(d0) - 0.01, shape.top(d1) - 0.01
            a.tube_path([(X(d0), y, z0 + 0.05), (X(d1), y, z1 + 0.05)], 0.016, "Car_Trim", segments=8)
            for d in (d0, d1):
                a.box((0.06, 0.03, 0.06), (X(d), y, shape.top(d) + 0.02), "Car_Trim")
        if "roof_rack" in ex:
            for k in range(4):
                d = rf + 0.12 + k * (rr - rf - 0.2) / 3
                a.box((0.03, 2 * (shape.hw - 0.2), 0.03), (X(d), 0, shape.top(d) + 0.06), "Car_Trim")
    # hood scoop / vents / louvres / stripes
    if "hood_scoop" in ex:
        d = ws * 0.5
        z = shape.top(d)
        a.prism([(-0.22, 0), (0.22, 0), (0.18, 0.05), (-0.16, 0.06)], 0.42, loc=(X(d), 0, z - 0.005), material="Car_Paint", bevel=0.01)
        a.box((0.02, 0.36, 0.035), (X(d) + 0.2, 0, z + 0.025), "Car_Trim")
    if "hood_vents" in ex:
        for s in (-1, 1):
            d = ws * 0.45
            o = rounded_rect(X(d) - 0.12, s * 0.2 - 0.06, X(d) + 0.12, s * 0.2 + 0.06, 0.02)
            a.decal(P, "top", o, "CarGrille_Honey", offset=0.003, res=0.012, uv=lambda uu, vv: (uu / 0.08, vv / 0.08))
    if "engine_louvres" in ex:
        for k in range(6):
            d = rr + 0.45 + k * 0.12
            a.decal(P, "top", rounded_rect(X(d) - 0.03, -0.32, X(d) + 0.03, 0.32, 0.01), "Car_Black", offset=0.003, res=0.03)
    if "stripes" in ex:
        for s in (-1, 1):
            o = [(L / 2 + 0.1, s * 0.12 - 0.07), (L / 2 + 0.1, s * 0.12 + 0.07), (-L / 2 - 0.1, s * 0.12 + 0.07), (-L / 2 - 0.1, s * 0.12 - 0.07)]
            a.decal(P, "top", o, "Car_Stripe", offset=0.0025, res=0.05)
    if "spine" in ex:
        pts = [(X(d), 0, shape.top(d) + 0.02) for d in (rf + 0.1, rr, rr + 0.5, L - 0.3)]
        a.tube_path(pts, 0.022, "Car_Carbon" if "carbon_roof" in ex else "Car_Paint", segments=10)
    if "periscope" in ex:
        d = rr - 0.05
        a.prism([(-0.25, 0), (0.15, 0), (0.12, 0.09), (-0.05, 0.1)], 0.3, loc=(X(d), 0, shape.top(d) - 0.01), material="Car_Carbon", bevel=0.01)
        a.box((0.02, 0.26, 0.07), (X(d) + 0.13, 0, shape.top(d) + 0.04), "Car_Under")
    if "double_bubble" in ex:
        pass
    # spoilers and wings
    tz = shape.top(L - 0.1)
    span = 2 * shape.half_width(L - 0.2) * 0.9
    if "lip_spoiler" in ex or "ducktail" in ex:
        h = 0.035 if "lip_spoiler" in ex else 0.05
        a.prism([(-0.12, 0), (0.06, 0), (0.0, h)], span * 0.85, loc=(-L / 2 + 0.12, 0, tz - 0.005), material="Car_Paint" if "ducktail" in ex else "Car_Carbon", bevel=0.005)
    if "roof_spoiler" in ex:
        d = rr + 0.02
        a.prism([(-0.22, 0), (0.05, 0.0), (0.02, 0.03), (-0.2, 0.025)], 2 * shape.half_width(d) * 0.82, loc=(X(d), 0, shape.top(d) - 0.01), material="Car_Paint", bevel=0.005)
    if any(k in ex for k in ("rear_wing_low", "swan_wing", "rear_wing_active")):
        airfoil = [(-0.16, 0.0), (0.12, -0.012), (0.18, 0.004), (0.12, 0.02), (-0.14, 0.022)]
        if "rear_wing_active" in ex:
            a.prism(airfoil, span * 0.9, loc=(-L / 2 + 0.28, 0, tz + 0.03), material="Car_Carbon", bevel=0.004)
        else:
            hgt = 0.2 if "rear_wing_low" in ex else 0.32
            xw = -L / 2 + 0.22
            a.prism([(x * 1.3, z * 1.3) for x, z in airfoil], span * 0.98, loc=(xw, 0, tz + hgt), material="Car_Carbon", bevel=0.004)
            for s in (-1, 1):
                a.box((0.34, 0.012, 0.16), (xw, s * span * 0.49, tz + hgt + 0.02), "Car_Carbon")
                if "swan_wing" in ex:
                    a.tube_path([(xw + 0.18, s * 0.38, tz - 0.01), (xw + 0.12, s * 0.38, tz + hgt * 0.7), (xw, s * 0.38, tz + hgt + 0.035)], 0.014, "Car_Carbon", segments=8)
                else:
                    a.box((0.05, 0.02, hgt), (xw + 0.02, s * span * 0.32, tz + hgt / 2), "Car_Carbon")
    if "longtail" in ex:
        pass
    if "hood_ornament" in ex:
        d = 0.15
        a.box((0.06, 0.015, 0.07), (X(d), 0, shape.top(d) + 0.03), "Car_Chrome", bevel=0.005)
    if "tow_hitch" in ex:
        a.box((0.22, 0.07, 0.07), (-L / 2 - 0.08, 0, v["ride"] + 0.32), "Car_Trim")
        a.sphere(0.025, (-L / 2 - 0.18, 0, v["ride"] + 0.37), "Car_Chrome", segments=10, rings=6)
    if "spare_wheel" in ex:
        wheel_parts(a, v, loc=(-L / 2 - 0.13, 0, v["ride"] + 0.85), axis="x", with_disc=False)
    if "roll_hoops" in ex:
        c0 = v["cockpit"][0]
        for s in (-1, 1):
            d = c0 + 0.62
            z0 = shape.belt(d)
            a.tube_path([(X(d), s * 0.52, z0), (X(d), s * 0.52, z0 + 0.25), (X(d), s * 0.25, z0 + 0.25), (X(d), s * 0.25, z0)], 0.025, "Car_Chrome", segments=10)
    # open beds and cockpits
    if "bed" in v:
        b0, b1, rail = v["bed"]
        a.box((0.06, 2 * (shape.hw - 0.08), rail - v["ride"] - 0.55), (-L / 2 + 0.06, 0, (rail + v["ride"] + 0.55) / 2), "Car_Paint", bevel=0.01)
        a.box((0.02, 0.28, 0.06), (-L / 2 + 0.025, 0, rail - 0.12), "Car_Trim")
        for k in range(7):
            y = (k - 3) * 0.24
            a.box((b1 - b0 - 0.1, 0.05, 0.015), (X((b0 + b1) / 2), y, v["ride"] + 0.63), "Car_BedLiner")
        # cab rear window
        rw = shape.half_width(v["glass"][2]) * 0.65
        a.decal(P, "rear", rounded_rect(-rw, rail + 0.08, rw, v["H"] - 0.12, 0.03), "Car_Glass", offset=0.004, res=0.03)
    if v.get("open_top"):
        d = v["glass"][0]
        z0 = shape.top(d)
        hw = shape.half_width(d) - 0.12
        a.prism([(0.0, 0.0), (0.012, 0.0), (-v["screen_top"] + z0 + 0.012, v["screen_top"] - z0), (-v["screen_top"] + z0, v["screen_top"] - z0)],
                2 * hw, loc=(X(d), 0, z0), material="Car_Glass")
        a.tube_path([(X(d), -hw, z0), (X(d) - (v["screen_top"] - z0), -hw, v["screen_top"]), (X(d) - (v["screen_top"] - z0), hw, v["screen_top"]), (X(d), hw, z0)],
                    0.016, "Car_Chrome", segments=8)
    # calipers (inside the wheels, do not turn)
    cal = {"Supercar": "Car_Caliper_Yellow", "Hypercar": "Car_Caliper_Red", "Track supercar": "Car_Caliper_Yellow", "Electric hypercar": "Car_Caliper_Blue",
           "Sports car": "Car_Caliper_Red", "Performance coupe": "Car_Caliper_Blue", "Muscle car": "Car_Caliper_Red", "Grand tourer": "Car_Caliper_Black"}.get(v["cls"], "Car_Caliper_Silver")
    for ax in shape.axles:
        for s in (-1, 1):
            y = s * (shape.hw - v["tw"] * 0.75 - 0.04)
            a.box((0.18, 0.05, 0.1), (X(ax) + (0.13 if ax == shape.axles[0] else -0.13), y, v["r"] + 0.07), cal, bevel=0.015, rot=(0, 0, 0))


def interior(a, v, shape):
    """Cabin: floor, seats, dash, console, screen. The steering wheel is its own mesh."""
    L = shape.L
    X = lambda d: L / 2 - d  # noqa: E731
    ws, rf, rr, rg = v["glass"]
    seat_c, trim_c = "Car_Seat_%s" % v["interior"], "Car_Int_%s" % v["interior"]
    floor = v["ride"] + 0.14
    hw = shape.hw - 0.12
    sup = v["cls"] in SUPER
    d_cab0 = ws - 0.05 if not v.get("open_top") else v["cockpit"][0] - 0.1
    d_cab1 = (v["bed"][0] - 0.05) if "bed" in v else (min(rg, L - 0.6) if not sup else rr + 0.15)
    if v.get("open_top"):
        d_cab1 = v["cockpit"][1]
    a.span(X(d_cab1), X(d_cab0), -hw, hw, floor - 0.02, floor, "Car_Int_black")
    # dashboard: a prism across the cabin under the windshield
    dz = shape.belt(ws + 0.4) - 0.03
    dd = ws + 0.18 if not v.get("open_top") else ws + 0.08      # front face of the dash, just behind the cowl
    a.prism([(0.0, dz - 0.4), (-0.3, dz - 0.34), (-0.32, dz - 0.02), (-0.12, dz + 0.01), (0.0, dz - 0.03)], 2 * hw, loc=(X(dd), 0, 0), material="Car_Int_black", bevel=0.02)
    a.box((0.02, 0.32 if not v.get("ev") else 0.42, 0.16), (X(dd + 0.3), 0.0, dz + 0.04), "Car_Screen", rot=(0, -20, 0))
    # driver and passenger seats
    seat_d = rf + (0.25 if sup else 0.32)
    seat_y = 0.36 if hw > 0.7 else 0.33
    hz = floor + (0.12 if sup else 0.24)
    for s in (1, -1):
        y = s * seat_y
        a.box((0.5, 0.5, 0.12), (X(seat_d) + 0.08, y, hz - 0.02), seat_c, bevel=0.04)
        a.box((0.14, 0.5, 0.62), (X(seat_d) - 0.18, y, hz + 0.3), seat_c, bevel=0.05, rot=(0, -15 if not sup else -25, 0))
        a.box((0.1, 0.26, 0.2), (X(seat_d) - 0.27, y, hz + 0.67), seat_c, bevel=0.04, rot=(0, -12, 0))
        a.box((0.5, 0.38, 0.1), (X(seat_d) + 0.08, y, floor + 0.04), "Car_Int_black")
    # console between the seats
    a.box((0.65, 0.18, 0.2), (X(seat_d) + 0.25, 0, floor + 0.12), trim_c, bevel=0.02)
    a.box((0.04, 0.03, 0.08), (X(seat_d) + 0.45, 0, floor + 0.26), "Car_Chrome", bevel=0.01)
    # rear bench
    if v["doors"] == 4 or v["cls"] in ("Performance coupe", "Muscle car", "Muscle coupe", "Classic muscle", "Grand tourer", "Sports car"):
        rd = seat_d + (0.85 if v["doors"] == 4 else 0.7)
        if rd < d_cab1 - 0.15:
            a.box((0.45, 2 * (hw - 0.05), 0.12), (X(rd) + 0.05, 0, hz - 0.04), seat_c, bevel=0.04)
            a.box((0.14, 2 * (hw - 0.05), 0.5), (X(rd) - 0.2, 0, hz + 0.24), seat_c, bevel=0.05, rot=(0, -18, 0))
    # pillars and headliner (a dark ceiling seen through the glass)
    if not v.get("open_top") and "bed" not in v:
        a.span(X(rr), X(rf), -hw + 0.05, hw - 0.05, shape.top((rf + rr) / 2) - 0.06, shape.top((rf + rr) / 2) - 0.045, trim_c)
    return dict(seat=(X(seat_d) - 0.05, seat_y, hz + 0.02), floor=floor, dash=(X(ws + 0.3), dz))


def steering_wheel(v, shape, seat):
    a = CarAsset("Veh_%s_Steer" % v["id"])
    r = 0.18 if v["cls"] not in TALL else 0.19
    a.torus(r, 0.016, loc=(0, 0, 0), material="Car_Int_black", rot=(0, 90, 0), seg=28, ring=8)
    for ang in (90, 210, 330):
        t = math.radians(ang)
        a.box((0.02, r * 0.9, 0.035), (0, math.cos(t) * r * 0.45, math.sin(t) * r * 0.45), "Car_Int_black", rot=(ang, 0, 0))
    a.cylinder(0.055, 0.05, loc=(0.0, 0, 0), material="Car_Int_black", rot=(0, 90, 0), segments=16)
    a.quad(0.06, 0.06, (0.03, 0, 0), rot=(0, 0, 90), material="Badge_" + v["make"])
    return a


def wheel_parts(a, v, loc=(0, 0, 0), axis="y", with_disc=True):
    """Tyre + rim (+ disc) around an axle. axis 'y' = the wheel's outer face toward +Y."""
    R, tw = v["r"], v["tw"]
    style = v["rim"]
    aspect = 0.3 if v["cls"] in SUPER else (0.55 if v["cls"] in TALL else 0.4)
    if style in ("offroad_beadlock",):
        aspect = 0.62
    rim = max(R - tw * aspect, R * 0.58)
    rot = Matrix.Identity(4) if axis == "y" else Matrix.Rotation(math.radians(90), 4, "Z")
    base = Matrix.Translation(Vector(loc)) @ rot

    def P(x, y, z):
        return tuple(base @ Vector((x, y, z)))

    # tyre: lathe a profile (radius, axial) around the axle
    prof = [(rim + 0.005, -tw / 2 + 0.01), (R - 0.03, -tw / 2), (R - 0.006, -tw / 2 + 0.02), (R, -tw / 2 + 0.05),
            (R, tw / 2 - 0.05), (R - 0.006, tw / 2 - 0.02), (R - 0.03, tw / 2), (rim + 0.005, tw / 2 - 0.01)]
    seg = 36
    verts = []
    for k in range(seg):
        t = 2 * math.pi * k / seg
        c, s = math.cos(t), math.sin(t)
        row = []
        for (rad, ax) in prof:
            rad2 = rad - (0.006 if (k % 2 == 0 and rad >= R - 0.001) else 0.0)     # tread blocks
            row.append(P(c * rad2, ax, s * rad2))
        verts.append(row)
    flat, faces = [], []
    n = len(prof)
    for row in verts:
        flat += row
    for k in range(seg):
        k2 = (k + 1) % seg
        for j in range(n - 1):
            faces.append((k * n + j, k2 * n + j, k2 * n + j + 1, k * n + j + 1))
    a.mesh(flat, faces, "Car_Tyre", smooth=True)
    # rim barrel and face
    rmat = {"multispoke_chrome": "Car_Rim_Chrome", "wire_spoke": "Car_Rim_Chrome", "sixspoke_dark": "Car_Rim_Dark", "sixlug_dark": "Car_Rim_Dark",
            "aero_carbon": "Car_Rim_Carbon", "steelie_cap": "Car_Rim_Steel", "offroad_beadlock": "Car_Rim_Dark", "centerlock": "Car_Rim_Gold" if v["cls"] == "Track supercar" else "Car_Rim_Dark",
            "rally": "Car_Rim_Steel"}.get(style, "Car_Rim_Silver")
    ax_rot = (0, 0, 0) if axis == "y" else (0, 0, 90)
    a.cylinder(rim, tw - 0.03, loc=P(0, -0.005, 0), material=rmat, rot=(90, 0, 0) if axis == "y" else (0, 90, 0), segments=32, caps=False)
    face_y = tw / 2 - 0.035
    a.cylinder(rim + 0.004, 0.02, loc=P(0, face_y, 0), material=rmat, rot=(90, 0, 0) if axis == "y" else (0, 90, 0), segments=32, radius2=rim - 0.01, caps=False)
    a.cylinder(rim * 0.98, 0.01, loc=P(0, -tw * 0.2, 0), material="Car_Under", rot=(90, 0, 0) if axis == "y" else (0, 90, 0), segments=24)  # inner shadow plate

    def spoke(t, w0, w1, r0, r1, depth=0.03, mat=None, twist=0.0):
        c, s = math.cos(t), math.sin(t)
        c2, s2 = math.cos(t + twist), math.sin(t + twist)
        px, pz = -s, c
        pts = [(c * r0 - px * w0, s * r0 - pz * w0), (c2 * r1 - px * w1, s2 * r1 - pz * w1), (c2 * r1 + px * w1, s2 * r1 + pz * w1), (c * r0 + px * w0, s * r0 + pz * w0)]
        vs = []
        for (x, z) in pts:
            vs.append(P(x, face_y + 0.012, z))
        for (x, z) in pts:
            vs.append(P(x, face_y + 0.012 - depth, z))
        a.mesh(vs, [(0, 1, 2, 3), (7, 6, 5, 4), (0, 4, 5, 1), (1, 5, 6, 2), (2, 6, 7, 3), (3, 7, 4, 0)], mat or rmat)

    hub = rim * 0.22
    if style in ("fivespoke", "fivespoke_star", "sixspoke_dark", "sixlug_alloy", "sixlug_dark", "offroad_beadlock"):
        nsp = 6 if "six" in style else (8 if style == "offroad_beadlock" else 5)
        for k in range(nsp):
            t = 2 * math.pi * k / nsp
            if style == "fivespoke_star":
                spoke(t - 0.12, 0.018, 0.02, hub, rim * 0.98)
                spoke(t + 0.12, 0.018, 0.02, hub, rim * 0.98)
            else:
                spoke(t, 0.03 if nsp > 5 else 0.034, 0.05 if nsp > 5 else 0.06, hub, rim * 0.98)
    elif style in ("tenspoke", "tenspoke_thin", "twinspoke", "centerlock"):
        nsp = 5
        for k in range(nsp):
            t = 2 * math.pi * k / nsp
            gap = 0.16 if style != "twinspoke" else 0.1
            for o in (-gap, gap):
                spoke(t + o, 0.012 if "thin" in style else 0.016, 0.022, hub, rim * 0.98)
    elif style in ("multispoke_chrome", "wire_spoke"):
        nsp = 15 if style == "multispoke_chrome" else 36
        for k in range(nsp):
            t = 2 * math.pi * k / nsp
            spoke(t, 0.008 if style == "multispoke_chrome" else 0.0025, 0.012 if style == "multispoke_chrome" else 0.0025, hub * 0.8, rim * 0.98,
                  depth=0.02 if style == "multispoke_chrome" else 0.006, twist=0.25 if style == "wire_spoke" else 0.0)
    elif style == "turbine":
        for k in range(12):
            spoke(2 * math.pi * k / 12, 0.01, 0.03, hub, rim * 0.97, twist=0.35)
    elif style in ("aero_disc", "aero_carbon", "steelie_cap", "rally"):
        disc_mat = rmat if style != "aero_disc" else "Car_Rim_Dark"
        a.cylinder(rim * 0.97, 0.012, loc=P(0, face_y + 0.004, 0), material=disc_mat, rot=(90, 0, 0) if axis == "y" else (0, 90, 0), segments=32)
        holes = 5 if style != "steelie_cap" else 8
        for k in range(holes):
            t = 2 * math.pi * k / holes + 0.3
            spoke(t, 0.02, 0.035 if style != "steelie_cap" else 0.02, rim * 0.5, rim * 0.78, depth=0.004, mat="Car_Under")
        if style == "steelie_cap":
            a.cylinder(rim * 0.42, 0.03, loc=P(0, face_y + 0.02, 0), material="Car_Rim_Chrome", rot=(90, 0, 0) if axis == "y" else (0, 90, 0), segments=24, radius2=rim * 0.3)
        if style == "rally":
            a.torus(rim * 0.95, 0.008, loc=P(0, face_y + 0.012, 0), material="Car_Chrome", rot=(90, 0, 0) if axis == "y" else (0, 0, 90), seg=32, ring=6)
    # hub cap with the maker's badge, lug nuts
    a.cylinder(hub, 0.025, loc=P(0, face_y + 0.01, 0), material=rmat, rot=(90, 0, 0) if axis == "y" else (0, 90, 0), segments=18)
    if style == "centerlock":
        a.cylinder(hub * 0.8, 0.05, loc=P(0, face_y + 0.03, 0), material="Car_Caliper_Red", rot=(90, 0, 0) if axis == "y" else (0, 90, 0), segments=6)
    else:
        nl = 6 if "six" in style or v["cls"] in ("Pickup", "Off-road") else 5
        for k in range(nl):
            t = 2 * math.pi * k / nl
            a.cylinder(0.011, 0.02, loc=P(math.cos(t) * hub * 0.62, face_y + 0.024, math.sin(t) * hub * 0.62), material="Car_Chrome",
                       rot=(90, 0, 0) if axis == "y" else (0, 90, 0), segments=6)
    if axis == "y":
        a.quad(hub * 1.1, hub * 1.1, P(0, face_y + 0.0235, 0), rot=(0, 0, 180), material="Badge_" + v["make"], lift=0.0)
    if style == "offroad_beadlock":
        for k in range(16):
            t = 2 * math.pi * k / 16
            a.cylinder(0.008, 0.015, loc=P(math.cos(t) * rim * 0.95, face_y + 0.02, math.sin(t) * rim * 0.95), material="Car_Chrome",
                       rot=(90, 0, 0) if axis == "y" else (0, 90, 0), segments=6)
    if with_disc:
        a.cylinder(rim * 0.8, 0.028, loc=P(0, -0.02, 0), material="Car_Disc", rot=(90, 0, 0) if axis == "y" else (0, 90, 0), segments=28)
    return rim


def wheel_asset(v):
    a = CarAsset("Veh_%s_Wheel" % v["id"])
    wheel_parts(a, v)
    return a


# ============================================================================ draw-call budget
# Flat-coloured parts share two vertex-colour materials (colour in RGB, roughness in A), the lamps share
# one emissive vertex-colour material, and the badge, nameplate and plate of a car share one decal
# texture. A car then draws with ~7 body sections instead of ~20.
ATLAS = {
    "Car_Trim": ((0.028, 0.028, 0.03), 0.6), "Car_Under": ((0.018, 0.018, 0.02), 0.9), "Car_Tyre": ((0.03, 0.03, 0.032), 0.85),
    "Car_BedLiner": ((0.03, 0.03, 0.032), 0.95), "Car_Black": ((0.012, 0.012, 0.014), 0.2), "Car_Stripe": ((0.85, 0.85, 0.85), 0.3),
    "Car_Caliper_Red": ((0.55, 0.02, 0.02), 0.35), "Car_Caliper_Yellow": ((0.85, 0.6, 0.02), 0.35), "Car_Caliper_Black": ((0.02, 0.02, 0.02), 0.35),
    "Car_Caliper_Silver": ((0.5, 0.5, 0.52), 0.35), "Car_Caliper_Blue": ((0.03, 0.12, 0.55), 0.35),
}
for _k, (_seat, _trim) in VC.INTERIORS.items():
    ATLAS["Car_Seat_" + _k] = (_seat, 0.6)
    ATLAS["Car_Int_" + _k] = (_trim, 0.78)
ATLAS_METAL = {
    "Car_Chrome": ((0.92, 0.92, 0.95), 0.05), "Car_Mirror": ((0.9, 0.92, 0.95), 0.02), "Car_LightHousing": ((0.03, 0.03, 0.035), 0.1),
    "Car_Rim_Silver": ((0.64, 0.65, 0.67), 0.27), "Car_Rim_Chrome": ((0.92, 0.92, 0.94), 0.05), "Car_Rim_Dark": ((0.06, 0.06, 0.065), 0.33),
    "Car_Rim_Gold": ((0.78, 0.56, 0.2), 0.27), "Car_Rim_Steel": ((0.36, 0.37, 0.38), 0.47), "Car_Disc": ((0.32, 0.32, 0.33), 0.5),
}
LAMPS = {   # colour, emissive share (x50 in the material)
    "Car_HeadLamp": ((1.0, 0.97, 0.92), 0.08), "Car_DRL": ((0.92, 0.96, 1.0), 0.6), "Car_TailLight": ((0.75, 0.015, 0.015), 0.06),
    "Car_Reverse": ((1.0, 1.0, 1.0), 0.005), "Car_Indicator": ((1.0, 0.42, 0.02), 0.02), "Car_Screen": ((0.06, 0.22, 0.32), 0.05),
}
# Decal texture layout (1024 px, origin top left): badge, plate, nameplate.
DECAL_REGIONS = {"Badge_": (0, 0, 512, 512), "Plate_": (512, 0, 1024, 256), "CarName_": (0, 512, 1024, 672)}
blender_kit.GRAPHIC_PREFIXES.append("CarDecal_")


def atlasify(asset, vid):
    """Reassign a CarAsset's faces to the shared slots, writing vertex colours and decal-atlas UVs."""
    bm = asset.bm
    col = bm.loops.layers.float_color.get("Col") or bm.loops.layers.float_color.new("Col")
    uvl = asset.uv
    old = list(asset.slots)
    new_slots = []

    def ns(name):
        if name not in new_slots:
            new_slots.append(name)
        return new_slots.index(name)
    for f in bm.faces:
        name = old[f.material_index]
        c = (1.0, 1.0, 1.0, 1.0)
        target = name
        region = None
        if name in ATLAS:
            rgb, a = ATLAS[name]
            target, c = "Car_Atlas", (*rgb, a)
        elif name in ATLAS_METAL:
            rgb, a = ATLAS_METAL[name]
            target, c = "Car_AtlasMetal", (*rgb, a)
        elif name in LAMPS:
            rgb, a = LAMPS[name]
            target, c = "Car_Lamps", (*rgb, a)
        elif name == "Car_Rim_Carbon":
            target = "Car_Carbon"
        else:
            for pre, reg in DECAL_REGIONS.items():
                if name.startswith(pre):
                    target, region = "CarDecal_" + vid, reg
        f.material_index = ns(target)
        for loop in f.loops:
            loop[col] = c
            if region:
                s_, t_ = loop[uvl].uv
                s_, t_ = min(max(s_, 0.0), 1.0), min(max(t_, 0.0), 1.0)
                x0, y0, x1, y1 = region
                loop[uvl].uv = ((x0 + s_ * (x1 - x0)) / 1024.0, 1.0 - (y0 + (1.0 - t_) * (y1 - y0)) / 1024.0)
    asset.slots = new_slots


# ============================================================================ assemble one car
def build_car(v, coll):
    shape = VK.Shape(v)
    doors = door_ranges(shape, v)
    keys = []
    for _n, d0, d1 in doors:
        keys += [d0, d1]
    if "bed" in v:
        keys += [v["bed"][0], v["bed"][1]]
    if "cockpit" in v:
        keys += list(v["cockpit"])
    if b_pillar(v):
        keys += [b_pillar(v) - 0.045, b_pillar(v) + 0.045]
    keys += [shape.side_glass_end]
    stations = stations_for(shape, v, keys)
    bm, faces = VK.loft_body(shape, stations)

    # materials and doors per face
    matnames = []

    def mi(name):
        if name not in matnames:
            matnames.append(name)
        return matnames.index(name)
    door_faces = {}
    for f, dmid, tag, side in faces:
        f.material_index = mi(classify(v, shape, dmid, tag, side, f.calc_center_median().z))
        dn = door_of(v, shape, doors, dmid, tag, side)
        if dn:
            door_faces.setdefault(dn, []).append(f)
    inner = mi("Car_Int_%s" % v["interior"])
    glass_i = mi("Car_Glass")
    bmesh.ops.triangulate(bm, faces=[f for f in bm.faces if len(f.verts) > 4])

    # projector on the closed outer shell (before doors are cut out)
    proj = VK.Projector(bm, shape.L, shape.W)

    # cut the doors out
    door_bms = {}
    for dn, fl in door_faces.items():
        fl = [f for f in fl if f.is_valid]
        door_bms[dn] = split_faces(bm, fl)

    # solidify the cabin part of the shell (inner faces in the interior colour); glass stays a single sheet
    ws, rf, rr, rg = v["glass"]
    d_lo = ws - 0.25
    d_hi = (v["bed"][1] if "bed" in v else max(shape.side_glass_end, rg) + 0.3)
    cab = []
    for f in bm.faces:
        c = f.calc_center_median()
        d = shape.L / 2 - c.x
        if f.material_index != glass_i and d_lo < d < d_hi and c.z > v["ride"] + 0.1 and matnames[f.material_index] not in ("Car_Under",):
            cab.append(f)
    solidify(bm, cab, 0.025, inner)

    body = CarAsset("Veh_%s_Body" % v["id"])
    body.add_bmesh(bm, matnames)
    bm.free()
    lights_and_face(body, proj, v, shape)
    body_extras(body, proj, v, shape)
    cabin = interior(body, v, shape)

    # doors: solidify, gap, pivot on the hinge, mirror and handle
    door_info = []
    for dn, dbm in sorted(door_bms.items()):
        side = 1 if dn.endswith("L") else -1
        front = dn.startswith("F")
        d0, d1 = [(x[1], x[2]) for x in doors if x[0] == dn[0]][0]
        # panel gap: pull the edges in by 4 mm
        cx = shape.L / 2 - (d0 + d1) / 2
        for vtx in dbm.verts:
            vtx.co.x = cx + (vtx.co.x - cx) * (1 - 0.008 / max(d1 - d0, 0.2))
        zs = [vtx.co.z for vtx in dbm.verts]
        zmid = (min(zs) + max(zs)) / 2 if zs else 0.6
        for vtx in dbm.verts:
            vtx.co.z = zmid + (vtx.co.z - zmid) * (1 - 0.008 / max(max(zs) - min(zs), 0.2))
        dbm.faces.ensure_lookup_table()
        solid = [f for f in dbm.faces if f.material_index != glass_i]
        solidify(dbm, solid, 0.05, inner)
        xh = shape.L / 2 - d0 - 0.005
        zb_ = shape.belt(d0)
        yh = side * (shape.half_width(d0) - 0.035)
        dtype = v["door"]
        if dtype == "scissor":
            hinge = Vector((xh - 0.02, yh, zb_ - 0.12))
            axis, ang = (0.0, 1.0, 0.0), 78.0
        elif dtype == "dihedral":
            hinge = Vector((xh, yh * 0.92, shape.top(d0 + 0.15) - 0.02))
            ax = Vector((-0.55, -0.25 * side, 0.8)).normalized()
            axis, ang = tuple(ax), -105.0 * side
        else:
            hinge = Vector((xh, yh, zb_ - 0.1))
            axis, ang = (0.0, 0.0, 1.0), -68.0 * side
        d = CarAsset("Veh_%s_Door_%s" % (v["id"], dn))
        d.add_bmesh(dbm, matnames)
        dbm.free()
        # mirror (front doors) and handle, built in car space, then everything moves to the hinge frame
        if front and not ("cockpit" in v and False):
            md = d0 + 0.1
            mz = shape.belt(md) + 0.06
            my = side * (shape.half_width(md) + 0.06)
            d.box((0.12, 0.17, 0.1), (shape.L / 2 - md, my, mz), "Car_Paint" if v["cls"] not in SUPER else "Car_Carbon", bevel=0.03)
            d.box((0.01, 0.14, 0.075), (shape.L / 2 - md - 0.062, my, mz), "Car_Mirror")
            d.box((0.06, 0.06, 0.03), (shape.L / 2 - md + 0.02, side * (shape.half_width(md) + 0.01), mz - 0.03), "Car_Trim")
        hd = d1 - 0.16
        hz = shape.belt(hd) - 0.08
        hy = side * (shape.half_width(hd) + (0.004 if "flush_handles" in v["extras"] else 0.012))
        d.box((0.13, 0.025, 0.025), (shape.L / 2 - hd, hy, hz), "Car_Chrome" if ("chrome_belt" in v["extras"] or "chrome_window" in v["extras"]) else "Car_Trim", bevel=0.008)
        for vtx in d.bm.verts:
            vtx.co -= hinge
        door_info.append(dict(name=dn, hinge=[round(x, 4) for x in hinge], axis=[round(x, 4) for x in axis], angle=ang, type=dtype, front=front, side=side,
                              span=[round(d0, 3), round(d1, 3)], handle=[round(shape.L / 2 - hd, 3), round(hy, 3), round(hz, 3)]))
        door_info[-1]["asset"] = d
    wheel = wheel_asset(v)
    steer = steering_wheel(v, shape, cabin["seat"])
    sx, sy, sz = cabin["seat"]
    steer_loc = (sx + 0.42 if v["cls"] not in SUPER else sx + 0.4, sy, sz + 0.42)
    return dict(shape=shape, body=body, doors=door_info, wheel=wheel, steer=steer, cabin=cabin, steer_loc=steer_loc)


# ============================================================================ main
def export(obj):
    bpy.ops.object.select_all(action="DESELECT")
    obj.select_set(True)
    bpy.context.view_layer.objects.active = obj
    me = obj.data
    if "Col" in me.color_attributes:
        # Only "Col" may go out: glTF writes every colour attribute, Unreal reads COLOR_0 only, and a
        # stray white attribute first made every tyre, seat and trim piece import white.
        for ca in [c for c in me.color_attributes if c.name != "Col"]:
            me.color_attributes.remove(ca)
        me.color_attributes.active_color = me.color_attributes["Col"]
        me.color_attributes.render_color_index = me.color_attributes.find("Col")
    kw = dict(filepath=os.path.join(MESH_DIR, obj.name + ".glb"), export_format="GLB", use_selection=True, export_apply=True,
              export_yup=True, export_materials="EXPORT", export_normals=True, export_texcoords=True,
              export_tangents=False, export_animations=False, export_cameras=False, export_lights=False)
    try:
        bpy.ops.export_scene.gltf(export_vertex_color="ACTIVE", **kw)
    except TypeError:
        bpy.ops.export_scene.gltf(export_colors=True, **kw)


def parked_mesh(v, body, door_objs, wheel, steer, built):
    """Join copies of every part, placed as on a parked car, into SM_Veh_<Id>_Parked."""
    shape = built["shape"]
    parts = []

    def dup(src, matrix):
        o = bpy.data.objects.new(src.name + "_p", src.data.copy())
        o.matrix_world = matrix
        bpy.context.scene.collection.objects.link(o)
        parts.append(o)
        return o
    base = dup(body, Matrix.Identity(4))
    for dinfo, o in door_objs:
        dup(o, Matrix.Translation(Vector(dinfo["hinge"])))
    for ax in shape.axles:
        for side in (1, -1):
            m = Matrix.Translation(Vector((shape.L / 2 - ax, side * (shape.hw - v["tw"] / 2 - 0.01), v["r"])))
            if side < 0:
                m = m @ Matrix.Diagonal((1, -1, 1, 1))
            dup(wheel, m)
    dup(steer, Matrix.Translation(Vector(built["steer_loc"])) @ Matrix.Rotation(math.radians(-25), 4, "Y"))
    bpy.ops.object.select_all(action="DESELECT")
    for o in parts:
        o.select_set(True)
    bpy.context.view_layer.objects.active = base
    bpy.ops.object.transform_apply(location=True, rotation=True, scale=True)
    # Mirrored wheels: flip their normals back after applying the negative scale.
    bpy.ops.object.join()
    base.name = "SM_Veh_%s_Parked" % v["id"]
    base.data.name = base.name
    bpy.ops.object.mode_set(mode="EDIT")
    bpy.ops.mesh.select_all(action="SELECT")
    bpy.ops.mesh.normals_make_consistent(inside=False)
    bpy.ops.object.mode_set(mode="OBJECT")
    base.hide_render = True
    return base


def clear_scene():
    for o in list(bpy.data.objects):
        bpy.data.objects.remove(o, do_unlink=True)
    for m in list(bpy.data.meshes):
        bpy.data.meshes.remove(m)


def preview(v, objs, door_objs, wheel_obj, built):
    """Workbench renders: 3/4 front, 3/4 rear, doors open."""
    scn = bpy.context.scene
    scn.render.engine = "BLENDER_WORKBENCH"
    scn.display.shading.light = "STUDIO"
    scn.display.shading.color_type = "MATERIAL"
    scn.display.shading.show_shadows = True
    scn.display.shading.show_cavity = True
    scn.render.resolution_x, scn.render.resolution_y = 900, 520
    scn.render.film_transparent = False
    scn.world = scn.world or bpy.data.worlds.new("W")
    paint = VC.P[v["paints"][0]]
    for m in bpy.data.materials:
        if m.name == "Car_Paint":
            m.diffuse_color = (*paint, 1)
        elif m.name.startswith("Car_Int_") or m.name.startswith("Car_Seat_"):
            key = m.name.split("_")[-1]
            c = VC.INTERIORS.get(key, VC.INTERIORS["black"])[0 if m.name.startswith("Car_Seat_") else 1]
            m.diffuse_color = (*c, 1)
        elif m.name.startswith(("Badge_", "CarName_")):
            m.diffuse_color = (0.8, 0.8, 0.85, 1)
        elif m.name.startswith("CarGrille_"):
            m.diffuse_color = (0.04, 0.04, 0.045, 1)
        elif m.name in PREVIEW_COLORS:
            m.diffuse_color = (*PREVIEW_COLORS[m.name], 1)
    ground = bpy.data.objects.get("PreviewGround")
    if ground is None:
        me = bpy.data.meshes.new("PreviewGround")
        me.from_pydata([(-20, -20, 0), (20, -20, 0), (20, 20, 0), (-20, 20, 0)], [], [(0, 1, 2, 3)])
        ground = bpy.data.objects.new("PreviewGround", me)
        bpy.context.scene.collection.objects.link(ground)
        gm = bpy.data.materials.new("PreviewGroundMat")
        gm.diffuse_color = (0.42, 0.42, 0.42, 1)
        me.materials.append(gm)
    cam = bpy.data.objects.get("PreviewCam")
    if cam is None:
        cam = bpy.data.objects.new("PreviewCam", bpy.data.cameras.new("PreviewCam"))
        bpy.context.scene.collection.objects.link(cam)
    scn.camera = cam
    cam.data.lens = 50
    L = v["L"]

    def shoot(name, loc, target):
        cam.location = loc
        direction = Vector(target) - Vector(loc)
        cam.rotation_euler = direction.to_track_quat("-Z", "Y").to_euler()
        scn.render.filepath = os.path.join(PREVIEW_DIR, name + ".png")
        bpy.ops.render.render(write_still=True)
    dist = L * 1.45
    shoot(v["id"] + "_A", (dist * 0.75, dist * 0.8, 1.6), (0, 0, v["H"] * 0.45))
    shoot(v["id"] + "_B", (-dist * 0.8, -dist * 0.7, 1.7), (0, 0, v["H"] * 0.45))
    cam.data.type = "ORTHO"
    cam.data.ortho_scale = L * 1.15
    shoot(v["id"] + "_D", (0, 12, v["H"] * 0.5), (0, 0, v["H"] * 0.5))
    cam.data.ortho_scale = v["W"] * 1.9
    shoot(v["id"] + "_E", (12, 0, v["H"] * 0.55), (0, 0, v["H"] * 0.55))
    shoot(v["id"] + "_F", (0, 0, 12), (0, 0, 0))
    cam.data.type = "PERSP"
    # doors open
    for dinfo, obj in door_objs:
        R = Matrix.Rotation(math.radians(dinfo["angle"]), 4, Vector(dinfo["axis"]))
        obj.matrix_world = Matrix.Translation(Vector(dinfo["hinge"])) @ R
    shoot(v["id"] + "_C", (dist * 0.25, dist * 0.95, 1.9), (0, 0, v["H"] * 0.5))
    for dinfo, obj in door_objs:
        obj.matrix_world = Matrix.Translation(Vector(dinfo["hinge"]))


def cpp_str(s):
    return '"%s"' % s.replace('"', '\\"')


def main():
    if "--cpponly" in ARGS:
        write_cpp(json.load(open(os.path.join(OUT, "VehicleLayout.json"))))
        print("VEHICLES_DONE cpp")
        return
    sel = [v for v in VC.VEHICLES if ONLY is None or v["id"] in ONLY]
    layout_path = os.path.join(OUT, "VehicleLayout.json")
    layout = json.load(open(layout_path)) if os.path.exists(layout_path) else dict(meshes={}, vehicles={})
    coll = bpy.data.collections.new("Vehicles")
    bpy.context.scene.collection.children.link(coll)
    for v in sel:
        clear_scene()
        coll = bpy.data.collections.get("Vehicles") or coll
        built = build_car(v, coll)
        for a_ in [built["body"], built["wheel"], built["steer"]] + [d["asset"] for d in built["doors"]]:
            atlasify(a_, v["id"])
        objs = []
        body = built["body"].finish(bpy.context.scene.collection)
        objs.append(body)
        door_objs = []
        for dinfo in built["doors"]:
            o = dinfo.pop("asset").finish(bpy.context.scene.collection)
            o.location = Vector(dinfo["hinge"])
            door_objs.append((dinfo, o))
            objs.append(o)
        wheel = built["wheel"].finish(bpy.context.scene.collection)
        steer = built["steer"].finish(bpy.context.scene.collection)
        shape = built["shape"]
        wheel_pos = []
        for ax in shape.axles:
            for s in (1, -1):
                wheel_pos.append([round(shape.L / 2 - ax, 4), round(s * (shape.hw - v["tw"] / 2 - 0.01), 4), round(v["r"], 4)])
        # Parked stand-in: body, closed doors, wheels and steering wheel in one mesh (one actor, few draws).
        parked = parked_mesh(v, body, door_objs, wheel, steer, built)
        if EXPORT:
            for o in [body, wheel, steer, parked] + [o for _d, o in door_objs]:
                loc = o.location.copy()
                o.location = (0, 0, 0)
                export(o)
                o.location = loc
                layout["meshes"][o.name] = dict(tris=blender_kit.tri_count(o), slots=[m.name for m in o.data.materials],
                                                size=[round(x, 3) for x in o.dimensions], hash=blender_kit.mesh_hash(o))
        layout["vehicles"][v["id"]] = dict(
            make=v["make"], model=v["model"], cls=v["cls"], L=v["L"], W=v["W"], H=v["H"], wheelbase=v["wb"], r=v["r"], tw=v["tw"], ride=v["ride"],
            mass=v["mass"], kw=v["kw"], vmax=v["vmax"], drive=v["drive"], paints=[VC.P[p] for p in v["paints"]], interior=v["interior"],
            wheels=wheel_pos, doors=[{k: x for k, x in d.items()} for d, _o in door_objs], seat=[round(x, 4) for x in built["cabin"]["seat"]],
            steer=[round(x, 4) for x in built["steer_loc"]], ev=bool(v.get("ev")), open_top=bool(v.get("open_top")), tris=blender_kit.tri_count(body))
        tris = blender_kit.tri_count(body) + sum(blender_kit.tri_count(o) for _d, o in door_objs) + 4 * blender_kit.tri_count(wheel)
        print("VEHICLE %-22s body %6d tris, total %6d, doors %d" % (v["id"], blender_kit.tri_count(body), tris, len(door_objs)))
        if PREVIEW:
            for o in [wheel]:
                o.hide_render = True
            wheel_objs = []
            for p in wheel_pos:
                w = bpy.data.objects.new("W", wheel.data)
                w.location = p
                if p[1] < 0:
                    w.scale = (1, -1, 1)
                bpy.context.scene.collection.objects.link(w)
                wheel_objs.append(w)
            st = bpy.data.objects.new("S", steer.data)
            st.location = built["steer_loc"]
            st.rotation_euler = (0, math.radians(-25), 0)
            bpy.context.scene.collection.objects.link(st)
            steer.hide_render = True
            preview(v, objs, door_objs, wheel, built)
    with open(layout_path, "w") as f:
        json.dump(layout, f, indent=0)
    write_cpp(layout)
    print("VEHICLES_DONE %d" % len(sel))


def ue_vec(p):
    """Blender car frame (m, +Y left) -> Unreal (cm, +Y right)."""
    return "FVector(%.2ff, %.2ff, %.2ff)" % (p[0] * 100, -p[1] * 100, p[2] * 100)


def write_cpp(layout):
    """One V(...) call per car; HeistVehicles.cpp defines V before including this file."""
    lines = ["// Generated by Tools/Vehicles/BuildVehicles.py from VehicleCatalog.py. Do not edit by hand.",
             "// Units: cm, kg, kW, km/h. Car frame: +X forward, +Y right, Z up, origin on the ground under the body centre.", ""]
    for vid in [v["id"] for v in VC.VEHICLES if v["id"] in layout["vehicles"]]:
        c = layout["vehicles"][vid]
        paints = ", ".join("FLinearColor(%.3ff, %.3ff, %.3ff)" % tuple(p) for p in c["paints"])
        wheels = ", ".join(ue_vec(w) for w in c["wheels"])
        doors = []
        for d in c["doors"]:
            ax = d["axis"]
            # A mirror (Y flip) turns a rotation by A about axis a into a rotation by -A about the mirrored axis.
            doors.append("FHeistVehicleDoorSpec{ TEXT(\"%s\"), %s, FVector(%.4ff, %.4ff, %.4ff), %.1ff, EHeistDoorStyle::%s, %s, %s }" % (
                d["name"], ue_vec(d["hinge"]), ax[0], -ax[1], ax[2], -d["angle"], {"conv": "Conventional", "scissor": "Scissor", "dihedral": "Dihedral"}[d["type"]],
                "true" if d["front"] else "false", ue_vec(d["handle"])))
        lines.append("V(TEXT(\"%s\"), TEXT(\"%s\"), TEXT(\"%s\"), TEXT(\"%s\"), %.1ff, %.1ff, %.1ff, %.1ff, %.1ff, %.1ff, %d, %d, %d, EHeistDrive::%s, %s, %s,"
                     % (vid, c["make"], c["model"], c["cls"], c["L"] * 100, c["W"] * 100, c["H"] * 100, c["wheelbase"] * 100, c["r"] * 100, c["ride"] * 100,
                        c["mass"], c["kw"], c["vmax"], c["drive"], "true" if c["ev"] else "false", "true" if c["open_top"] else "false"))
        lines.append("    { %s }," % paints)
        lines.append("    { %s }," % wheels)
        lines.append("    { %s }," % ", ".join(doors))
        lines.append("    %s, %s);" % (ue_vec(c["seat"]), ue_vec(c["steer"])))
    with open(os.path.join(ROOT, "Source", "Heist", "HeistVehicleCatalog.inl"), "w") as f:
        f.write("\n".join(lines) + "\n")

main()
