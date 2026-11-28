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


def deck_segment(Asset, k, x0, x1, gaps=()):
    """One piece of deck, built around its own origin (x0, Y) so it streams with its cell.
    gaps: (side, gx0, gx1) world spans where a ramp joins and the edge barrier on that side opens."""
    a = Asset("I9_Deck_%02d" % k)
    gaps = [(sd, g0 - x0, g1 - x0) for sd, g0, g1 in gaps]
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
    for side, y in ((-1, Y - H + 0.3), (1, Y + H - 0.3)):
        cuts = sorted((g0, g1) for sd, g0, g1 in gaps if sd == side and g1 > x0 and g0 < x1)
        x = x0
        for g0, g1 in cuts:
            if g0 > x + 0.5:
                jersey(a, x, g0, y, Z)
            x = max(x, g1)
        if x1 > x + 0.5:
            jersey(a, x, x1, y, Z)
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


def _outside_deck(y, margin=0.0):
    """True when a point at y lies beyond the deck's edge (plus margin)."""
    return abs(y - I9.Y) >= I9.HALF + margin


def ramp_mesh(Asset, name, pts):
    """A ramp on retained fill: one continuous asphalt strip facing up (so its collision faces up too),
    concrete walls to the ground, barriers and edge lines only where the ramp is off the deck.

    Where the ramp runs onto the deck its top sits DECK_GAP under the deck surface, so the deck is what
    the wheels and the eye find there."""
    a = Asset(name)
    w = I9.RAMP_W / 2
    ox, oy = pts[0][0], pts[0][1]
    n = len(pts)
    # Mitred sideways normals: neighbouring quads share their edges, no gaps or overlaps on the bends.
    lefts = []
    for i in range(n):
        x_a, y_a = pts[max(i - 1, 0)][:2]
        x_b, y_b = pts[min(i + 1, n - 1)][:2]
        dx, dy = x_b - x_a, y_b - y_a
        L = math.hypot(dx, dy) or 1.0
        lefts.append((-dy / L, dx / L))
    top_z = [min(z, I9.Z - I9.DECK_GAP) if z > I9.Z - 0.05 else z for (_x, _y, z) in pts]
    L_top = [(x + lx * w - ox, y + ly * w - oy, z) for (x, y, _), (lx, ly), z in zip(pts, lefts, top_z)]
    R_top = [(x - lx * w - ox, y - ly * w - oy, z) for (x, y, _), (lx, ly), z in zip(pts, lefts, top_z)]
    L_bot = [(x, y, -0.2) for x, y, _ in L_top]
    R_bot = [(x, y, -0.2) for x, y, _ in R_top]
    # Top: counter-clockwise seen from above (right_i, right_i+1, left_i+1, left_i).
    verts = R_top + L_top
    faces = [(i, i + 1, n + i + 1, n + i) for i in range(n - 1)]
    a.mesh(verts, faces, "Asphalt_Road")
    # Walls and end caps, all facing out.
    verts = L_top + L_bot + R_top + R_bot
    LT, LB, RT, RB = 0, n, 2 * n, 3 * n
    faces = [(LT + i, LT + i + 1, LB + i + 1, LB + i) for i in range(n - 1)]
    faces += [(RT + i + 1, RT + i, RB + i, RB + i + 1) for i in range(n - 1)]
    faces += [(RT, LT, LB, RB), (LT + n - 1, RT + n - 1, RB + n - 1, LB + n - 1)]
    a.mesh(verts, faces, "Concrete_Raw")
    # Barriers and edge lines along each side, only off the deck (on it, the deck's own lanes take over).
    for s_ in (1, -1):
        for i in range(n - 1):
            p0 = (pts[i][0] + s_ * lefts[i][0] * w * 0.92, pts[i][1] + s_ * lefts[i][1] * w * 0.92)
            p1 = (pts[i + 1][0] + s_ * lefts[i + 1][0] * w * 0.92, pts[i + 1][1] + s_ * lefts[i + 1][1] * w * 0.92)
            if not (_outside_deck(p0[1], 0.6) and _outside_deck(p1[1], 0.6)):
                continue
            z0, z1 = top_z[i], top_z[i + 1]
            a.tube_path([(p0[0] - ox, p0[1] - oy, z0 + 0.45), (p1[0] - ox, p1[1] - oy, z1 + 0.45)], 0.25, "Concrete_Curb", segments=6)
            e = [(pts[j][0] + s_ * lefts[j][0] * w * k - ox, pts[j][1] + s_ * lefts[j][1] * w * k - oy, top_z[j] + 0.01)
                 for j, k in ((i, 0.75), (i, 0.72), (i + 1, 0.72), (i + 1, 0.75))]
            a.mesh(e, [(0, 1, 2, 3) if s_ < 0 else (3, 2, 1, 0)], "Paint_White")
    return a


def ramp_gaps():
    """Where each ramp crosses the deck's edge: (side, x0, x1) spans with no edge barrier on the deck
    (side +1 the north edge, -1 the south edge)."""
    import CityPlan as CP
    widths = {s.name: s.width for s in CP.NS}
    gaps = []
    w = I9.RAMP_W / 2
    for ic in I9.INTERCHANGES:
        for kind in ic["ramps"]:
            pts = I9.ramp(kind, ic["x"], widths[ic["street"]])
            side = 1 if pts[0][1] > I9.Y or pts[-1][1] > I9.Y else -1
            xs = [x for x, y, _z in pts if abs(y - I9.Y) - w < I9.HALF and abs(y - I9.Y) + w > I9.HALF - 0.6]
            if xs:
                gaps.append((side, min(xs) - 3.0, max(xs) + 3.0))
    return gaps


