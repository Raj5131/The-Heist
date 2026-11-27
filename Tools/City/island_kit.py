"""Blender geometry for Cayo Rosa (layout in Island.py). Called by BuildCity.py with its helpers."""
import math
import random

import Island as IS


def picket_fence(Asset, length=10.0):
    a = Asset("PicketFence_%dm" % int(length))
    a.box((length, 0.04, 0.08), (length / 2, 0, 0.3), "Paint_White")
    a.box((length, 0.04, 0.08), (length / 2, 0, 0.75), "Paint_White")
    n = int(length / 0.14)
    for k in range(n):
        x = 0.07 + k * length / n
        a.prism([(x - 0.035, 0.0), (x + 0.035, 0.0), (x + 0.035, 0.95), (x, 1.02), (x - 0.035, 0.95)], 0.025, loc=(0, -0.03, 0), material="Paint_White")
    return a


def bandstand(Asset):
    a = Asset("Bandstand")
    a.cylinder(5.2, 0.9, loc=(0, 0, 0.45), material="Concrete_Curb", segments=8)
    for k in range(8):
        t = math.radians(22.5 + 45 * k)
        a.box((0.22, 0.22, 3.2), (math.cos(t) * 4.7, math.sin(t) * 4.7, 2.5), "Paint_White", bevel=0.03)
        a.box((3.4, 0.08, 0.9), (math.cos(t + math.radians(22.5)) * 4.4, math.sin(t + math.radians(22.5)) * 4.4, 1.4), "Paint_White",
              rot=(0, 0, math.degrees(t + math.radians(22.5)) + 90))
    a.cylinder(5.6, 2.2, loc=(0, 0, 5.2), material="Metal_Roof", radius2=0.3, segments=8)
    a.sphere(0.35, (0, 0, 6.4), "Paint_White", segments=8, rings=5)
    return a


def lighthouse(Asset):
    a = Asset("Lighthouse")
    a.cylinder(4.5, 1.2, loc=(0, 0, 0.6), material="Concrete_Curb", segments=16)
    for k in range(5):
        z0 = 1.2 + k * 4.2
        r0, r1 = 3.2 - k * 0.32, 3.2 - (k + 1) * 0.32
        a.cylinder(r0, 4.2, loc=(0, 0, z0 + 2.1), material="Paint_White" if k % 2 == 0 else "Paint_Red", radius2=r1, segments=20)
    top = 1.2 + 5 * 4.2
    a.cylinder(2.4, 0.3, loc=(0, 0, top + 0.15), material="Metal_PaintedBlack", segments=20)
    a.cylinder(1.4, 2.2, loc=(0, 0, top + 1.4), material="Glass_Clear", segments=16)
    a.cylinder(1.0, 1.4, loc=(0, 0, top + 1.3), material="Light_Street", segments=12)
    a.cylinder(1.6, 1.1, loc=(0, 0, top + 3.0), material="Metal_PaintedBlack", radius2=0.2, segments=16)
    a.torus(2.3, 0.04, loc=(0, 0, top + 1.1), material="Metal_PaintedBlack", seg=24, ring=6)
    a.box((1.0, 0.1, 2.1), (0, -3.25, 2.25), "Paint_Door")
    return a


