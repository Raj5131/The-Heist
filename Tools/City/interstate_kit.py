"""Blender geometry for I-9 (the layout lives in Interstate.py, shared with the traffic lanes).

build(place, finish, Asset, parking_lot, g_rect) is called by BuildCity.py. It adds:
  deck segments (64 m, so they stream with their cells) with lane markings and jersey barriers,
  piers and cap beams, median light poles, overhead exit-sign gantries, end walls where the spur
  is closed, the four ramps on retained fill with barriers, signals at the ramp terminals, and the
  strip under the viaduct (surface lots, fences, the new south edge).
"""
import math

import CityPlan as CP
import Interstate as I9

SEG = 64.0


def jersey(a, x0, x1, y, z, flip=False):
    """A concrete jersey barrier along x (base 0.6 m, 0.81 m tall)."""
    prof = [(-0.3, 0.0), (0.3, 0.0), (0.17, 0.26), (0.08, 0.81), (-0.08, 0.81), (-0.17, 0.26)]
    a.mesh([(x0, y + py, z + pz) for py, pz in prof] + [(x1, y + py, z + pz) for py, pz in prof],
           [tuple(range(5, -1, -1)), tuple(range(6, 12))] + [(i, (i + 1) % 6, 6 + (i + 1) % 6, 6 + i) for i in range(6)], "Concrete_Curb")


def deck_segment(Asset, k, x0, x1):
    """One piece of deck, built around its own origin (x0, Y) so it streams with its cell."""
    a = Asset("I9_Deck_%02d" % k)
    x1, x0 = x1 - x0, 0.0
    Y, Z, H, T = 0.0, I9.Z, I9.HALF, I9.DECK_T
    a.span(x0, x1, Y - H, Y + H, Z - 0.25, Z, "Asphalt_Road")                      # road surface slab
    a.span(x0, x1, Y - H + 0.6, Y + H - 0.6, Z - T, Z - 0.25, "Concrete_Raw")       # girder
    a.span(x0, x1, Y - H, Y + H, Z - 0.55, Z - 0.25, "Concrete_Raw")                # overhangs
    # Lane markings: dashed white between lanes, solid yellow (inner) and white (outer) edges.
    for d in (1, -1):
        inner = Y - d * (I9.MEDIAN / 2 + I9.INNER)
        outer = Y - d * (I9.MEDIAN / 2 + I9.INNER + I9.LANES * I9.LW)
        a.span(x0, x1, min(inner, inner - d * 0.15), max(inner, inner - d * 0.15), Z, Z + 0.012, "Paint_Yellow")
        a.span(x0, x1, min(outer, outer + d * 0.15), max(outer, outer + d * 0.15), Z, Z + 0.012, "Paint_White")
        for lane in range(1, I9.LANES):
            yl = Y - d * (I9.MEDIAN / 2 + I9.INNER + lane * I9.LW)
            x = x0 + 1.0
            while x < x1 - 3.0:
                a.span(x, x + 3.0, yl - 0.075, yl + 0.075, Z, Z + 0.012, "Paint_White")
                x += 12.0
    for y in (Y - H + 0.3, Y + H - 0.3):
        jersey(a, x0, x1, y, Z)
    jersey(a, x0, x1, Y, Z)
    return a


def pier(Asset):
    a = Asset("I9_Pier")
    Y, Z, T = 0.0, I9.Z, I9.DECK_T
    for y in (-8.0, 8.0):
        a.box((1.3, 1.3, Z - T), (0, y, (Z - T) / 2), "Concrete_Raw", bevel=0.05)
    a.box((1.8, 26.0, 1.4), (0, 0, Z - T - 0.7), "Concrete_Raw", bevel=0.05)
    return a


def light_pole(Asset):
    a = Asset("I9_LightPole")
    a.cylinder(0.12, 10.0, loc=(0, 0, 5.0), material="Metal_Brushed", radius2=0.08, segments=10)
    for s in (-1, 1):
        a.tube_path([(0, 0, 9.6), (0, s * 1.2, 10.3), (0, s * 2.4, 10.4)], 0.05, "Metal_Brushed", segments=8)
        a.box((0.7, 0.35, 0.14), (0, s * 2.6, 10.35), "Metal_PanelWhite", bevel=0.03)
        a.box((0.6, 0.28, 0.02), (0, s * 2.6, 10.27), "Light_Street")
    return a