def ramp_terminals():
    """Where each ramp meets its cross street: a dict per ramp with the street, which way the ramp
    leaves it (sx), the street's kerb line (x_kerb) and the ramp's foot (x_foot, y)."""
    import CityPlan as CP
    streets = {s.name: s for s in CP.NS}
    out = []
    for ic in I9.INTERCHANGES:
        st = streets[ic["street"]]
        for kind in ic["ramps"]:
            pts = I9.ramp(kind, ic["x"], st.width)
            foot = pts[-1] if kind.endswith("_off") else pts[0]
            sx = 1.0 if foot[0] > ic["x"] else -1.0
            out.append(dict(kind=kind, street=st, sx=sx, x_kerb=ic["x"] + sx * st.width / 2, x_foot=foot[0], y=foot[1], on=kind.endswith("_on")))
    return out


APRON_HALF = I9.RAMP_W / 2 + 0.6       # turn-in a little wider than the ramp
MEDIAN_OPEN = I9.RAMP_W / 2 + 4.5      # half length of the gap cut in a boulevard's median


def in_ramp_corridor(x, y, margin=1.0):
    """True when (x, y) lies on a ramp or within margin of its edge (nothing may stand there)."""
    import CityPlan as CP
    widths = {s.name: s.width for s in CP.NS}
    w = I9.RAMP_W / 2 + margin
    for ic in I9.INTERCHANGES:
        for kind in ic["ramps"]:
            pts = I9.ramp(kind, ic["x"], widths[ic["street"]])
            for (x0, y0, _a), (x1, y1, _b) in zip(pts[:-1], pts[1:]):
                dx, dy = x1 - x0, y1 - y0
                L2 = dx * dx + dy * dy or 1.0
                t = max(0.0, min(1.0, ((x - x0) * dx + (y - y0) * dy) / L2))
                if math.hypot(x - (x0 + t * dx), y - (y0 + t * dy)) < w:
                    return True
    return False


def ground_holes():
    """Ground to cut away at the ramps (kerbs, sidewalk, the boulevard median): (x0, x1, y0, y1)."""
    holes = []
    for t in ramp_terminals():
        xa, xb = sorted((t["x_kerb"] - t["sx"] * 0.3, t["x_foot"] + t["sx"] * 0.2))
        holes.append((xa, xb, t["y"] - APRON_HALF, t["y"] + APRON_HALF))
        st = t["street"]
        if st.median > 0:
            holes.append((st.c - st.median / 2 - 0.1, st.c + st.median / 2 + 0.1, t["y"] - MEDIAN_OPEN, t["y"] + MEDIAN_OPEN))
    return holes


def apron_mesh(Asset, name, t):
    """A turn-in from the road (kerb cut) up to the ramp's foot: asphalt sloping from road level to
    sidewalk level, white edge lines, and a turn arrow on the ramp pointing the way traffic goes."""
    a = Asset(name)
    road, foot = -0.15, 0.0
    sx = t["sx"]
    x0, x1 = t["x_kerb"] - sx * 0.6, t["x_foot"] + sx * 0.4     # into the road a little, onto the ramp a little
    h = APRON_HALF
    zs = lambda x: road + (foot - road) * max(0.0, min(1.0, (x - t["x_kerb"]) / (t["x_foot"] - t["x_kerb"]))) + 0.006
    xa, xb = (x0, x1) if sx > 0 else (x1, x0)
    za, zb = zs(xa), zs(xb)
    # top (counter-clockwise from above), sides down to below the road
    v = [(xa, -h, za), (xb, -h, zb), (xb, h, zb), (xa, h, za), (xa, -h, -0.45), (xb, -h, -0.45), (xb, h, -0.45), (xa, h, -0.45)]
    a.mesh(v, [(0, 1, 2, 3), (1, 0, 4, 5), (3, 2, 6, 7), (2, 1, 5, 6), (0, 3, 7, 4)], "Asphalt_Road")
    for yy in (-h + 0.35, h - 0.35):
        e = [(xa, yy - 0.07, za + 0.004), (xb, yy - 0.07, zb + 0.004), (xb, yy + 0.07, zb + 0.004), (xa, yy + 0.07, za + 0.004)]
        a.mesh(e, [(0, 1, 2, 3)], "Paint_White")
    # Arrow on the ramp's level start: into the ramp for on-ramps, out toward the street for exits.
    d = sx if t["on"] else -sx
    cx = t["x_foot"] + sx * 4.0
    z = 0.012
    L, W, HW, HL = 3.2, 0.3, 0.75, 1.1
    pts = [(-L / 2, -W), (L / 2 - HL, -W), (L / 2 - HL, -HW), (L / 2, 0.0), (L / 2 - HL, HW), (L / 2 - HL, W), (-L / 2, W)]
    pts = [(cx + d * px, py, z) for px, py in pts]
    a.mesh(pts, [tuple(range(len(pts))) if d > 0 else tuple(reversed(range(len(pts))))], "Paint_White")
    return a


def build(place, finish, Asset, parking_lot, blockers, mark_signal):
    # Deck in streaming-sized pieces, with piers and median lights.
    k = 0
    x = I9.X_W
    gaps = ramp_gaps()
    while x < I9.X_E - 1:
        x1 = min(I9.X_E, x + SEG)
        o = finish(deck_segment(Asset, k, x, x1, gaps))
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
    # Turn-ins from the cross streets onto every ramp (kerb cut, median opening: see ground_holes).
    for t in ramp_terminals():
        name = "I9_Apron_%s_%d" % (t["kind"], int(abs(t["x_foot"])))
        finish(apron_mesh(Asset, name, dict(t, x_kerb=t["x_kerb"] - t["x_foot"], x_foot=0.0)))
        place("SM_" + name, t["x_foot"], t["y"], 0.0, 0.0, cull=0)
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

