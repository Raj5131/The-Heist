"""Low-rise Florida commercial and mixed-use buildings (one and two storeys), from data.

Shared by BuildLasPalmas.py (Avenida Flores) and BuildCity.py (the rest of Port Alamar).
A building dict (see LasPalmasData.py for the format) becomes one Asset:
  facade at y = 0 facing -y, frontage x 0..width, depth into +y, origin at the front-left corner.
Optional keys read here: exposed=(left, right) side walls that face a street or lot,
side_mural=("left"|"right", material), graffiti=material.
"""
import math

from blender_kit import Asset

GROUND_H = 4.2     # ground floor, floor to the next slab
UPPER_H = 3.2
T = 0.3            # facade thickness
SHOP_TOP = 3.1     # top of storefront openings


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


def side_and_back_details(a, b, W, D, top):
    """Side walls that face streets or lots, the back wall, window AC units and roof clutter."""
    left, right = b.get("exposed", (False, False))
    mural_side, mural = b.get("side_mural") or (None, None)
    tag = b.get("graffiti")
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


def build_building(b, name=None):
    a = Asset(name or ("LP_" + b["id"]))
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
            if b.get("graffiti") and ox1 - ox0 > 3.0:
                a.quad(min(ox1 - ox0 - 0.4, 3.0), 1.4, loc=((ox0 + ox1) / 2, -0.035, 1.6), material=b["graffiti"])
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