def gantry(Asset, name, signs):
    """An overhead sign bridge across one carriageway (signs = list of (sign slot, width))."""
    a = Asset(name)
    span = I9.HALF - I9.MEDIAN / 2 + 0.4
    for y in (0.0, span):
        a.box((0.35, 0.35, 7.0), (0, y, 3.5), "Metal_Brushed")
    a.box((0.5, span, 0.5), (0, span / 2, 6.6), "Metal_Brushed")
    y = 0.8
    for slot, w in signs:
        a.box((0.12, w, 2.6), (0.15, y + w / 2, 5.6), "Metal_Brushed")
        a.quad(w - 0.1, 2.5, loc=(-0.08, y + w / 2, 5.6), rot=(0, 0, -90), material=slot)
        y += w + 0.4
    return a


def end_wall(Asset, name):
    a = Asset(name)
    a.span(-0.3, 0.3, -I9.HALF, I9.HALF, 0.0, 0.81, "Concrete_Curb")
    a.box((0.1, 3.0, 1.6), (-0.3, 0.0, 1.9), "Metal_Brushed")
    a.quad(2.9, 1.5, loc=(-0.36, 0.0, 1.9), rot=(0, 0, -90), material="Sign_I9Closed")
    return a


def ramp_mesh(Asset, name, pts):
    """A ramp on retained fill: asphalt top, concrete walls to the ground, jersey barriers, edge lines."""
    a = Asset(name)
    w = I9.RAMP_W / 2
    ox, oy = pts[0][0], pts[0][1]
    pts = [(x - ox, y - oy, z) for x, y, z in pts]
    for (x0, y0, z0), (x1, y1, z1) in zip(pts[:-1], pts[1:]):
        dx, dy = x1 - x0, y1 - y0
        L = math.hypot(dx, dy) or 1.0
        nx, ny = -dy / L * w, dx / L * w
        top = [(x0 + nx, y0 + ny, z0), (x0 - nx, y0 - ny, z0), (x1 - nx, y1 - ny, z1), (x1 + nx, y1 + ny, z1)]
        bot = [(x, y, -0.2) for (x, y, _z) in top]
        v = top + bot
        a.mesh(v, [(3, 2, 1, 0)], "Asphalt_Road")
        a.mesh(v, [(0, 1, 5, 4), (2, 3, 7, 6), (1, 2, 6, 5), (3, 0, 4, 7)], "Concrete_Raw")
        for s in (1, -1):
            ex0, ey0 = x0 + s * nx * 0.92, y0 + s * ny * 0.92
            ex1, ey1 = x1 + s * nx * 0.92, y1 + s * ny * 0.92
            a.tube_path([(ex0, ey0, z0 + 0.45), (ex1, ey1, z1 + 0.45)], 0.25, "Concrete_Curb", segments=6)
            a.mesh([(x0 + s * nx * 0.75, y0 + s * ny * 0.75, z0 + 0.01), (x0 + s * nx * 0.72, y0 + s * ny * 0.72, z0 + 0.01),
                    (x1 + s * nx * 0.72, y1 + s * ny * 0.72, z1 + 0.01), (x1 + s * nx * 0.75, y1 + s * ny * 0.75, z1 + 0.01)],
                   [(0, 1, 2, 3) if s > 0 else (3, 2, 1, 0)], "Paint_White")
    return a