def build(h):
    """h: helpers from BuildCity (place, finish, Asset, CK, LK, g_rect, mark, place_car, lowrise_row, put,
    frame, to_world, water_bodies, blockers, footprints, WZ)."""
    place, finish, Asset, CK = h["place"], h["finish"], h["Asset"], h["CK"]
    g_rect, mark, place_car = h["g_rect"], h["mark"], h["place_car"]
    r = random.Random(1835)          # the year the Cayo Rosa light was first lit
    x0, x1, y0, y1 = IS.LAND
    # ---- land, beach, coast
    land = Asset("Island_CayoRosa_Land")
    land.span(x0, x1, y0, y1, -2.5, -0.02, "Grass")
    land.span(x0 - IS.BEACH, x1 + 30.0, y0 - IS.BEACH, y0, -2.5, -0.55, "Sand")             # south beach
    land.span(x0 - IS.BEACH, x0, y0 - IS.BEACH, y1, -2.5, -0.55, "Sand")                     # west beach
    land.span(x1, IS.POINT[0] + 14, y0 - IS.BEACH, y0 + 30, -2.5, -0.05, "Grass")           # the point
    place(finish(land), 0, 0, 0, 0, collision="complex", hlod=True)
    x = x0
    while x < x1:
        place("SM_City_Riprap_40m", x, y1, 0, 0.0, hlod=True)            # harbour side (north)
        x += 40.0
    y = y0 + 30
    while y < y1:
        place("SM_City_Riprap_40m", x1, y + 40.0, 0, -90.0, hlod=True)  # east coast
        y += 40.0
    # ---- streets: asphalt, curbs, coral-stone walks, centre lines, crosswalks, all-way stops
    xs = [c for _n, c in IS.NS]
    ys = [c for _n, c in IS.EW]
    W = IS.WIDTH
    for _n, c in IS.EW:
        g_rect(xs[0] - W / 2, xs[-1] + W / 2, c - W / 2, c + W / 2, -0.15, "Asphalt_Road", 0.3)
        for s in (-1, 1):
            g_rect(xs[0] - W / 2 - IS.SIDEWALK, xs[-1] + W / 2 + IS.SIDEWALK, c + s * W / 2, c + s * (W / 2 + IS.SIDEWALK), 0.0, "Coral_Walk")
    for _n, c in IS.NS:
        g_rect(c - W / 2, c + W / 2, ys[0] - W / 2, ys[-1] + W / 2, -0.149, "Asphalt_Road", 0.3)
        for s in (-1, 1):
            g_rect(c + s * W / 2, c + s * (W / 2 + IS.SIDEWALK), ys[0] - W / 2 - IS.SIDEWALK, ys[-1] + W / 2 + IS.SIDEWALK, 0.0, "Coral_Walk")
    for k in range(len(xs) - 1):
        for _n, c in IS.EW:
            mark(xs[k] + W / 2 + 4, xs[k + 1] - W / 2 - 4, c - 0.12, c - 0.02, "Paint_Yellow")
            mark(xs[k] + W / 2 + 4, xs[k + 1] - W / 2 - 4, c + 0.02, c + 0.12, "Paint_Yellow")
    for k in range(len(ys) - 1):
        for _n, c in IS.NS:
            mark(c - 0.12, c - 0.02, ys[k] + W / 2 + 4, ys[k + 1] - W / 2 - 4, "Paint_Yellow")
            mark(c + 0.02, c + 0.12, ys[k] + W / 2 + 4, ys[k + 1] - W / 2 - 4, "Paint_Yellow")
    for xc in xs:
        for yc in ys:
            for s in (-1, 1):
                for kk in range(6):
                    o = -W / 2 + 0.6 + kk * (W - 1.2) / 5
                    mark(xc + s * (W / 2 + 0.6), xc + s * (W / 2 + 3.0), yc + o - 0.25, yc + o + 0.25)
                    mark(xc + o - 0.25, xc + o + 0.25, yc + s * (W / 2 + 0.6), yc + s * (W / 2 + 3.0))
            place("SM_StopSign", xc - W / 2 - 0.8, yc + W / 2 + 1.2, 0.0, 180)
            place("SM_StopSign", xc + W / 2 + 0.8, yc - W / 2 - 1.2, 0.0, 0)
    # street lights along every street, palms in the walks
    for _n, c in IS.EW:
        x = xs[0] + 20
        while x < xs[-1] - 10:
            place("SM_StreetLight", x, c + W / 2 + 0.6, 0.0, 90.0, cull=0)
            place("SM_CoconutPalm", x + 14.0, c - W / 2 - 1.4, 0.0, r.uniform(0, 360))
            x += 34.0
    # ---- blocks
    fence = finish(picket_fence(Asset, 10.0))
    bs = finish(bandstand(Asset))
    for (bx0, bx1, by0, by1, i, j) in IS.blocks():
        rec = IS.recipe(i, j)
        ix0, ix1, iy0, iy1 = bx0 + IS.SIDEWALK, bx1 - IS.SIDEWALK, by0 + IS.SIDEWALK, by1 - IS.SIDEWALK
        h["footprints"].append(dict(name="Cayo Rosa", rect=[ix0, ix1, iy0, iy1], kind="park" if rec == "plaza" else "block"))
        if rec == "plaza":
            g_rect(ix0, ix1, iy0, iy1, 0.02, "Grass", 0.3)
            for (a0, a1, b0, b1) in (((ix0 + ix1) / 2 - 2, (ix0 + ix1) / 2 + 2, iy0, iy1), (ix0, ix1, (iy0 + iy1) / 2 - 2, (iy0 + iy1) / 2 + 2)):
                g_rect(a0, a1, b0, b1, 0.04, "Coral_Walk", 0.3)
            place(bs, (ix0 + ix1) / 2, (iy0 + iy1) / 2, 0.0, 0.0)
            for k in range(10):
                place(r.choice(["SM_RoyalPalm", "SM_CoconutPalm", "SM_ShadeTree", "SM_SeaGrape"]), r.uniform(ix0 + 4, ix1 - 4), r.uniform(iy0 + 4, iy1 - 4), 0.0, r.uniform(0, 360))
            for k in range(6):
                place("SM_Bench", (ix0 + ix1) / 2 + (k - 2.5) * 7, (iy0 + iy1) / 2 + 4.0, 0.0, 180)
            continue
        if rec == "main_street":
            # Two-storey pastel deco shops facing Harbor Row (north).
            h["lowrise_row"]((ix0, ix1, iy0, iy1), "N", "CayoMain_%d" % i, floors=2, r=r,
                             signs=r.sample(["Sign_Cuban", "Sign_Tienda", "Sign_Pollo", "Sign_Laundry", "Sign_Panaderia", "Sign_Botanica"], 3))
            continue
        if rec == "inn":
            res = CK.deco_hotel("Island_CayoRosaInn", ix1 - ix0 - 6, min(30.0, iy1 - iy0 - 6), floors=3, wall="Stucco_Mint", trim="Stucco_White", porch=True)
            h["put"](res, (ix0 + 3, ix1 - 3, iy0 + 3, iy0 + 3 + min(30.0, iy1 - iy0 - 6)), "S", "inn", label="Cayo Rosa Inn")
            continue
        # Cottages: conch houses with tin roofs, pastel walls, white picket fences, palms; cars at the curb.
        for face in ("S", "N"):
            n = 4
            lw = (ix1 - ix0) / n
            for k in range(n):
                lot = (ix0 + k * lw, ix0 + (k + 1) * lw, iy0, (iy0 + iy1) / 2) if face == "S" else (ix0 + k * lw, ix0 + (k + 1) * lw, (iy0 + iy1) / 2, iy1)
                origin, yaw, Wl, Dl = h["frame"](lot, face)
                variant = r.choice(["HouseCracker", "HouseCracker", "HouseMed", "HouseTile"])
                ox, oy = h["to_world"](origin, yaw, (Wl - 11.0) / 2, 4.5)
                ov = {"Stucco_Cream": r.choice(["Stucco_Mint", "Stucco_Lavender", "Stucco_Lemon", "Stucco_Sky", "Stucco_Pink", "Stucco_Peach"]),
                      "Stucco_White": "Stucco_White"}
                place("SM_" + variant, ox, oy, 0.0, yaw, overrides=ov, hlod=True, cull=600)
                fx, fy = h["to_world"](origin, yaw, 0.3, 0.4)
                place(fence, fx, fy, 0.0, yaw, shadow=False, cull=90)
                px, py = h["to_world"](origin, yaw, r.uniform(1.5, 3.0), r.uniform(1.5, 3.5))
                place(r.choice(["SM_CoconutPalm", "SM_Bougainvillea", "SM_PalmTree_Short", "SM_SeaGrape"]), px, py, 0.0, r.uniform(0, 360))
                if r.random() < 0.5:
                    cx, cy = h["to_world"](origin, yaw, Wl / 2, -IS.SIDEWALK - 1.2)
                    place_car(cx, cy, yaw + 90, r)
    # ---- harbour (north), beach (south), the lighthouse
    for k in range(4):
        dx = x0 + 40 + k * 90
        place("SM_Dock", dx, y1 + 1.0, -0.6, 90.0, hlod=True)
        place("SM_Boat", dx + 6, y1 + 18 + r.uniform(-4, 4), -1.0, r.uniform(80, 100))
    x = x0 - 10
    while x < x1 - 20:
        place("SM_Lounger", x, y0 - IS.BEACH * 0.5, -0.5, 90)
        place("SM_Umbrella", x + 1.2, y0 - IS.BEACH * 0.5 + 1.5, -0.5, 0)
        x += r.uniform(9, 16)
    lh = finish(lighthouse(Asset))
    place(lh, IS.POINT[0], IS.POINT[1], -0.05, 0.0, hlod=True, cull=0)
    # ---- swimmable water around it, and its own swim limit
    WZ = h["WZ"]
    S = IS.SWIM
    h["water_bodies"].append(dict(min=[x0 - IS.BEACH - S, y0 - IS.BEACH - S, WZ - 12], max=[x1 + S + 40, y1 + S, WZ]))
    for (mn, mx) in (([x0 - IS.BEACH - S - 1, y0 - IS.BEACH - S, -12], [x0 - IS.BEACH - S, y1 + S, 12]),
                     ([x1 + S + 40, y0 - IS.BEACH - S, -12], [x1 + S + 41, y1 + S, 12]),
                     ([x0 - IS.BEACH - S, y0 - IS.BEACH - S - 1, -12], [x1 + S + 40, y0 - IS.BEACH - S, 12]),
                     ([x0 - IS.BEACH - S, y1 + S, -12], [x1 + S + 40, y1 + S + 1, 12])):
        h["blockers"].append(dict(min=mn, max=mx))