def build(place, finish, Asset, parking_lot, blockers, mark_signal):
    # Deck in streaming-sized pieces, with piers and median lights.
    k = 0
    x = I9.X_W
    while x < I9.X_E - 1:
        x1 = min(I9.X_E, x + SEG)
        o = finish(deck_segment(Asset, k, x, x1))
        place(o, x, I9.Y, 0.0, 0.0, hlod=True, cull=0)
        k += 1
        x = x1
    finish(pier(Asset))
    for px in I9.pier_xs():
        place("SM_I9_Pier", px, I9.Y, 0.0, 0.0, hlod=True, cull=0)
    finish(light_pole(Asset))
    x = I9.X_W + 20.0
    while x < I9.X_E - 10.0:
        place("SM_I9_LightPole", x, I9.Y, I9.Z + 0.81, 0.0, cull=600)
        x += 64.0
    # Exit signs (eastbound toward Exit 2, westbound toward Exit 1) and the closed ends.
    e1, e2 = I9.INTERCHANGES
    finish(gantry(Asset, "I9_Gantry_EB", [("Sign_I9Exit2", 7.0), ("Sign_I9Shield", 2.2)]))
    finish(gantry(Asset, "I9_Gantry_WB", [("Sign_I9Exit1", 7.0), ("Sign_I9Shield", 2.2)]))
    for gx in (I9.OPEN[1] - 380.0, I9.OPEN[1] - 120.0):
        place("SM_I9_Gantry_EB", gx, I9.Y - I9.HALF + 0.2, I9.Z, 0.0, cull=0)      # spans the south (eastbound) carriageway
    for gx in (I9.OPEN[0] + 380.0, I9.OPEN[0] + 120.0):
        place("SM_I9_Gantry_WB", gx, I9.Y + I9.HALF - 0.2, I9.Z, 180.0, cull=0)
    finish(end_wall(Asset, "I9_EndWall"))
    for ex, yaw in ((I9.X_W + 30.0, 180.0), (I9.X_E - 30.0, 0.0)):
        place("SM_I9_EndWall", ex, I9.Y, I9.Z, yaw, cull=0)
        blockers.append(dict(min=[ex - 0.5, I9.Y - I9.HALF, I9.Z - 1], max=[ex + 0.5, I9.Y + I9.HALF, I9.Z + 6]))
    # Ramps and their terminal signals.
    widths = {s.name: s.width for s in CP.NS}
    for ic in I9.INTERCHANGES:
        for kind in ic["ramps"]:
            pts = I9.ramp(kind, ic["x"], widths[ic["street"]])
            name = "I9_Ramp_%s_%s" % (ic["exit"], kind)
            finish(ramp_mesh(Asset, name, pts))
            place("SM_" + name, pts[0][0], pts[0][1], 0.0, 0.0, hlod=True, cull=0)
        # Signals at both terminals: the ramp approach and both directions of the cross street.
        w = widths[ic["street"]]
        for ty, ramp_in in ((I9.TERM_N, "wb_off" in ic["ramps"]), (I9.TERM_S, "eb_off" in ic["ramps"])):
            appr = [(0, 1), (0, -1)]
            if ramp_in:
                appr.append((-1, 0) if ty == I9.TERM_N else (1, 0))
            for dx, dy in appr:
                rx, ry = dy, -dx
                along_w = w if dx == 0 else I9.RAMP_W
                cross_w = I9.RAMP_W if dx == 0 else w
                px = ic["x"] + dx * (cross_w / 2 + 1.0) + rx * (along_w / 2 + 0.9)
                py = ty + dy * (cross_w / 2 + 1.0) + ry * (along_w / 2 + 0.9)
                place("SM_TrafficSignal", px, py, 0.0, math.degrees(math.atan2(dy, dx)), cull=0)
                mark_signal()
    # The strip under the viaduct: surface lots between the streets, a fence and the new edge.
    xs = sorted([s for s in CP.NS if CP.PLAY[0] - 1 <= s.c <= CP.PLAY[1] + 1], key=lambda s: s.c)
    for a_, b_ in zip(xs[:-1], xs[1:]):
        x0, x1 = a_.a1 + 4.0, b_.a0 - 4.0
        if x1 - x0 < 20:
            continue
        ramps_here = any(min(p[0] for p in I9.ramp(kind, ic["x"], widths[ic["street"]])) - 4 < x1 and
                         max(p[0] for p in I9.ramp(kind, ic["x"], widths[ic["street"]])) + 4 > x0
                         for ic in I9.INTERCHANGES for kind in ic["ramps"])
        y0, y1 = (-283.0, -255.0) if ramps_here else (-300.0, -245.0)
        parking_lot((x0, x1, y0, y1), "I9lot_%d" % int(a_.c), cars=True, lights=False, axis="x", fill=0.15)
    x = CP.SHORE_X + 30.0
    while x < I9.X_E:
        place("SM_ChainLink_10m", x, I9.SOUTH_EDGE + 0.3, 0.0, 0, shadow=False, cull=200)
        x += 10.0
    blockers.append(dict(min=[CP.SHORE_X + 0.5, I9.SOUTH_EDGE - 1, -2], max=[I9.X_E + 2, I9.SOUTH_EDGE, 14]))
    blockers.append(dict(min=[CP.PLAY[1] + 0.5, I9.SOUTH_EDGE, -2], max=[CP.PLAY[1] + 1.5, CP.PLAY[2], 8.5]))     # below the deck
    for ic in I9.INTERCHANGES:
        w = widths[ic["street"]]
        for kx in range(max(1, int(w / 12.0 + 0.5))):
            place("SM_RoadBarrier", ic["x"] - w / 2 + (kx + 0.5) * w / max(1, int(w / 12.0 + 0.5)), I9.TERM_S - 9.0, 0.0, 90)

