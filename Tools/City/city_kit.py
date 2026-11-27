"""Port Alamar building and prop typologies beyond the Las Palmas strip (Blender, bmesh).

Every builder returns (Asset, extras): the Asset follows the lowrise_kit frame (facade at
y = 0 facing -y, frontage x 0..W, depth +y, origin at the front-left corner, metres, Z up);
extras are prop placements in that same local frame: dict(mesh, x, y, z, yaw, ...), which
BuildCity.py transforms into the city.

Detail strategy (no Nanite on this Mac):
  * Glass and punched facades are one box per tower section with M_HeistCurtainWall, which
    draws mullions, spandrels, per-pane tint and blinds from metre UVs (FloorH / PanelW in the MI).
    Tower dimensions are multiples of PANEL / floor height so the pattern meets at the corners.
  * Real geometry where light catches it: slab edges, fins, piers, balconies, canopies, crowns.
    Repeated features are one box per run (one pier per column, one band per floor), not per window.
"""
import math

from blender_kit import Asset
import lowrise_kit as LK

PANEL = 1.5          # curtain-wall module (m)
OFFICE_FH = 3.6      # office floor height (Curtain_* MIs)
CONDO_FH = 3.2       # residential floor height (Curtain_Condo, Punched_* MIs)


def q(v, step=PANEL):
    return max(step, round(v / step) * step)


def extra(mesh, x, y, z=0.0, yaw=0.0, **kw):
    d = dict(mesh=mesh, x=x, y=y, z=z, yaw=yaw)
    d.update(kw)
    return d


# =========================================================================== shared pieces
def lobby_front(a, x0, x1, h, y=0.0, lit=True, depth=6.0, glass="Glass_Clear"):
    """Full-height storefront glass on the front face between x0..x1 with a lit lobby behind."""
    LK.storefront_glass(a, x0, x1, 0.15, h - 0.4, y + 0.2, glass)
    a.span(x0, x1, y, y + 0.35, h - 0.4, h, "Metal_Aluminum", bevel=0.01)          # head
    a.span(x0, x1, y, y + 0.3, 0.0, 0.15, "Metal_Aluminum", bevel=0.01)            # sill
    if lit:
        LK.lit_room(a, x0 + 0.1, x1 - 0.1, y + 0.45, y + depth, h=min(h - 0.5, 4.6))


def canopy(a, x0, x1, z, depth=3.2, mat="Metal_PanelWhite", posts=True, sign=None):
    """Entrance canopy projecting from the facade (y < 0), with a fascia and two posts."""
    a.span(x0, x1, -depth, 0.0, z, z + 0.35, mat, bevel=0.03)
    a.span(x0 + 0.3, x1 - 0.3, -depth + 0.3, -0.2, z - 0.02, z, "Light_Troffer")
    if posts:
        for x in (x0 + 0.4, x1 - 0.4):
            a.cylinder(0.12, z, loc=(x, -depth + 0.4, z / 2), material="Metal_Brushed", segments=12)
    if sign:
        w = min(x1 - x0 - 0.6, 9.0)
        a.quad(w, w / 4.0 if w / 4.0 < 0.7 else 0.7, loc=((x0 + x1) / 2, -depth - 0.005, z + 0.17), material=sign)


def roof_clutter(a, x0, x1, y0, y1, z, n=3, seed=0):
    """Mechanical units, vents and a hatch on a flat roof."""
    w, d = x1 - x0, y1 - y0
    for k in range(n):
        fx = x0 + w * (0.2 + 0.6 * ((k * 0.37 + seed * 0.13) % 1.0))
        fy = y0 + d * (0.25 + 0.5 * ((k * 0.61 + seed * 0.29) % 1.0))
        a.box((2.4, 1.6, 1.5), (fx, fy, z + 0.75), "Metal_PaintedGrey", bevel=0.04)
        a.box((2.2, 0.05, 1.1), (fx, fy - 0.82, z + 0.8), "Fabric_Grille")
        a.cylinder(0.55, 0.35, loc=(fx + 0.6, fy, z + 1.66), material="Metal_PaintedBlack", segments=16)
    a.span(x0 + w * 0.7, x0 + w * 0.7 + 1.1, y0 + d * 0.15, y0 + d * 0.15 + 1.1, z, z + 0.5, "Metal_PaintedGrey", bevel=0.02)


def parapet_ring(a, x0, x1, y0, y1, z, h, mat, t=0.3, cap="Metal_Aluminum"):
    a.span(x0, x1, y0, y0 + t, z, z + h, mat)
    a.span(x0, x1, y1 - t, y1, z, z + h, mat)
    a.span(x0, x0 + t, y0 + t, y1 - t, z, z + h, mat)
    a.span(x1 - t, x1, y0 + t, y1 - t, z, z + h, mat)
    a.span(x0 - 0.05, x1 + 0.05, y0 - 0.05, y0 + t + 0.05, z + h, z + h + 0.08, cap)
    a.span(x0 - 0.05, x1 + 0.05, y1 - t - 0.05, y1 + 0.05, z + h, z + h + 0.08, cap)
    a.span(x0 - 0.05, x0 + t + 0.05, y0 + t, y1 - t, z + h, z + h + 0.08, cap)
    a.span(x1 - t - 0.05, x1 + 0.05, y0 + t, y1 - t, z + h, z + h + 0.08, cap)


def fins(a, x0, x1, y0, y1, z0, z1, every=3.0, depth=0.35, width=0.08, mat="Metal_Fin", faces="NSEW"):
    """Vertical aluminium fins on the faces of a box section."""
    if "S" in faces or "N" in faces:
        n = int((x1 - x0) / every)
        for k in range(1, n):
            x = x0 + k * (x1 - x0) / n
            if "S" in faces:
                a.span(x - width / 2, x + width / 2, y0 - depth, y0, z0, z1, mat)
            if "N" in faces:
                a.span(x - width / 2, x + width / 2, y1, y1 + depth, z0, z1, mat)
    if "E" in faces or "W" in faces:
        n = int((y1 - y0) / every)
        for k in range(1, n):
            y = y0 + k * (y1 - y0) / n
            if "W" in faces:
                a.span(x0 - depth, x0, y - width / 2, y + width / 2, z0, z1, mat)
            if "E" in faces:
                a.span(x1, x1 + depth, y - width / 2, y + width / 2, z0, z1, mat)


def slab_bands(a, x0, x1, y0, y1, z0, z1, fh, every=1, out=0.15, mat="Metal_Fin", h=0.22):
    """Slab-edge bands (one ring per `every` floors), the strongest cue of a tower's scale."""
    k = 1
    z = z0 + fh
    while z < z1 - 0.5:
        if k % every == 0:
            a.span(x0 - out, x1 + out, y0 - out, y1 + out, z - h / 2, z + h / 2, mat)
        z += fh
        k += 1


def octagon(x0, x1, y0, y1, c):
    return [(x0 + c, y0), (x1 - c, y0), (x1, y0 + c), (x1, y1 - c), (x1 - c, y1), (x0 + c, y1), (x0, y1 - c), (x0, y0 + c)]


# =========================================================================== glass office tower
def glass_tower(name, W, D, floors, glass="Curtain_Blue", podium_floors=2, podium_mat="Curtain_Silver",
                shaft=None, setbacks=(), chamfer=0.0, crown="fins", sign=None, fin_every=3.0, band_every=1,
                lobby_sign=None, pool=False, frame="Metal_Fin"):
    """A podium filling the parcel and a shaft (possibly stepped) rising from it.

    shaft = (sx0, sx1, sy0, sy1) footprint on the podium; setbacks = [(floor, inset), ...].
    """
    a = Asset(name)
    ex = []
    fh = OFFICE_FH
    ph = podium_floors * fh
    W, D = q(W), q(D)
    # ---- podium: glass lobby on the front, the rest a curtain/screen wall
    g = min(fh * 1.5, ph - 0.2)
    a.span(0, W, 6.2, D, 0, g, podium_mat)
    a.span(0, W, 0.3, D, g, ph, podium_mat)
    lobby_front(a, 1.5, W - 1.5, g)
    a.span(0, W, -0.05, 0.3, g, ph, podium_mat)
    a.span(0, 1.5, -0.05, 6.2, 0, g, "Concrete_White")
    a.span(W - 1.5, W, -0.05, 6.2, 0, g, "Concrete_White")
    a.span(-0.1, W + 0.1, -0.1, D + 0.1, ph - 0.1, ph + 0.15, "Concrete_White")
    parapet_ring(a, 0, W, 0.0, D, ph, 1.1, "Concrete_White")
    canopy(a, W / 2 - 6, W / 2 + 6, 4.6, sign=lobby_sign)
    a.span(0, W, D - 0.3, D + 0.02, 0.3, 3.2, "Metal_Shutter")                          # loading dock doors
    # ---- shaft
    if shaft is None:
        m = q(max(3.0, min(W, D) * 0.12))
        shaft = (m, W - m, m + 1.5, D - m)
    sx0, sx1, sy0, sy1 = shaft
    sections, start, inset = [], 0, 0.0
    for fl, ins in list(setbacks) + [(floors, None)]:
        sections.append((start, fl, inset))
        start = fl
        if ins is not None:
            inset = ins
    top = ph
    for f0, f1, ins in sections:
        x0, x1, y0, y1 = sx0 + ins, sx1 - ins, sy0 + ins, sy1 - ins
        z0, z1 = ph + f0 * fh, ph + f1 * fh
        if chamfer > 0:
            a.extrude_xy(octagon(x0, x1, y0, y1, chamfer), z0, z1, glass)
        else:
            a.span(x0, x1, y0, y1, z0, z1, glass)
            fins(a, x0, x1, y0, y1, z0, z1, every=fin_every, mat=frame)
            for cx, cy in ((x0, y0), (x1, y0), (x0, y1), (x1, y1)):
                a.span(cx - 0.25, cx + 0.25, cy - 0.25, cy + 0.25, z0, z1, frame)       # corner mullions
        if band_every:
            if chamfer > 0:
                k, z = 1, z0 + fh * band_every
                while z < z1 - 0.5:
                    a.extrude_xy(octagon(x0 - 0.15, x1 + 0.15, y0 - 0.15, y1 + 0.15, chamfer + 0.06), z - 0.11, z + 0.11, frame)
                    z += fh * band_every
            else:
                slab_bands(a, x0, x1, y0, y1, z0, z1, fh, band_every, mat=frame)
        if ins:  # terrace at a setback
            a.span(x0 - ins, x1 + ins, y0 - ins, y1 + ins, z0 - 0.2, z0 + 0.05, "Concrete_White")
            parapet_ring(a, x0 - ins, x1 + ins, y0 - ins, y1 + ins, z0, 1.1, "Rail_Glass", t=0.05)
        top = z1
        last = (x0, x1, y0, y1)
    x0, x1, y0, y1 = last
    a.span(x0 + 0.3, x1 - 0.3, y0 + 0.3, y1 - 0.3, top - 0.3, top, "Roof_Membrane")
    # ---- crown
    cx, cy = (x0 + x1) / 2, (y0 + y1) / 2
    if crown == "fins":
        fins(a, x0 + 0.2, x1 - 0.2, y0 + 0.2, y1 - 0.2, top, top + 9.0, every=2.0, depth=0.5, width=0.12, mat=frame)
        a.span(x0 - 0.2, x1 + 0.2, y0 - 0.2, y1 + 0.2, top + 8.6, top + 9.2, frame)
        a.span(x0 + 0.1, x1 - 0.1, y0 + 0.1, y1 - 0.1, top + 8.3, top + 8.6, "Light_Crown")
        roof_clutter(a, x0 + 2, x1 - 2, y0 + 2, y1 - 2, top, 2, len(name))
    elif crown == "spire":
        for k, s in enumerate((0.8, 0.6, 0.4)):
            hw, hd = (x1 - x0) * s / 2, (y1 - y0) * s / 2
            a.span(cx - hw, cx + hw, cy - hd, cy + hd, top + k * 6.0, top + (k + 1) * 6.0, glass)
            a.span(cx - hw - 0.2, cx + hw + 0.2, cy - hd - 0.2, cy + hd + 0.2, top + (k + 1) * 6.0 - 0.3, top + (k + 1) * 6.0, frame)
        a.cylinder(0.5, 28.0, loc=(cx, cy, top + 18.0 + 14.0), material="Metal_Brushed", radius2=0.06, segments=12)
        a.sphere(0.35, loc=(cx, cy, top + 46.2), material="Light_Crown", segments=10, rings=6)
    elif crown == "helipad":
        parapet_ring(a, x0, x1, y0, y1, top, 1.4, frame, t=0.25)
        r = min(x1 - x0, y1 - y0) * 0.38
        a.cylinder(r, 0.4, loc=(cx, cy, top + 1.6), material="Concrete_White", segments=32)
        a.cylinder(r - 0.3, 0.02, loc=(cx, cy, top + 1.81), material="Paint_Yellow", segments=32)
        a.cylinder(r - 0.6, 0.02, loc=(cx, cy, top + 1.82), material="Concrete_White", segments=32)
        for dx in (-2.0, 2.0):
            a.span(cx + dx - 0.4, cx + dx + 0.4, cy - 3.0, cy + 3.0, top + 1.83, top + 1.85, "Paint_White")
        a.span(cx - 2.0, cx + 2.0, cy - 0.4, cy + 0.4, top + 1.83, top + 1.85, "Paint_White")
        for k in range(8):
            ang = k * math.pi / 4
            a.cylinder(0.12, 0.15, loc=(cx + math.cos(ang) * (r - 0.2), cy + math.sin(ang) * (r - 0.2), top + 1.88), material="Light_Crown", segments=8)
    elif crown == "sign":
        # Lit crown with the owner's name on two faces (Calusa Trust, Varga).
        h = 12.0
        a.span(x0 + 0.5, x1 - 0.5, y0 + 0.5, y1 - 0.5, top, top + h, glass)
        fins(a, x0, x1, y0, y1, top, top + h, every=1.5, depth=0.45, width=0.1, mat=frame)
        a.span(x0 - 0.3, x1 + 0.3, y0 - 0.3, y1 + 0.3, top + h, top + h + 0.6, frame)
        a.span(x0 - 0.1, x1 + 0.1, y0 - 0.1, y1 + 0.1, top - 0.6, top, "Light_Crown")
        if sign:
            sw = min(x1 - x0 - 2.0, 24.0)
            a.box((sw + 0.4, 0.3, sw / 4 + 0.4), (cx, y0 - 0.75, top + h / 2), "Metal_PaintedBlack", bevel=0.05)
            a.quad(sw, sw / 4, loc=(cx, y0 - 0.91, top + h / 2), material=sign)
            a.box((sw + 0.4, 0.3, sw / 4 + 0.4), (cx, y1 + 0.75, top + h / 2), "Metal_PaintedBlack", bevel=0.05)
            a.quad(sw, sw / 4, loc=(cx, y1 + 0.91, top + h / 2), rot=(0, 0, 180), material=sign)
    else:  # "screen": louvred mechanical screen
        a.span(x0 + 1, x1 - 1, y0 + 1, y1 - 1, top, top + 4.5, "Metal_Shutter")
        roof_clutter(a, x0 + 2, x1 - 2, y0 + 2, y1 - 2, top + 4.5, 2, len(name))
    # ---- podium roof: terrace planting or a pool deck
    if pool:
        pool_deck(a, ex, (sx1 + 1.5, W - 2.0, 2.5, D - 2.5) if W - sx1 > 12 else (2.5, W - 2.5, 2.5, sy0 - 1.0), ph)
    else:
        for x in (3.0, W - 3.0):
            ex.append(extra("SM_CrotonPlanter", x, 3.0, ph, 0))
    return a, ex


def pool_deck(a, ex, rect, z):
    """Hotel/condo pool deck on a podium roof: pavers, the pool, loungers, umbrellas, palms."""
    x0, x1, y0, y1 = rect
    if x1 - x0 < 6 or y1 - y0 < 6:
        return
    a.span(x0, x1, y0, y1, z + 0.15, z + 0.3, "Pavers")
    pw, pd = (x1 - x0) * 0.55, (y1 - y0) * 0.45
    cx, cy = (x0 + x1) / 2, (y0 + y1) / 2
    a.span(cx - pw / 2 - 0.4, cx + pw / 2 + 0.4, cy - pd / 2 - 0.4, cy + pd / 2 + 0.4, z + 0.3, z + 0.42, "Concrete_White")
    a.span(cx - pw / 2, cx + pw / 2, cy - pd / 2, cy + pd / 2, z + 0.3, z + 0.43, "Pool_Water")
    n = min(5, max(2, int(pw / 2.6)))
    for k in range(n):
        x = cx - pw / 2 + (k + 0.5) * pw / n
        for side in (-1, 1):
            y = cy + side * (pd / 2 + 1.6)
            if y0 + 1.0 < y < y1 - 1.0:
                ex.append(extra("SM_Lounger", x, y, z + 0.3, 90 if side < 0 else -90))
    for x in (x0 + 1.5, x1 - 1.5):
        ex.append(extra("SM_PalmTree_Short", x, y0 + 1.5, z + 0.3, x * 31))
        ex.append(extra("SM_PalmTree_Short", x, y1 - 1.5, z + 0.3, x * 17))
    ex.append(extra("SM_Umbrella", x0 + 2.5, cy, z + 0.3, 0))
    ex.append(extra("SM_Umbrella", x1 - 2.5, cy, z + 0.3, 40))


# =========================================================================== Miami condo tower
def condo_tower(name, W, D, floors, glass="Curtain_Condo", podium_floors=3, wave=True, crown="pergola",
                rail="Rail_Glass", slab="Concrete_White", lobby_sign=None, pool=True, shaft=None, side_balconies=False):
    """Residential tower with continuous balconies on the long faces (wavy slab edges, glass rails)."""
    a = Asset(name)
    ex = []
    fh = CONDO_FH
    ph = podium_floors * fh
    W, D = q(W), q(D)
    a.span(0, W, 6.2, D, 0, 5.4, "Curtain_Silver")
    a.span(0, W, 0.3, D, 5.4, ph, "Curtain_Silver")
    lobby_front(a, 2.0, W - 2.0, 5.4)
    a.span(0, W, -0.05, 0.3, 5.4, ph, "Metal_Shutter")                                   # garage screen
    for k in range(int(W / 3)):
        a.span(1.0 + k * 3.0, 1.15 + k * 3.0, -0.35, -0.05, 5.4, ph, "Metal_Fin")
    a.span(0, 2.0, -0.05, 6.2, 0, 5.4, slab)
    a.span(W - 2.0, W, -0.05, 6.2, 0, 5.4, slab)
    a.span(-0.1, W + 0.1, -0.1, D + 0.1, ph - 0.1, ph + 0.15, slab)
    parapet_ring(a, 0, W, 0, D, ph, 1.1, slab)
    canopy(a, W / 2 - 5, W / 2 + 5, 4.4, mat="Concrete_White", sign=lobby_sign)
    if shaft is None:
        m = q(4.5)
        shaft = (m, W - m, m + 3.0, D - m)
    x0, x1, y0, y1 = shaft
    z0, z1 = ph, ph + floors * fh
    a.span(x0, x1, y0, y1, z0, z1, glass)
    for cx in (x0, x1):
        a.span(cx - 0.4, cx + 0.4, y0 - 0.1, y1 + 0.1, z0, z1, slab)                      # end walls
    long_x = (x1 - x0) >= (y1 - y0)
    if not long_x:
        side_balconies = True
    for k in range(floors):
        z = z0 + k * fh
        dep = 2.0 + (0.9 * math.sin(k * 0.45) if wave else 0.0)
        if long_x:
            for y_face, s in ((y0, -1), (y1, 1)):
                yy0, yy1 = (y_face - dep, y_face) if s < 0 else (y_face, y_face + dep)
                a.span(x0 + 0.4, x1 - 0.4, yy0, yy1, z - 0.12, z + 0.12, slab)
                yr = yy0 if s < 0 else yy1 - 0.04
                a.span(x0 + 0.5, x1 - 0.5, yr, yr + 0.04, z + 0.12, z + 1.12, rail)
                a.span(x0 + 0.5, x1 - 0.5, yr - 0.02, yr + 0.06, z + 1.12, z + 1.18, "Metal_Aluminum")
                # balcony dividers every other module
                for j in range(1, int((x1 - x0) / 9.0)):
                    xd = x0 + j * (x1 - x0) / int((x1 - x0) / 9.0)
                    a.span(xd - 0.08, xd + 0.08, min(yy0, yy1), max(yy0, yy1), z + 0.12, z + fh - 0.12, "Rail_Glass")
        if side_balconies:
            for x_face, s in ((x0, -1), (x1, 1)):
                xx0, xx1 = (x_face - 1.6, x_face - 0.4) if s < 0 else (x_face + 0.4, x_face + 1.6)
                a.span(xx0, xx1, y0 + 1.0, y1 - 1.0, z - 0.12, z + 0.12, slab)
    top = z1
    a.span(x0 - 0.5, x1 + 0.5, y0 - 2.5, y1 + 2.5, top - 0.1, top + 0.3, slab)
    if crown == "pergola":
        a.span(x0 + 1.5, x1 - 1.5, y0 + 1.0, y1 - 1.0, top + 0.3, top + 4.0, glass)
        for k in range(int((x1 - x0) / 1.2)):
            x = x0 + 0.5 + k * 1.2
            a.span(x - 0.08, x + 0.08, y0 - 2.0, y1 + 2.0, top + 5.4, top + 5.8, slab)
        a.span(x0 - 0.2, x1 + 0.2, y0 - 2.2, y0 - 1.8, top + 0.3, top + 5.8, slab)
        a.span(x0 - 0.2, x1 + 0.2, y1 + 1.8, y1 + 2.2, top + 0.3, top + 5.8, slab)
        a.span(x0 + 0.5, x1 - 0.5, y0 - 1.9, y0 - 1.7, top + 4.9, top + 5.1, "Light_Crown")
    else:
        a.span(x0 + 2, x1 - 2, y0 + 2, y1 - 2, top + 0.3, top + 5.0, "Metal_Shutter")
    if pool:
        pool_deck(a, ex, (2.5, W - 2.5, y1 + 3.0, D - 2.5) if D - y1 > 10 else (2.5, x0 - 1.0, 3.0, D - 3.0), ph)
    return a, ex


# =========================================================================== precast office mid-rise
def office_grid(name, W, D, floors, wall="Concrete_White", glass="Curtain_Bronze", pier_every=3.0, ground="store",
                sign=None, cornice=True, roof=True):
    """Mid-rise office with a real precast grid: one pier per column, one spandrel per floor."""
    a = Asset(name)
    ex = []
    fh = OFFICE_FH
    W, D = q(W), q(D)
    g = fh * 1.25
    top = g + (floors - 1) * fh
    a.span(0.4, W - 0.4, 0.4, D - 0.4, g, top, glass)
    a.span(0.4, W - 0.4, 6.2, D - 0.4, 0, g, wall)
    a.span(0.4, 1.5, 0.4, 6.2, 0, g, wall)
    a.span(W - 1.5, W - 0.4, 0.4, 6.2, 0, g, wall)
    lobby_front(a, 1.5, W - 1.5, g - 0.3, y=0.0)
    if ground == "store":
        for k in range(1, int((W - 3) / 6.0)):
            x = 1.5 + k * (W - 3) / int((W - 3) / 6.0)
            a.span(x - 0.3, x + 0.3, -0.1, 0.4, 0, g, wall)
    for face in "SNEW":
        L = W if face in "SN" else D
        n = max(2, int(L / pier_every))
        for k in range(n + 1):
            t = 0.0 + k * L / n
            if face == "S":
                a.span(t - 0.35, t + 0.35, -0.05, 0.45, g, top, wall)
            elif face == "N":
                a.span(t - 0.35, t + 0.35, D - 0.45, D + 0.05, 0, top, wall)
            elif face == "W":
                a.span(-0.05, 0.45, t - 0.35, t + 0.35, 0, top, wall)
            else:
                a.span(W - 0.45, W + 0.05, t - 0.35, t + 0.35, 0, top, wall)
    for k in range(floors):
        z = g + k * fh
        a.span(-0.1, W + 0.1, -0.1, D + 0.1, z - 0.55, z + 0.55, wall)
    if cornice:
        a.span(-0.3, W + 0.3, -0.3, D + 0.3, top - 0.1, top + 0.5, wall, bevel=0.04)
    parapet_ring(a, 0, W, 0, D, top + 0.5, 0.8, wall)
    a.span(0.5, W - 0.5, 0.5, D - 0.5, top + 0.2, top + 0.35, "Roof_Membrane")
    if roof:
        roof_clutter(a, 2, W - 2, 2, D - 2, top + 0.35, 3, len(name))
    canopy(a, W / 2 - 4, W / 2 + 4, g - 0.8, depth=2.4, sign=sign)
    return a, ex


# =========================================================================== art deco hotel (Gulf Strand style)
def deco_hotel(name, W, D, floors=3, wall="Stucco_White", trim="Stucco_Teal", sign=None, corner=False, porch=True):
    """Three- or four-storey deco hotel: symmetrical facade, eyebrow ledges, a central pylon
    with the hotel's neon name, racing-stripe bands, porthole windows and a terrace."""
    a = Asset(name)
    ex = []
    fh = 3.3
    top = fh * floors + 0.6
    T = 0.3
    # Facade with window holes per floor (three bays either side of the pylon).
    holes = []
    nwin = max(2, int((W - 6.0) / 4.0))
    side_w = (W - 5.0) / 2
    for f in range(floors):
        z0 = f * fh
        row = []
        for s in (0, 1):
            for k in range(nwin // 2):
                bx0 = (0.6 if s == 0 else W / 2 + 2.5) + k * (side_w - 0.6) / (nwin // 2)
                bx1 = bx0 + (side_w - 0.6) / (nwin // 2) - 0.8
                row.append((bx0, bx1, 0.4, 2.9) if f == 0 else (bx0, bx1, z0 + 0.9, z0 + 2.5))
        if f == 0:
            row.append((W / 2 - 1.4, W / 2 + 1.4, 0.0, 2.9))                              # entrance
        LK.facade_wall(a, 0, W, z0, (f + 1) * fh if f < floors - 1 else top, row, wall)
        holes += row
    for hx0, hx1, hz0, hz1 in holes:
        a.span(hx0, hx1, T * 0.6, T * 0.7, hz0, hz1, "Glass_Window" if hz0 > 0.1 else "Glass_Storefront")
        a.span(hx0 - 0.25, hx1 + 0.25, -0.75, 0.0, hz1 + 0.05, hz1 + 0.17, trim)        # eyebrow
        if hz0 > 0.1:
            a.span(hx0, hx1, T * 0.55, T * 0.6, (hz0 + hz1) / 2 - 0.03, (hz0 + hz1) / 2 + 0.03, "Paint_Trim")
    LK.lit_room(a, 0.4, W - 0.4, T + 0.05, T + 4.0, h=2.9)
    # Body, roof, side windows (portholes and punched windows read from the street).
    a.span(0, T, T, D, 0, top, wall)
    a.span(W - T, W, T, D, 0, top, wall)
    a.span(T, W - T, D - T, D, 0, top, wall)
    a.span(T, W - T, T, D - T, top - 0.8, top - 0.5, "Roof_Membrane")
    for f in range(1, floors):
        for k in range(int((D - 4) / 4.0)):
            y = 2.5 + k * 4.0
            a.cylinder(0.42, 0.06, loc=(-0.02, y + 1.0, f * fh + 1.7), material="Glass_Window", rot=(0, 90, 0), segments=20)
            a.torus(0.44, 0.06, loc=(-0.05, y + 1.0, f * fh + 1.7), material=trim, rot=(0, 90, 0), seg=20, ring=6)
            a.cylinder(0.42, 0.06, loc=(W + 0.02, y + 1.0, f * fh + 1.7), material="Glass_Window", rot=(0, 90, 0), segments=20)
    # Racing stripes along the parapet and the pylon with the name.
    for k in range(3):
        a.span(-0.03, W + 0.03, -0.03, T, top - 0.45 - k * 0.22, top - 0.37 - k * 0.22, trim)
    a.span(W / 2 - 2.0, W / 2 + 2.0, -0.6, T, 3.2, top + 4.5, wall, bevel=0.05)
    for k in range(5):
        a.span(W / 2 - 2.05 + k * 1.0, W / 2 - 1.95 + k * 1.0, -0.65, -0.55, 3.2, top + 4.3, trim)
    a.span(W / 2 - 2.3, W / 2 + 2.3, -0.8, T, top + 4.4, top + 4.8, trim, bevel=0.03)
    if sign:
        a.box((4.2, 0.12, 1.15), (W / 2, -0.68, top + 3.4), "Metal_PaintedBlack", bevel=0.02)
        a.quad(4.0, 1.0, loc=(W / 2, -0.745, top + 3.4), material=sign)
    if corner:
        a.cylinder(2.2, top, loc=(W - 1.6, 1.6, top / 2), material=wall, segments=24)
        for k in range(floors):
            a.torus(2.25, 0.08, loc=(W - 1.6, 1.6, k * fh + 3.1), material=trim, seg=24, ring=6)
    if porch:
        a.span(0.5, W - 0.5, -3.0, 0.0, -0.05, 0.35, "Pavers")
        a.span(0.5, W / 2 - 1.8, -3.0, -2.8, 0.35, 0.85, wall)
        a.span(W / 2 + 1.8, W - 0.5, -3.0, -2.8, 0.35, 0.85, wall)
        for x in (W * 0.22, W * 0.78):
            ex.append(extra("SM_CafeTable", x, -1.6, 0.35, x * 13))
    return a, ex


# =========================================================================== MiMo slab hotel
def mimo_hotel(name, W, D, floors=11, wall="Punched_White", accent="Stucco_Teal", sign=None):
    """Mid-century slab hotel: continuous balconies with angled sun fins, a cheese-hole screen
    on the end walls, a boomerang canopy, and the name in script on a rooftop frame."""
    a = Asset(name)
    ex = []
    fh = CONDO_FH
    W, D = q(W), q(D, 0.5)
    sd = min(D, 16.0)                       # slab depth
    y0 = D - sd - 2.0
    g = 5.0
    top = g + floors * fh
    a.span(0, W, y0, y0 + sd, g, top, wall)
    lobby_front(a, 2.0, W - 2.0, g - 0.2, y=y0)
    a.span(0, 2.0, y0, y0 + sd, 0, g, "Concrete_White")
    a.span(W - 2.0, W, y0, y0 + sd, 0, g, "Concrete_White")
    a.span(2.0, W - 2.0, y0 + 6.0, y0 + sd, 0, g, "Concrete_White")
    for k in range(floors):
        z = g + k * fh
        a.span(0.6, W - 0.6, y0 - 1.8, y0, z - 0.12, z + 0.14, "Concrete_White")
        a.span(0.6, W - 0.6, y0 - 1.8, y0 - 1.62, z + 0.14, z + 1.05, "Concrete_White")
    n = int(W / 3.0)
    for k in range(n + 1):
        x = 0.6 + k * (W - 1.2) / n
        a.box((0.12, 1.9, top - g), (x, y0 - 0.95, (g + top) / 2), "Concrete_White", rot=(0, 0, 28))
    for xs in (0.0, W):
        a.span(xs - 0.3, xs + 0.3, y0 - 2.0, y0 + sd + 0.3, g, top + 1.2, accent)
        a.quad(sd - 1.0, top - g - 1.0, loc=(xs + (-0.31 if xs == 0 else 0.31), y0 + sd / 2 - 0.85, (g + top) / 2),
               rot=(0, 0, -90 if xs == 0 else 90), material="Screen_CheeseHole", lift=0.0)
    a.span(0, W, y0, y0 + sd, top, top + 0.5, "Concrete_White")
    # Boomerang canopy on two raked pylons.
    pts = []
    for k in range(13):
        t = k / 12
        pts.append((W / 2 - 9 + 18 * t, y0 - 2.0 - 5.0 * math.sin(t * math.pi) ** 0.8))
    pts += [(W / 2 + 9, y0 - 0.5), (W / 2 - 9, y0 - 0.5)]
    a.extrude_xy(list(reversed(pts)), 3.9, 4.25, "Concrete_White")
    for x in (W / 2 - 3.5, W / 2 + 3.5):
        a.box((0.35, 0.35, 4.3), (x, y0 - 5.0, 2.0), accent, rot=(0, 12 if x < W / 2 else -12, 0), bevel=0.04)
    if sign:
        sw = min(W * 0.45, 22.0)
        for x in (W / 2 - sw / 2, W / 2 + sw / 2):
            a.span(x - 0.1, x + 0.1, y0 + 2.0, y0 + 2.2, top + 0.5, top + sw / 4 + 1.5, "Metal_PaintedGrey")
        a.quad(sw, sw / 4, loc=(W / 2, y0 + 1.95, top + 1.0 + sw / 8), material=sign, lift=0.0)
    pool_deck(a, ex, (2.0, W - 2.0, 1.0, max(1.0, y0 - 7.5)), -0.3)
    return a, ex


# =========================================================================== parking garage
def garage(name, W, D, decks=6, wall="Concrete_Raw", sign="Sign_Parking", cars=True):
    """Open-deck parking garage with a stair/elevator tower and rooftop lights."""
    a = Asset(name)
    ex = []
    W, D = q(W, 0.5), q(D, 0.5)
    h = 3.15
    for k in range(decks + 1):
        z = k * h
        a.span(0, W, 0, D, z - 0.3, z, wall if k else "Concrete_Floor")
        if k:
            for (x0, x1, y0, y1) in ((0, W, 0, 0.2), (0, W, D - 0.2, D), (0, 0.2, 0.2, D - 0.2), (W - 0.2, W, 0.2, D - 0.2)):
                a.span(x0, x1, y0, y1, z, z + 1.05, wall)
            a.span(-0.05, W + 0.05, -0.05, 0.25, z + 0.35, z + 0.42, "Paint_Blue" if k % 2 else "Paint_White")
    nx, ny = max(2, int(W / 8.6)), max(2, int(D / 8.6))
    for i in range(nx + 1):
        for j in (0, ny):
            x = 0.3 + i * (W - 0.6) / nx
            y = 0.3 + j * (D - 0.6) / ny
            a.span(x - 0.3, x + 0.3, y - 0.3, y + 0.3, 0, decks * h, wall)
    for j in range(1, ny):
        for i in (0, nx):
            x = 0.3 + i * (W - 0.6) / nx
            y = 0.3 + j * (D - 0.6) / ny
            a.span(x - 0.3, x + 0.3, y - 0.3, y + 0.3, 0, decks * h, wall)
    for i in range(1, nx):  # interior row of columns down the middle
        x = 0.3 + i * (W - 0.6) / nx
        a.span(x - 0.3, x + 0.3, D / 2 - 0.3, D / 2 + 0.3, 0, decks * h, wall)
    # Ramp core seen through the openings.
    for k in range(decks):
        a.box((W * 0.35, 6.0, 0.25), (W * 0.62, D / 2 + 4.0, k * h + h / 2), wall, rot=(0, -math.degrees(math.atan2(h, W * 0.35)), 0))
    # Stair and elevator tower at the front-left corner.
    a.span(-0.5, 6.0, -0.5, 6.5, 0, decks * h + 4.0, wall)
    a.span(0.5, 5.0, -0.52, -0.5, 1.0, decks * h + 3.0, "Curtain_Silver")
    a.span(-0.8, 6.3, -0.8, 6.8, decks * h + 4.0, decks * h + 4.4, "Metal_Aluminum")
    if sign:
        a.box((4.2, 0.15, 1.1), (3.0, -0.6, decks * h + 1.6), "Metal_PaintedBlack", bevel=0.02)
        a.quad(4.0, 1.0, loc=(3.0, -0.68, decks * h + 1.6), material=sign)
    a.span(W / 2 - 4, W / 2 + 4, -0.3, 0.0, 0, 3.0, "Metal_PaintedBlack")             # entry opening header
    for x in (W * 0.3, W * 0.7):
        ex.append(extra("SM_StreetLight", x, D * 0.5, decks * h, 0, cull=300))
    if cars:
        import random
        r = random.Random(len(name) * 7 + int(W))
        for k in (0, decks):   # cars show on the ground deck and the roof; middle decks read as shadow
            for s in range(int(W / 2.7) - 3):
                if r.random() < (0.35 if k < decks else 0.3):
                    x = 4.0 + s * 2.7
                    if x > W - 3.0:
                        continue
                    for yy, yaw in ((3.0, 90), (D - 3.0, -90)):
                        if r.random() < 0.6:
                            ex.append(extra("SM_Car_%s" % r.choice(["Sedan", "SUV", "Compact", "Pickup"]), x, yy, k * h, yaw + r.uniform(-3, 3),
                                            paint=r.random(), cull=150))
    return a, ex


# =========================================================================== civic / Mediterranean revival
def arch_row(a, x0, x1, n, h_spring, depth, wall, trim, z0=0.0):
    """Front arcade: n open arches across x0..x1 with a walkway behind. Returns the arcade top."""
    w = (x1 - x0) / n
    top = z0 + h_spring + (w - 1.0) / 2 + 0.6
    for k in range(n):
        ax0, ax1 = x0 + k * w + 0.5, x0 + (k + 1) * w - 0.5
        a.span(x0 + k * w, ax0, 0, 0.6, z0, top, wall)
        LK.arch_spandrel(a, ax0, ax1, z0 + h_spring, top, wall)
    a.span(x1 - 0.5, x1, 0, 0.6, z0, top, wall)
    a.span(x0, x1, 0.6, depth, top - 0.5, top - 0.3, "Paint_Wall")
    a.span(x0, x1, -0.05, 0.62, top - 0.05, top + 0.25, trim, bevel=0.02)
    return top


def punched_floors(a, x0, x1, z0, fh, floors, n, wall, trim, y=0.0, ww=1.5, wz=(1.0, 3.0)):
    """Real punched windows on a front wall, one facade_wall per floor."""
    for f in range(floors):
        zf = z0 + f * fh
        holes = []
        for k in range(n):
            cx = x0 + (k + 0.5) * (x1 - x0) / n
            holes.append((cx - ww / 2, cx + ww / 2, zf + wz[0], zf + wz[1]))
        LK.facade_wall(a, x0, x1, zf, zf + fh, holes, wall)
        for hx0, hx1, hz0, hz1 in holes:
            a.span(hx0, hx1, 0.18, 0.22, hz0, hz1, "Glass_Window")
            a.span(hx0 - 0.15, hx1 + 0.15, -0.12, 0.3, hz0 - 0.15, hz0, trim, bevel=0.01)
            a.span(hx0 - 0.15, hx1 + 0.15, -0.08, 0.3, hz1, hz1 + 0.25, trim, bevel=0.01)


def city_hall(name, W, D, plaza=18.0):
    """Port Alamar City Hall (1926, restored after Delphine): coral stone, a front arcade, tile hip
    roof and a clock tower with a cupola. Facade at y = 0; the plaza is drawn at y = -plaza..0,
    so BuildCity places the origin `plaza` metres into the block."""
    a = Asset(name)
    ex = []
    wall, trim = "Stucco_Sand", "Stucco_White"
    bw, bd = min(W - 4, 64.0), min(D - plaza - 2, 34.0)
    bx0 = (W - bw) / 2
    g = arch_row(a, bx0, bx0 + bw, 9, 2.8, 3.2, wall, trim)
    a.span(bx0, bx0 + bw, 3.2, 3.5, 0, g, "Paint_Wall")
    LK.storefront_glass(a, bx0 + 3, bx0 + bw - 3, 0.3, 4.0, 3.3, "Glass_Storefront")
    fh = 3.8
    punched_floors(a, bx0, bx0 + bw, g + 0.25, fh, 3, 12, wall, trim)
    top = g + 0.25 + 3 * fh
    a.span(bx0, bx0 + 0.3, 0.3, bd, 0, top, wall)
    a.span(bx0 + bw - 0.3, bx0 + bw, 0.3, bd, 0, top, wall)
    a.span(bx0, bx0 + bw, bd - 0.3, bd, 0, top, wall)
    for y in (bd * 0.3, bd * 0.6):
        for x, s in ((bx0 - 0.01, -1), (bx0 + bw + 0.01, 1)):
            for f in range(3):
                z = g + 0.25 + f * fh + 1.0
                a.span(x - 0.02, x + 0.02, y - 0.75, y + 0.75, z, z + 2.0, "Glass_Window")
    a.span(bx0 - 0.3, bx0 + bw + 0.3, -0.35, bd + 0.3, top, top + 0.6, trim, bevel=0.04)
    a.hip_roof(bx0, bx0 + bw, 0, bd, top + 0.6, 5.5, "Tile_Barrel", overhang=0.8)
    # Clock tower at the centre of the front, with the main door at its foot.
    tw = 11.0
    tx0 = bx0 + bw / 2 - tw / 2
    ty0 = -0.6
    a.span(tx0, tx0 + tw, ty0, ty0 + tw, 0, 34.0, wall)
    a.span(tx0 + 3.0, tx0 + tw - 3.0, ty0 - 0.03, ty0, 0, 4.2, "Wood_Door")
    a.span(tx0 + 2.6, tx0 + tw - 2.6, ty0 - 0.2, ty0, 4.2, 4.6, trim)
    for z in (top + 0.6, 26.0):
        a.span(tx0 - 0.4, tx0 + tw + 0.4, ty0 - 0.4, ty0 + tw + 0.4, z, z + 0.6, trim, bevel=0.04)
    for k in range(3):
        a.span(tx0 + 2.0 + k * 2.7, tx0 + 3.4 + k * 2.7, ty0 - 0.03, ty0, top + 2.0, 25.0, "Glass_Window")
    cx, cy = tx0 + tw / 2, ty0 + tw / 2
    for side in range(4):  # clock faces
        ang = side * 90
        off = tw / 2 + 0.05
        loc = (cx + off * math.sin(math.radians(ang)), cy - off * math.cos(math.radians(ang)), 30.0)
        a.cylinder(2.2, 0.2, loc=loc, material="Plastic_White", rot=(90, 0, ang), segments=32)
        a.torus(2.25, 0.15, loc=loc, material="Metal_PaintedBlack", rot=(90, 0, ang), seg=32, ring=6)
    # Belvedere: four corner piers around a dark open room, then the drum, dome and lantern.
    for px in (tx0 + 1.5, tx0 + tw - 1.5):
        for py in (ty0 + 1.5, ty0 + tw - 1.5):
            a.span(px - 1.0, px + 1.0, py - 1.0, py + 1.0, 34.0, 41.0, wall)
    a.span(tx0 + 2.4, tx0 + tw - 2.4, ty0 + 2.4, ty0 + tw - 2.4, 34.0, 41.0, "Plastic_Black")
    a.span(tx0 + 0.2, tx0 + tw - 0.2, ty0 + 0.2, ty0 + tw - 0.2, 41.0, 41.6, trim, bevel=0.03)
    a.cylinder(3.4, 3.0, loc=(cx, cy, 43.1), material=wall, segments=8)
    a.sphere(3.4, loc=(cx, cy, 44.6), material="Tile_Barrel", scale=(1, 1, 0.9), segments=16, rings=8)
    a.cylinder(0.6, 3.0, loc=(cx, cy, 49.0), material=trim, segments=8)
    a.cylinder(0.05, 4.0, loc=(cx, cy, 52.0), material="Metal_Brushed", segments=6)
    # The plaza: pavers, a fountain, flagpoles, royal palms, benches and the name stone.
    a.span(1.0, W - 1.0, -plaza, 0.0, -0.05, 0.03, "Pavers")
    fx, fy = W / 2, -plaza * 0.5
    a.cylinder(5.0, 0.6, loc=(fx, fy, 0.3), material="Stucco_White", segments=40)
    a.cylinder(4.6, 0.62, loc=(fx, fy, 0.32), material="Pool_Water", segments=40)
    a.cylinder(1.0, 2.4, loc=(fx, fy, 1.2), material="Stucco_White", segments=16)
    a.cylinder(1.8, 0.3, loc=(fx, fy, 2.4), material="Stucco_White", segments=24)
    for x in (W / 2 - 12, W / 2 - 9, W / 2 + 9, W / 2 + 12):
        a.cylinder(0.12, 14.0, loc=(x, -2.2, 7.0), material="Metal_Brushed", segments=10)
    for x in (5.0, W - 5.0, W / 2 - 18, W / 2 + 18):
        ex.append(extra("SM_RoyalPalm", x, -plaza * 0.55, 0.0, x * 7))
    for x in (W / 2 - 8, W / 2 + 8):
        ex.append(extra("SM_Bench", x, -plaza * 0.8, 0.0, 0))
    a.box((6.0, 0.6, 1.4), (W / 2 - 16.0, -plaza + 2.0, 0.7), "Stucco_White", bevel=0.05)
    a.quad(5.2, 1.0, loc=(W / 2 - 16.0, -plaza + 1.69, 0.75), material="Sign_CityHall")
    return a, ex


def alcazar_hotel(name, W, D):
    """Hotel Alcazar: a 1925 Mediterranean-revival hotel; a 15-storey block with a tiered tower,
    a belvedere and a cupola (the skyline's oldest landmark)."""
    a = Asset(name)
    ex = []
    wall, trim = "Punched_Cream", "Stucco_White"
    bw, bd = q(min(W - 6, 54.0)), q(min(D - 8, 34.0))
    bx0, by0 = (W - bw) / 2, 4.0
    fh = CONDO_FH
    base = arch_row(a, bx0, bx0 + bw, 9, 3.0, 3.6, "Stucco_Cream", trim, 0.0) + 0.3
    a.span(bx0, bx0 + bw, 3.6, 3.9, 0, base, "Paint_Wall")
    LK.storefront_glass(a, bx0 + 2, bx0 + bw - 2, 0.3, 4.6, 3.7, "Glass_Clear")
    LK.lit_room(a, bx0 + 2, bx0 + bw - 2, 4.0, 9.0, h=5.0)
    tiers = [(bx0, bx0 + bw, by0, by0 + bd, base, base + 10 * fh),
             (bx0 + 9, bx0 + bw - 9, by0 + 6, by0 + bd - 6, base + 10 * fh, base + 15 * fh)]
    for x0, x1, y0, y1, z0, z1 in tiers:
        a.span(x0, x1, y0, y1, z0, z1, wall)
        a.span(x0 - 0.4, x1 + 0.4, y0 - 0.4, y1 + 0.4, z1, z1 + 0.6, trim, bevel=0.05)
        a.span(x0 - 0.2, x1 + 0.2, y0 - 0.2, y1 + 0.2, z0 + fh * 2 - 0.2, z0 + fh * 2, trim)
        a.hip_roof(x0, x1, y0, y1, z1 + 0.6, 2.6, "Tile_Barrel", overhang=0.5)
    a.span(bx0, bx0 + bw, 0, by0, base - 0.3, base, "Stucco_Cream")
    a.span(bx0, bx0 + bw, 9.0, by0 + bd, 0, base, "Stucco_Cream")
    for x0_ in (bx0, bx0 + bw - 0.3):
        a.span(x0_, x0_ + 0.3, 0.6, 9.0, 0, base, "Stucco_Cream")
    # The tower: 14 m square to 78 m, belvedere, octagonal drum, dome, lantern.
    tw = 13.5
    tx0, ty0 = bx0 + bw / 2 - tw / 2, by0 + bd / 2 - tw / 2
    z = base + 15 * fh
    a.span(tx0, tx0 + tw, ty0, ty0 + tw, z, 76.0, wall)
    a.span(tx0 - 0.5, tx0 + tw + 0.5, ty0 - 0.5, ty0 + tw + 0.5, 76.0, 76.8, trim, bevel=0.05)
    bz = 76.8
    for k in range(4):  # belvedere corner piers
        cx = tx0 + (1.0 if k % 2 == 0 else tw - 1.0)
        cy = ty0 + (1.0 if k < 2 else tw - 1.0)
        a.span(cx - 1.0, cx + 1.0, cy - 1.0, cy + 1.0, bz, bz + 7.0, "Stucco_Cream")
    a.span(tx0 + 2, tx0 + tw - 2, ty0 + 2, ty0 + tw - 2, bz, bz + 7.0, "Plastic_Black")
    a.span(tx0 - 0.3, tx0 + tw + 0.3, ty0 - 0.3, ty0 + tw + 0.3, bz + 7.0, bz + 7.8, trim, bevel=0.05)
    a.cylinder(5.0, 5.0, loc=(tx0 + tw / 2, ty0 + tw / 2, bz + 10.3), material="Stucco_Cream", segments=8)
    a.sphere(5.0, loc=(tx0 + tw / 2, ty0 + tw / 2, bz + 12.8), material="Tile_Barrel", scale=(1, 1, 0.85), segments=16, rings=8)
    a.cylinder(1.0, 3.2, loc=(tx0 + tw / 2, ty0 + tw / 2, bz + 18.5), material="Stucco_White", segments=8)
    a.cylinder(0.08, 5.0, loc=(tx0 + tw / 2, ty0 + tw / 2, bz + 22.5), material="Metal_Brushed", segments=6)
    canopy(a, W / 2 - 5, W / 2 + 5, 4.6, depth=4.0, mat="Metal_PaintedBlack", sign="Sign_Alcazar")
    for x in (bx0 + 3, bx0 + bw - 3):
        ex.append(extra("SM_RoyalPalm", x, -2.0, 0.0, x * 5))
    return a, ex


# =========================================================================== Meridian Pavilion (heist target)
def meridian_pavilion(name, L, Wd, over_water=70.0):
    """The Meridian Pavilion: a white concrete museum raised on round columns at the bay's edge,
    under a vast louvered canopy that runs out over the water. Local frame here: x along the
    shore (L), y from the street (y = 0 at the Bayshore sidewalk) out over the bay."""
    a = Asset(name)
    ex = []
    y_land = Wd                      # seawall line
    y1 = Wd + over_water            # far edge of the deck over the water
    # Deck over the water on pilings, and the forecourt on land.
    a.span(0, L, 0, y_land, -0.05, 0.08, "Pavers")
    a.span(0, L, y_land, y1, -0.6, 0.08, "Concrete_White")
    for i in range(int(L / 10) + 1):
        for j in range(int(over_water / 10) + 1):
            a.cylinder(0.45, 5.0, loc=(i * L / int(L / 10), y_land + j * over_water / int(over_water / 10), -3.1), material="Concrete_Raw", segments=10)
    # Glass ground floor (lobby, ticket hall) and the raised gallery box.
    gx0, gx1, gy0, gy1 = 18.0, L - 18.0, y_land - 18.0, y_land + 42.0
    a.span(gx0 + 6, gx1 - 6, gy0 + 6, gy1 - 6, 0, 6.5, "Glass_Clear")
    a.span(gx0 + 6.2, gx1 - 6.2, gy0 + 6.2, gy1 - 6.2, -0.02, 0.02, "Concrete_Floor")
    LK.lit_room(a, gx0 + 6.4, gx1 - 6.4, gy0 + 6.4, gy0 + 14.0, h=6.0)
    a.span(gx0, gx1, gy0, gy1, 6.5, 22.0, "Concrete_White")
    a.span(gx0 - 0.3, gx1 + 0.3, gy0 - 0.3, gy1 + 0.3, 21.6, 22.3, "Concrete_White", bevel=0.05)
    for k in range(int((gx1 - gx0) / 3.0)):  # a band of vertical slot windows
        x = gx0 + 1.5 + k * 3.0
        a.span(x - 0.12, x + 0.12, gy0 - 0.02, gy0 + 0.02, 9.0, 19.0, "Glass_Dark")
        a.span(x - 0.12, x + 0.12, gy1 - 0.02, gy1 + 0.02, 9.0, 19.0, "Glass_Dark")
    a.span(gx0 + 20, gx1 - 20, gy1 - 0.02, gy1 + 0.4, 10.0, 18.0, "Curtain_Silver")      # the bay window
    for i in range(6):
        for j in range(4):
            a.cylinder(0.65, 6.5, loc=(gx0 + 3 + i * (gx1 - gx0 - 6) / 5, gy0 + 3 + j * (gy1 - gy0 - 6) / 3, 3.25), material="Concrete_White", segments=20)
    # The canopy: slats on two edge beams, on slender columns.
    cz = 26.0
    cx0, cx1, cy0, cy1 = 0.0, L, y_land - 26.0, y1 - 4.0
    a.span(cx0, cx1, cy0, cy0 + 0.8, cz - 0.9, cz, "Concrete_White")
    a.span(cx0, cx1, cy1 - 0.8, cy1, cz - 0.9, cz, "Concrete_White")
    a.span(cx0, cx0 + 0.8, cy0, cy1, cz - 0.9, cz, "Concrete_White")
    a.span(cx1 - 0.8, cx1, cy0, cy1, cz - 0.9, cz, "Concrete_White")
    n = int((cy1 - cy0) / 1.4)
    for k in range(n):
        y = cy0 + 0.8 + k * (cy1 - cy0 - 1.6) / n
        a.span(cx0 + 0.8, cx1 - 0.8, y, y + 0.32, cz - 0.75, cz - 0.05, "Wood_Board")
    for i in range(int(L / 16) + 1):
        for y in (cy0 + 0.4, cy1 - 0.4):
            a.cylinder(0.32, cz - 0.9, loc=(i * L / int(L / 16), y, (cz - 0.9) / 2), material="Concrete_White", segments=14)
    # Railing along the water, the entrance steps and the name.
    a.span(0, L, y1 - 0.08, y1, 0.08, 1.1, "Rail_Glass")
    a.span(0, 0.08, y_land, y1, 0.08, 1.1, "Rail_Glass")
    a.span(L - 0.08, L, y_land, y1, 0.08, 1.1, "Rail_Glass")
    a.box((14.0, 1.2, 1.6), (L / 2, 4.5, 0.8), "Concrete_White", bevel=0.05)
    a.quad(12.4, 0.95, loc=(L / 2, 3.89, 0.95), material="Sign_Pavilion")
    for x in (L / 2 - 26, L / 2 + 26):
        for y in (6.0, 14.0):
            ex.append(extra("SM_RoyalPalm", x, y, 0.0, x + y))
    for k in range(4):
        ex.append(extra("SM_Bench", 10.0 + k * (L - 20) / 3, y1 - 3.0, 0.08, 180))
    return a, ex


# =========================================================================== big-box supermarket, gas station
def supermarket(name, W, D, sign="Sign_Publix"):
    a = Asset(name)
    ex = []
    h = 8.5
    a.span(0, W, 0, D, 0, h, "Stucco_Sand")
    a.span(-0.2, W + 0.2, -0.2, D + 0.2, h, h + 0.6, "Stucco_White", bevel=0.03)
    a.span(0.3, W - 0.3, 0.3, D - 0.3, h - 0.3, h, "Roof_Membrane")
    ew = 16.0
    a.span(W / 2 - ew / 2, W / 2 + ew / 2, -3.0, 0.0, 0, 6.5, "Stucco_Sand")
    a.span(W / 2 - ew / 2 - 0.3, W / 2 + ew / 2 + 0.3, -3.3, 0.0, 6.5, 10.5, "Stucco_Sand")
    LK.storefront_glass(a, W / 2 - ew / 2 + 1, W / 2 + ew / 2 - 1, 0.1, 4.0, -3.0, "Glass_Clear")
    LK.lit_room(a, W / 2 - ew / 2 + 1, W / 2 + ew / 2 - 1, -2.8, 6.0, h=4.6)
    a.box((14.0, 0.3, 3.4), (W / 2, -3.45, 8.4), "Stucco_White", bevel=0.03)
    a.quad(13.0, 3.1, loc=(W / 2, -3.61, 8.4), material=sign)
    a.span(2.0, W / 2 - ew / 2 - 1, -2.4, 0.0, 3.6, 3.9, "Fabric_AwningRed")
    a.span(W / 2 + ew / 2 + 1, W - 2.0, -2.4, 0.0, 3.6, 3.9, "Fabric_AwningRed")
    for x in list(range(4, int(W / 2 - ew / 2), 7)) + list(range(int(W / 2 + ew / 2) + 3, int(W) - 3, 7)):
        a.span(x, x + 4.5, -0.02, 0.02, 0.6, 3.0, "Glass_Storefront")
    roof_clutter(a, 4, W - 4, 4, D - 4, h, 5, 3)
    a.span(W - 6, W, D - 0.3, D + 0.02, 0.8, 4.0, "Metal_Shutter")
    return a, ex


def gas_station(name, W, D, sign="Sign_Gas"):
    """A corner gas station: canopy over four pump islands, the kiosk, a price pylon."""
    a = Asset(name)
    ex = []
    cw, cd, cz = 28.0, 16.0, 5.2
    cx0, cy0 = 6.0, 6.0
    a.span(0, W, 0, D, -0.02, 0.03, "Concrete_Sidewalk")
    a.span(cx0, cx0 + cw, cy0, cy0 + cd, cz, cz + 1.1, "Plastic_White")
    a.span(cx0 - 0.05, cx0 + cw + 0.05, cy0 - 0.05, cy0 + cd + 0.05, cz + 0.2, cz + 0.65, "Paint_Red")
    a.span(cx0 + 0.5, cx0 + cw - 0.5, cy0 + 0.5, cy0 + cd - 0.5, cz - 0.02, cz, "Light_Troffer")
    for i in range(4):
        x = cx0 + 3.5 + i * (cw - 7) / 3
        a.span(x - 0.6, x + 0.6, cy0 + 2.0, cy0 + cd - 2.0, 0.03, 0.25, "Concrete_Curb")
        a.span(x - 0.25, x + 0.25, cy0 + cd / 2 - 0.25, cy0 + cd / 2 + 0.25, 0.25, cz, "Metal_Brushed")
        for y in (cy0 + 3.5, cy0 + cd - 3.5):
            a.box((0.9, 0.6, 1.8), (x, y, 1.15), "Plastic_White", bevel=0.04)
            a.box((0.92, 0.62, 0.3), (x, y, 2.0), "Paint_Red", bevel=0.03)
            a.box((0.5, 0.05, 0.35), (x, y - 0.31, 1.5), "Screen_Off")
            a.box((0.5, 0.05, 0.35), (x, y + 0.31, 1.5), "Screen_Off")
    for x in (cx0 + 0.6, cx0 + cw - 0.6):
        for y in (cy0 + 0.6, cy0 + cd - 0.6):
            a.span(x - 0.3, x + 0.3, y - 0.3, y + 0.3, 0, cz, "Metal_PaintedGrey")
    if sign:
        for y, rz in ((cy0 - 0.07, 0), (cy0 + cd + 0.07, 180)):
            a.quad(10.0, 0.45, loc=(cx0 + cw / 2, y, cz + 0.85), rot=(0, 0, rz), material=sign)
    # Kiosk at the back.
    kx0, ky0 = cx0 + cw + 4.0, D - 16.0
    if kx0 + 14 > W:
        kx0, ky0 = 4.0, cy0 + cd + 6.0
    a.span(kx0, kx0 + 14, ky0, ky0 + 12, 0, 4.4, "Stucco_White")
    a.span(kx0 - 0.2, kx0 + 14.2, ky0 - 1.8, ky0 + 12.2, 4.4, 4.8, "Paint_Red")
    LK.storefront_glass(a, kx0 + 1, kx0 + 13, 0.3, 3.2, ky0 - 0.02, "Glass_Clear")
    LK.lit_room(a, kx0 + 1, kx0 + 13, ky0 + 0.2, ky0 + 5, h=3.3)
    # Price pylon at the corner.
    a.span(1.0, 1.6, 1.0, 3.8, 0, 7.0, "Metal_PaintedGrey")
    a.box((0.5, 3.4, 2.2), (1.3, 2.4, 6.6), "Paint_Red", bevel=0.03)
    a.box((0.52, 3.0, 1.6), (1.3, 2.4, 4.6), "Plastic_White", bevel=0.02)
    return a, ex


# =========================================================================== Las Palmas houses
HOUSE_VARIANTS = ["HouseTile", "HouseShingle", "HouseFlat", "HouseCracker", "HouseTwoStorey", "HouseDuplex", "HouseMed"]


def house(variant, W=11.0, D=12.0):
    """Single-family Florida houses (CBS block and stucco unless noted), front at y = 0.

    The wall slot is Stucco_Cream and the trim Stucco_White so each placement can be
    recoloured with material overrides."""
    a = Asset(variant)
    wall, trim = "Stucco_Cream", "Stucco_White"
    two = variant == "HouseTwoStorey"
    h = 3.0 if not two else 6.0
    x0, x1, y0, y1 = 0.0, W, 0.0, D
    # Front wall with a door and windows.
    if variant == "HouseDuplex":
        holes = [(1.2, 2.6, 1.0, 2.2), (3.4, 4.4, 0.0, 2.2), (W - 4.4, W - 3.4, 0.0, 2.2), (W - 2.6, W - 1.2, 1.0, 2.2)]
    else:
        holes = [(1.2, 3.0, 1.0, 2.2), (4.6, 5.6, 0.0, 2.2), (W - 3.6, W - 1.4, 1.0, 2.2)]
    if two:
        holes += [(1.6, 3.2, 4.0, 5.3), (W - 3.6, W - 2.0, 4.0, 5.3)]
    wmat = "Wood_Siding" if variant == "HouseCracker" else wall
    ground = [(hx0, hx1, max(hz0, 0.4), hz1) for hx0, hx1, hz0, hz1 in holes if hz1 < 3.0]
    LK.facade_wall(a, x0, x1, 0.4, 3.0, ground, wmat)
    if two:
        LK.facade_wall(a, x0, x1, 3.0, h, [hh for hh in holes if hh[2] >= 3.0], wmat)
    a.span(x0, x1, 0, 0.3, 0.0, 0.4, "Concrete_Curb")
    for hx0, hx1, hz0, hz1 in holes:
        if hz0 < 0.5:
            a.span(hx0, hx1, 0.12, 0.2, 0.4, hz1, "Paint_Door" if variant != "HouseCracker" else "Wood_Door", bevel=0.01)
            a.box((0.04, 0.06, 0.12), (hx1 - 0.15, 0.1, 1.4), "Metal_Brushed")
        else:
            a.span(hx0, hx1, 0.15, 0.2, hz0, hz1, "Glass_Window")
            # jalousie louvres
            for k in range(int((hz1 - hz0) / 0.14)):
                a.box((hx1 - hx0 - 0.06, 0.02, 0.1), ((hx0 + hx1) / 2, 0.12, hz0 + 0.07 + k * 0.14), "Glass_Clear", rot=(25, 0, 0))
            a.span(hx0 - 0.08, hx1 + 0.08, -0.05, 0.3, hz0 - 0.08, hz0, trim, bevel=0.01)
            if variant in ("HouseShingle", "HouseTwoStorey") and (hx0 * 7) % 2 < 1:
                a.box((hx1 - hx0 + 0.3, 0.04, 1.2), ((hx0 + hx1) / 2, -0.3, hz1 - 0.35), "Paint_Shutter", rot=(-25, 0, 0))
    # Side and back walls, slab, side windows.
    for (sx0, sx1, sy0, sy1) in ((x0, x0 + 0.3, 0.3, y1), (x1 - 0.3, x1, 0.3, y1), (x0 + 0.3, x1 - 0.3, y1 - 0.3, y1)):
        a.span(sx0, sx1, sy0, sy1, 0.4, h, wmat)
        a.span(sx0, sx1, sy0, sy1, 0.0, 0.4, "Concrete_Curb")
    for y in (D * 0.35, D * 0.75):
        for x, s in ((x0 - 0.01, -1), (x1 + 0.01, 1)):
            a.span(x - 0.02, x + 0.02, y - 0.6, y + 0.6, 1.0, 2.1, "Glass_Window")
            a.span(x - 0.02 + s * 0.04, x + 0.02 + s * 0.04, y - 0.68, y + 0.68, 0.94, 1.0, trim)
    a.span(x0 + 0.3, x1 - 0.3, 0.3, y1 - 0.3, 0.3, 0.4, "Concrete_Floor")
    a.box((0.62, 0.55, 0.42), (x0 - 0.3, D * 0.55, 1.6), "Plastic_White", bevel=0.02)       # window AC
    # Roofs.
    if variant in ("HouseTile", "HouseDuplex"):
        a.hip_roof(x0, x1, y0, y1, h, 2.2, "Tile_Barrel", 0.6)
    elif variant == "HouseMed":
        # Mediterranean revival (1920s Florida boom): an arched loggia across the front under a
        # low barrel-tile roof, a stucco chimney.
        lx0, lx1, ly = x0 + 0.4, x1 - 0.4, -2.2
        bays = 3
        bw = (lx1 - lx0) / bays
        spring, top = 2.2, h - 0.05
        for k in range(bays + 1):
            cx = lx0 + k * bw
            a.box((0.42, 0.42, top), (cx, ly, top / 2), trim, bevel=0.02)
        for k in range(bays):
            ax0, ax1 = lx0 + k * bw + 0.21, lx0 + (k + 1) * bw - 0.21
            rad = (ax1 - ax0) / 2
            arc = [(ax0 + rad - math.cos(math.radians(t)) * rad, spring + math.sin(math.radians(t)) * rad * 0.8) for t in range(0, 181, 15)]
            pts = [(ax1, top)] + list(reversed(arc))[::-1][::-1] if False else [(ax0, spring)] + arc[1:] + [(ax1, top), (ax0, top)]
            a.prism(pts, 0.3, loc=(0, ly, 0), material=trim)
        a.span(lx0 - 0.2, lx1 + 0.2, ly - 0.25, 0.0, 0.0, 0.35, "Pavers")
        a.hip_roof(x0, x1, y0 - 2.4, y1, h, 1.7, "Tile_Barrel", 0.5)
        a.span(x1 - 2.2, x1 - 1.4, D * 0.6, D * 0.6 + 0.8, h, h + 2.4, wall)
        a.span(x1 - 2.3, x1 - 1.3, D * 0.6 - 0.1, D * 0.6 + 0.9, h + 2.4, h + 2.55, "Tile_Barrel")
    elif variant == "HouseShingle":
        a.hip_roof(x0, x1, y0, y1, h, 2.0, "Shingle_Grey", 0.6)
    elif variant == "HouseTwoStorey":
        a.span(x0 - 0.1, x1 + 0.1, -0.1, 0.3, 3.0, 3.25, trim)
        a.hip_roof(x0, x1, y0, y1, h, 2.4, "Shingle_Grey", 0.5)
    elif variant == "HouseCracker":
        # Wood cottage with a gabled metal roof and a deep porch.
        a.prism([(-0.5, h), (W + 0.5, h), (W / 2, h + 2.6)], D + 0.8, loc=(0, D / 2, 0), material="Metal_Roof")
        a.prism([(0.3, h), (W - 0.3, h), (W / 2, h + 2.3)], 0.2, loc=(0, 0.1, 0), material="Wood_Siding")
        a.prism([(0.3, h), (W - 0.3, h), (W / 2, h + 2.3)], 0.2, loc=(0, D - 0.1, 0), material="Wood_Siding")
    else:  # HouseFlat: 1950s flat roof with a parapet and a breeze-block screen
        a.span(x0 - 0.3, x1 + 0.3, -0.6, y1 + 0.3, h, h + 0.3, trim)
        a.span(x0, x1, 0, 0.3, h + 0.3, h + 0.8, wall)
        a.span(x0 + 0.3, x1 - 0.3, 0.3, y1 - 0.3, h, h + 0.02, "Roof_Membrane")
        a.quad(3.2, 2.6, loc=(W - 2.0, -2.6, 1.7), material="Screen_BreezeBlock", lift=0.0, double_sided=True)
        a.span(W - 3.7, W - 3.5, -2.7, -2.5, 0.4, 3.0, wall)
    # Porch slab, posts and a stoop; a carport on the tile house.
    porch = variant in ("HouseTile", "HouseCracker", "HouseFlat")
    if variant == "HouseMed":
        return a, []
    if porch:
        pd = 2.6
        a.span(3.6, W - 0.6, -pd, 0.0, 0.0, 0.35, "Concrete_Curb")
        for x in (3.8, W - 0.8):
            a.span(x - 0.12, x + 0.12, -pd + 0.1, -pd + 0.34, 0.35, h, trim if variant != "HouseCracker" else "Wood_Siding")
        if variant != "HouseFlat":
            a.span(3.4, W - 0.4, -pd - 0.2, 0.0, h - 0.05, h + 0.12, trim)
    else:
        a.span(4.2, 6.0, -1.2, 0.0, 0.0, 0.35, "Concrete_Curb")
    return a, []


# =========================================================================== under construction (Meridian Shores edge)
def construction_frame(name, W, D, floors, built=0.7):
    """A concrete frame going up: slabs and columns, the top floors still bare, and a tower crane."""
    a = Asset(name)
    ex = []
    fh = CONDO_FH
    n_clad = int(floors * built * 0.6)
    for k in range(floors + 1):
        z = k * fh
        a.span(0, W, 0, D, z - 0.25, z, "Concrete_Raw")
    for i in range(int(W / 7.5) + 1):
        for j in range(int(D / 7.5) + 1):
            x, y = 0.4 + i * (W - 0.8) / int(W / 7.5), 0.4 + j * (D - 0.8) / int(D / 7.5)
            a.span(x - 0.35, x + 0.35, y - 0.35, y + 0.35, 0, floors * fh, "Concrete_Raw")
    a.span(0.3, W - 0.3, 0.3, D - 0.3, 0, n_clad * fh, "Curtain_Condo")
    a.span(W * 0.4, W * 0.6, D * 0.4, D * 0.6, 0, floors * fh + 3.0, "Concrete_Raw")         # core
    # Tower crane: lattice mast (solid at this scale), jib, counter-jib, cab.
    mx, my = W + 4.0, D * 0.5
    ht = floors * fh + 18.0
    a.span(mx - 1.0, mx + 1.0, my - 1.0, my + 1.0, 0, ht, "Paint_Yellow")
    a.span(mx - 1.2, mx + 1.2, my - 1.2, my + 1.2, ht, ht + 3.0, "Paint_Yellow")
    a.span(mx - 1.0 - 55.0, mx + 1.0, my - 0.7, my + 0.7, ht + 1.0, ht + 2.6, "Paint_Yellow")
    a.span(mx + 1.0, mx + 18.0, my - 0.7, my + 0.7, ht + 1.0, ht + 2.0, "Paint_Yellow")
    a.span(mx + 12.0, mx + 17.0, my - 1.2, my + 1.2, ht - 1.0, ht + 1.0, "Concrete_Raw")
    a.prism([(-1.0, ht + 3.0), (1.0, ht + 3.0), (0.0, ht + 9.0)], 0.4, loc=(mx, my, 0), material="Paint_Yellow")
    a.cylinder(0.03, 20.0, loc=(mx - 35.0, my, ht - 9.0), material="Metal_PaintedBlack", segments=4)
    a.box((1.2, 1.2, 1.0), (mx - 35.0, my, ht - 19.5), "Paint_Yellow")
    return a, ex


def backdrop_mass(name, W, D, h, mat="Punched_Grey", roof="Roof_Membrane"):
    """Massing for blocks beyond the playable edge: a shell with a window grid and a parapet."""
    a = Asset(name)
    a.span(0, W, 0, D, 0, h, mat)
    a.span(-0.15, W + 0.15, -0.15, D + 0.15, h, h + 0.9, "Concrete_White")
    a.span(0.3, W - 0.3, 0.3, D - 0.3, h + 0.6, h + 0.7, roof)
    if h > 12:
        roof_clutter(a, 2, W - 2, 2, D - 2, h + 0.7, 2, int(W))
    return a, []


# =========================================================================== vehicles and street props
def car(variant):
    """Parked cars (static). Body slot Car_White is recoloured per placement."""
    a = Asset("Car_" + variant)
    L, Wd = {"Sedan": (4.8, 1.84), "SUV": (4.9, 1.95), "Compact": (4.2, 1.76), "Pickup": (5.6, 2.0), "Taxi": (4.8, 1.84)}[variant]
    body = "Car_Taxi" if variant == "Taxi" else "Car_White"
    hw = Wd / 2
    if variant == "Pickup":
        side = [(-L / 2, 0.38), (L / 2, 0.38), (L / 2, 0.95), (L / 2 - 0.1, 1.05), (-L / 2 + 0.1, 1.08), (-L / 2, 0.95)]
    elif variant == "SUV":
        side = [(-L / 2, 0.42), (L / 2, 0.42), (L / 2, 1.0), (L / 2 - 0.3, 1.12), (-L / 2 + 0.25, 1.14), (-L / 2, 1.05)]
    else:
        side = [(-L / 2, 0.32), (L / 2, 0.32), (L / 2, 0.75), (L / 2 - 0.35, 0.9), (-L / 2 + 0.3, 0.92), (-L / 2, 0.8)]
    a.prism(side, Wd, material=body, bevel=0.06)
    a.box((0.1, Wd - 0.06, 0.22), (L / 2 + 0.02, 0, 0.5), "Plastic_Black", bevel=0.03)         # bumpers
    a.box((0.1, Wd - 0.06, 0.22), (-L / 2 - 0.02, 0, 0.5), "Plastic_Black", bevel=0.03)
    # Cabin (greenhouse): windows dark glass with body-coloured pillars.
    if variant == "Pickup":
        c0, c1, zt = L / 2 - 2.4, L / 2 - 0.9, 1.82
        a.span(-L / 2 + 0.05, c0 - 0.05, -hw + 0.02, -hw + 0.1, 1.08, 1.45, body)
        a.span(-L / 2 + 0.05, c0 - 0.05, hw - 0.1, hw - 0.02, 1.08, 1.45, body)
        a.span(-L / 2 + 0.02, -L / 2 + 0.12, -hw + 0.1, hw - 0.1, 1.08, 1.45, body)
        a.span(-L / 2 + 0.15, c0 - 0.1, -hw + 0.12, hw - 0.12, 1.0, 1.06, "Plastic_Black")
    elif variant == "SUV":
        c0, c1, zt = -L / 2 + 0.4, L / 2 - 1.2, 1.78
    else:
        c0, c1, zt = -L / 2 + 0.9, L / 2 - 1.4, 1.45
    zb = side[3][1] - 0.02 if variant != "Pickup" else 1.07
    gw = hw - 0.08
    rake = 0.55 if variant != "SUV" else 0.3
    a.prism([(c0, zb), (c1 + 0.55, zb), (c1, zt), (c0 + rake * (0.5 if variant == "SUV" else 1.0), zt)], 2 * gw, material="Car_Glass")
    a.prism([(c0 + 0.05 + rake * (0.5 if variant == "SUV" else 1.0), zt - 0.01), (c1 - 0.02, zt - 0.01), (c1 - 0.02, zt + 0.04), (c0 + 0.05 + rake * (0.5 if variant == "SUV" else 1.0), zt + 0.04)], 2 * gw + 0.02, material=body)
    for x in ((c0 + c1) / 2 + 0.2,):
        a.box((0.12, 2 * gw + 0.03, zt - zb), (x, 0, (zb + zt) / 2), body)                        # B-pillar
    # Wheels, arches, lights, mirrors, plates.
    for x in (L / 2 - 0.85, -L / 2 + 0.85):
        for s in (-1, 1):
            a.cylinder(0.34, 0.24, loc=(x, s * (hw - 0.1), 0.34), material="Rubber_Black", rot=(90, 0, 0), segments=18)
            a.cylinder(0.22, 0.02, loc=(x, s * (hw + 0.025), 0.34), material="Metal_Chrome", rot=(90, 0, 0), segments=14)
            a.box((0.9, 0.03, 0.1), (x, s * (hw + 0.005), 0.72), "Plastic_Black")
    for s in (-1, 1):
        a.box((0.06, 0.4, 0.14), (L / 2 + 0.01, s * (hw - 0.3), side[2][1] - 0.15), "Car_LightFront")
        a.box((0.06, 0.4, 0.14), (-L / 2 - 0.01, s * (hw - 0.3), side[-1][1] - 0.15), "Car_LightRear")
        a.box((0.18, 0.12, 0.1), (c1 - 0.05, s * (hw + 0.08), zb + 0.12), body, bevel=0.02)
    a.box((0.02, 0.52, 0.12), (-L / 2 - 0.06, 0, 0.52), "Plastic_White")
    if variant == "Taxi":
        a.box((0.5, 0.25, 0.16), (0, 0, zt + 0.12), "Plastic_White", bevel=0.03)
    return a, []


def traffic_signal(arm=6.0, heads=(2.4, 5.2)):
    """Mast-arm signal for one approach (Florida style). Local frame: approaching traffic drives along
    +X toward the pole, which stands at the far right corner; the arm reaches across the lanes along +Y
    and the heads hang under it facing -X. Lamps are separate slots (Signal_Red / Yellow / Green) so
    the game can switch them (AHeistTrafficSignal)."""
    a = Asset("TrafficSignal" if arm < 8 else "TrafficSignal_Long")
    a.cylinder(0.17, 7.0, loc=(0, 0, 3.5), material="Metal_Brushed", radius2=0.12, segments=14)
    a.cylinder(0.32, 0.3, loc=(0, 0, 0.15), material="Concrete_Curb", segments=14)
    a.box((0.14, arm, 0.16), (0, arm / 2, 6.5), "Metal_Brushed")
    a.tube_path([(0, 0.1, 5.4), (0, 2.6, 6.42)], 0.04, "Metal_Brushed", segments=8)           # brace
    for y in heads:
        a.box((0.34, 0.36, 1.08), (0.0, y, 5.82), "Plastic_Black", bevel=0.03)                    # head
        a.box((0.03, 0.56, 1.24), (0.17, y, 5.82), "Plastic_Black")                                # back plate
        a.box((0.04, 0.04, 0.22), (0.0, y, 6.43), "Metal_Brushed")                                 # hanger
        for k, mat in enumerate(("Signal_Red", "Signal_Yellow", "Signal_Green")):
            z = 6.16 - k * 0.34
            a.cylinder(0.115, 0.04, loc=(-0.185, y, z), material=mat, rot=(0, 90, 0), segments=16)
            a.box((0.22, 0.28, 0.025), (-0.26, y, z + 0.15), "Plastic_Black", rot=(0, 18, 0))    # visor
    # Pedestrian signal and push button on the pole, a street-name blade on the arm.
    a.box((0.3, 0.3, 0.4), (-0.22, -0.05, 2.7), "Plastic_Black", bevel=0.02)
    a.box((0.02, 0.22, 0.26), (-0.38, -0.05, 2.7), "Signal_Off")
    a.box((0.08, 0.1, 0.14), (-0.18, 0.0, 1.1), "Plastic_Yellow" if False else "Metal_Brushed")
    return a, []


def royal_palm(name="RoyalPalm", height=16.0):
    """Royal palm: tall smooth grey trunk with a slight bulge, a green crownshaft, arching fronds."""
    a = Asset(name)
    n = 8
    for k in range(n):
        z0, z1 = height * k / n, height * (k + 1) / n
        t = k / n
        r0 = 0.28 + 0.06 * math.sin(t * math.pi * 1.2) - 0.05 * t
        r1 = 0.28 + 0.06 * math.sin((k + 1) / n * math.pi * 1.2) - 0.05 * (k + 1) / n
        a.cylinder(r0, z1 - z0 + 0.01, loc=(0, 0, (z0 + z1) / 2), material="Concrete_Pole", radius2=r1, segments=12)
    a.cylinder(0.24, 2.6, loc=(0, 0, height + 1.3), material="Foliage_Hedge", radius2=0.2, segments=12)
    for i in range(14):
        tier = i % 2
        a.frond(4.2 - tier * 0.4, 0.95, (0, 0, height + 2.5 - tier * 0.15), yaw=i * 25.7 + tier * 12, lift=30 - tier * 25, droop=95 + tier * 20)
    return a, []


def coconut_palm(name="CoconutPalm", height=9.0, lean=2.2):
    """A coconut palm leaning toward the water: curved trunk, a loose crown, coconuts."""
    a = Asset(name)
    pts = []
    for k in range(9):
        t = k / 8
        pts.append((lean * t ** 1.6, 0.0, height * t))
    a.tube_path(pts, 0.2, material="PalmTrunk", segments=10)
    top = pts[-1]
    for i in range(16):
        tier = i % 3
        a.frond(3.6 - tier * 0.3, 0.9, (top[0], top[1], top[2] + 0.1), yaw=i * 22.5 + tier * 9, lift=25 - tier * 18, droop=80 + tier * 25)
    for k in range(4):
        ang = k * math.pi / 2
        a.sphere(0.13, loc=(top[0] + 0.25 * math.cos(ang), top[1] + 0.25 * math.sin(ang), top[2] - 0.2), material="Wood_Door", segments=8, rings=6)
    return a, []


def bench():
    a = Asset("Bench")
    for x in (-0.8, 0.8):
        a.box((0.12, 0.6, 0.42), (x, 0, 0.21), "Concrete_Curb", bevel=0.02)
    for k in range(4):
        a.box((2.0, 0.09, 0.04), (0, -0.22 + k * 0.12, 0.44), "Wood_Board", bevel=0.01)
    for k in range(3):
        a.box((2.0, 0.04, 0.09), (0, 0.27, 0.6 + k * 0.13), "Wood_Board", bevel=0.01, rot=(-10, 0, 0))
    return a, []


def lounger():
    a = Asset("Lounger")
    a.box((1.9, 0.68, 0.08), (0, 0, 0.34), "Plastic_White", bevel=0.02)
    a.box((0.7, 0.66, 0.08), (-0.85, 0, 0.58), "Plastic_White", bevel=0.02, rot=(0, 35, 0))
    a.box((1.5, 0.6, 0.06), (0.15, 0, 0.41), "Canvas_White", bevel=0.02)
    for x in (-0.8, 0.8):
        for y in (-0.3, 0.3):
            a.cylinder(0.02, 0.3, loc=(x, y, 0.15), material="Metal_Aluminum", segments=6)
    return a, []


def umbrella():
    a = Asset("Umbrella")
    a.cylinder(0.03, 2.5, loc=(0, 0, 1.25), material="Metal_Aluminum", segments=8)
    a.cylinder(1.4, 0.5, loc=(0, 0, 2.45), material="Canvas_White", radius2=0.05, segments=10)
    a.cylinder(0.3, 0.08, loc=(0, 0, 0.04), material="Concrete_Curb", segments=12)
    return a, []


def seawall(name, length):
    """Seawall cap, the promenade railing and lamp posts along the bay (x 0..length, water at y > 0)."""
    a = Asset(name)
    a.span(0, length, -0.4, 0.6, -2.4, 0.15, "Concrete_Curb", bevel=0.03)
    for k in range(int(length / 2.5) + 1):
        x = k * length / int(length / 2.5)
        a.cylinder(0.04, 1.05, loc=(x, 0.35, 0.67), material="Metal_PaintedBlack", segments=8)
    for z in (0.55, 1.15):
        a.cylinder(0.03, length, loc=(length / 2, 0.35, z), material="Metal_PaintedBlack", rot=(0, 90, 0), segments=8)
    a.box((length, 0.12, 0.06), (length / 2, 0.35, 1.2), "Metal_PaintedBlack")
    return a, []


def promenade_lamp():
    a = Asset("PromenadeLamp")
    a.cylinder(0.12, 0.5, loc=(0, 0, 0.25), material="Metal_PaintedBlack", radius2=0.08, segments=12)
    a.cylinder(0.06, 3.6, loc=(0, 0, 2.2), material="Metal_PaintedBlack", segments=10)
    a.sphere(0.24, loc=(0, 0, 4.2), material="Light_Street", segments=14, rings=8)
    a.cylinder(0.12, 0.08, loc=(0, 0, 4.0), material="Metal_PaintedBlack", segments=10)
    return a, []


def dock(name, length, width=3.0, slips=6):
    """Marina dock on pilings (x out over the water), finger piers every 9 m."""
    a = Asset(name)
    a.span(0, length, -width / 2, width / 2, -0.25, 0.0, "Wood_Board")
    for k in range(int(length / 3) + 1):
        for y in (-width / 2, width / 2):
            a.cylinder(0.15, 3.2, loc=(k * length / int(length / 3), y, -1.1), material="Wood_Door", segments=8)
    for k in range(slips):
        x = 6.0 + k * 9.0
        if x > length - 3:
            break
        for s in (-1, 1):
            a.span(x - 0.6, x + 0.6, s * width / 2, s * (width / 2 + 8.0), -0.25, -0.05, "Wood_Board")
            a.cylinder(0.15, 3.0, loc=(x, s * (width / 2 + 8.0), -1.0), material="Wood_Door", segments=8)
    return a, []


def boat(name="Boat"):
    """A 7 m centre-console fishing boat."""
    a = Asset(name)
    L, B = 7.2, 2.5
    v = [(-L / 2, -B / 2, 0.6), (L / 2 - 1.8, -B / 2, 0.6), (L / 2, 0, 0.75), (L / 2 - 1.8, B / 2, 0.6), (-L / 2, B / 2, 0.6),
         (-L / 2, -B / 2 + 0.3, -0.1), (L / 2 - 1.8, -0.4, -0.25), (L / 2 - 0.3, 0, 0.1), (L / 2 - 1.8, 0.4, -0.25), (-L / 2, B / 2 - 0.3, -0.1)]
    f = [(0, 1, 6, 5), (1, 2, 7, 6), (2, 3, 8, 7), (3, 4, 9, 8), (4, 0, 5, 9), (5, 6, 7, 8, 9), (4, 3, 2, 1, 0)]
    a.mesh(v, f, "Plastic_White")
    a.span(-L / 2 + 0.3, L / 2 - 2.0, -B / 2 + 0.15, B / 2 - 0.15, 0.55, 0.6, "Concrete_Floor")
    a.box((0.9, 1.0, 1.0), (0.2, 0, 1.1), "Plastic_White", bevel=0.05)
    a.box((0.06, 0.9, 0.45), (0.62, 0, 1.75), "Glass_Clear", rot=(0, -20, 0))
    a.box((1.6, 1.8, 0.05), (0.1, 0, 2.6), "Canvas_White")
    for x in (-0.6, 0.8):
        for y in (-0.8, 0.8):
            a.cylinder(0.02, 2.0, loc=(x, y, 1.6), material="Metal_Aluminum", segments=6)
    a.box((0.4, 0.5, 0.8), (-L / 2 - 0.2, 0, 0.5), "Plastic_Black", bevel=0.05)
    return a, []


def playground():
    a = Asset("Playground")
    a.span(-6, 6, -5, 5, -0.02, 0.05, "Rubber_Mat")
    a.span(-2, 2, -2, 2, 0, 1.5, "Paint_Blue")
    a.span(-2.1, 2.1, -2.1, 2.1, 1.5, 1.6, "Plastic_Grey")
    for x in (-2, 2):
        for y in (-2, 2):
            a.cylinder(0.08, 3.2, loc=(x, y, 1.6), material="Paint_Red", segments=10)
    a.prism([(-2.1, 3.2), (2.1, 3.2), (0, 4.2)], 4.2, material="Fabric_AwningRed")
    a.box((0.7, 3.8, 0.08), (2.35, 3.2, 0.75), "Paint_Yellow", rot=(-23, 0, 0))
    for x in (-5.0, -3.0):
        a.cylinder(0.06, 2.6, loc=(x, -4.0, 1.3), material="Metal_PaintedGrey", segments=8)
    a.cylinder(0.05, 2.2, loc=(-4.0, -4.0, 2.6), material="Metal_PaintedGrey", rot=(0, 90, 0), segments=8)
    return a, []


def basketball_court():
    a = Asset("BasketballCourt")
    a.span(-14.5, 14.5, -8.0, 8.0, -0.02, 0.04, "Court_Green")
    a.span(-14.0, 14.0, -7.6, -7.5, 0.04, 0.045, "Paint_White")
    a.span(-14.0, 14.0, 7.5, 7.6, 0.04, 0.045, "Paint_White")
    a.span(-0.05, 0.05, -7.6, 7.6, 0.04, 0.045, "Paint_White")
    for s in (-1, 1):
        x = s * 13.2
        a.cylinder(0.08, 3.05, loc=(x + s * 0.6, 0, 1.52), material="Metal_PaintedGrey", segments=10)
        a.box((0.05, 1.8, 1.05), (x, 0, 3.4), "Plastic_White")
        a.torus(0.23, 0.02, loc=(x - s * 0.35, 0, 3.05), material="Paint_Red", seg=16, ring=6)
    return a, []


def memorial():
    """Hurricane Delphine memorial stone in Parque Delphine."""
    a = Asset("DelphineMemorial")
    a.box((4.0, 4.0, 0.3), (0, 0, 0.15), "Concrete_Curb", bevel=0.03)
    a.box((2.4, 0.7, 2.0), (0, 0, 1.3), "Stucco_Sand", bevel=0.06)
    a.quad(2.0, 1.4, loc=(0, -0.36, 1.4), material="Plaque_Delphine")
    for k in range(5):
        ang = k * 1.256 + 0.3
        a.cylinder(0.05, 0.25, loc=(1.5 * math.cos(ang), 1.5 * math.sin(ang), 0.42), material="Light_Warm", segments=8)
    return a, []


def bollard():
    a = Asset("Bollard")
    a.cylinder(0.12, 0.9, loc=(0, 0, 0.45), material="Metal_PaintedBlack", segments=12)
    a.sphere(0.12, loc=(0, 0, 0.9), material="Metal_PaintedBlack", segments=12, rings=6, scale=(1, 1, 0.5))
    return a, []


# =========================================================================== streetscape and yards (Stage 14)
def wood_fence(length=10.0, h=1.8):
    """Privacy fence of pressure-treated boards between posts (back and side yards)."""
    a = Asset("WoodFence_%dm" % int(length))
    a.span(0.0, length, -0.02, 0.02, 0.05, h, "Wood_Fence")
    n = int(length / 2.4) + 1
    for k in range(n):
        x = min(length, k * length / (n - 1))
        a.box((0.09, 0.09, h + 0.1), (x, 0.06, (h + 0.1) / 2), "Wood_Fence", bevel=0.01)
    for z in (0.35, h - 0.3):
        a.box((length, 0.04, 0.09), (length / 2, 0.06, z), "Wood_Fence")
    a.box((length, 0.12, 0.03), (length / 2, 0.0, h + 0.01), "Wood_Fence")
    return a, []


def pool(L=8.0, W=4.0):
    """Backyard pool: coping, a turquoise water surface below it, a deck around, a ladder."""
    a = Asset("Pool_%dx%d" % (int(L), int(W)))
    d = 1.4
    a.span(-d, L + d, -d, W + d, 0.0, 0.06, "Pavers")
    for (x0, x1, y0, y1) in ((-0.3, L + 0.3, -0.3, 0.0), (-0.3, L + 0.3, W, W + 0.3), (-0.3, 0.0, 0.0, W), (L, L + 0.3, 0.0, W)):
        a.span(x0, x1, y0, y1, 0.0, 0.1, "Concrete_Curb", bevel=0.02)
    a.span(0.0, L, 0.0, W, -0.12, -0.1, "Pool_Water")
    for s in (0.25, 0.75):
        a.tube_path([(L - 0.6, s * W - 0.25, 0.1), (L - 0.6, s * W - 0.25, 0.7), (L - 0.3, s * W - 0.25, 0.9)], 0.02, "Metal_Chrome", segments=8)
    return a, []


def shed():
    a = Asset("Shed")
    a.span(0, 3.0, 0, 2.4, 0.0, 2.1, "Wood_Siding")
    a.prism([(-0.15, 2.1), (1.35, 2.75), (2.85, 2.1)], 3.3, loc=(1.5, 1.2, 0), material="Roof_Shingle", rot=(0, 0, 90))
    a.span(1.0, 2.0, -0.02, 0.0, 0.0, 1.9, "Paint_Door")
    return a, []


def shade_tree(name="ShadeTree", height=7.0, seed=1):
    """Broadleaf shade tree (live oak / sea grape / mango): a trunk with a lumpy crown of leaf masses."""
    import random as _r
    r = _r.Random(seed)
    a = Asset(name)
    a.tube_path([(0, 0, 0), (0.2, 0.1, height * 0.35), (0.1, 0.25, height * 0.55)], 0.18, "Bark", segments=10)
    for k in range(3):
        ang = math.radians(120 * k + r.uniform(-20, 20))
        a.tube_path([(0.1, 0.2, height * 0.5), (math.cos(ang) * 1.6, math.sin(ang) * 1.6, height * 0.7)], 0.09, "Bark", segments=8)
    for k in range(7):
        ang = r.uniform(0, 2 * math.pi)
        rad = r.uniform(0.4, 2.0) if k else 0.0
        size = r.uniform(1.4, 2.1)
        a.sphere(size, (math.cos(ang) * rad, math.sin(ang) * rad, height * r.uniform(0.66, 0.85)), "Foliage_Tree",
                 scale=(1.0, 1.0, r.uniform(0.62, 0.8)), segments=10, rings=6)
    return a, []


def bougainvillea(seed=2):
    import random as _r
    r = _r.Random(seed)
    a = Asset("Bougainvillea")
    for k in range(6):
        a.sphere(r.uniform(0.35, 0.6), (r.uniform(-0.6, 0.6), r.uniform(-0.3, 0.3), r.uniform(0.4, 1.2)),
                 "Foliage_Bougainvillea" if k % 3 else "Foliage_Hedge", scale=(1, 1, 0.8), segments=8, rings=5)
    return a, []


def mailbox():
    a = Asset("Mailbox")
    a.box((0.08, 0.08, 1.05), (0, 0, 0.52), "Wood_Fence")
    a.box((0.48, 0.22, 0.2), (0.0, 0.0, 1.12), "Metal_PaintedBlack", bevel=0.03)
    a.box((0.02, 0.03, 0.14), (0.1, 0.12, 1.25), "Paint_Red")
    return a, []


def ac_condenser():
    a = Asset("ACCondenser")
    a.span(-0.4, 0.4, -0.4, 0.4, 0.0, 0.08, "Concrete_Curb")
    a.box((0.7, 0.7, 0.75), (0, 0, 0.46), "Metal_PanelWhite", bevel=0.02)
    a.cylinder(0.28, 0.02, loc=(0, 0, 0.84), material="Metal_PaintedBlack", segments=16)
    return a, []


def manhole():
    a = Asset("Manhole")
    a.cylinder(0.36, 0.02, loc=(0, 0, 0.01), material="Metal_Iron", segments=20)
    return a, []


def storm_drain():
    """A curb inlet: a slot in the curb face and a grate in the gutter."""
    a = Asset("StormDrain")
    a.span(-0.45, 0.45, 0.0, 0.5, 0.005, 0.02, "Metal_Iron")
    a.span(-0.55, 0.55, -0.02, 0.0, 0.03, 0.12, "Metal_PaintedBlack")
    return a, []


def planter():
    a = Asset("Planter")
    a.span(-0.75, 0.75, -0.75, 0.75, 0.0, 0.6, "Concrete_Raw", bevel=0.03)
    a.span(-0.65, 0.65, -0.65, 0.65, 0.6, 0.62, "Mulch")
    for k in range(4):
        a.sphere(0.32, ((k % 2 - 0.5) * 0.6, (k // 2 - 0.5) * 0.6, 0.85), "Foliage_Hedge" if k % 2 else "Foliage_Croton", scale=(1, 1, 0.8), segments=8, rings=5)
    return a, []


def bike_rack():
    a = Asset("BikeRack")
    for k in range(3):
        x = (k - 1) * 0.8
        a.tube_path([(x, -0.3, 0), (x, -0.3, 0.7), (x, 0.3, 0.7), (x, 0.3, 0)], 0.025, "Metal_Brushed", segments=8)
    return a, []


def parking_meter():
    a = Asset("ParkingMeter")
    a.cylinder(0.035, 1.15, loc=(0, 0, 0.58), material="Metal_PaintedBlack", segments=10)
    a.box((0.2, 0.16, 0.34), (0, 0, 1.3), "Metal_PaintedBlack", bevel=0.02)
    a.box((0.12, 0.01, 0.1), (0, -0.085, 1.36), "Car_GlassScreen" if False else "Glass_Window")
    return a, []


def street_sign_corner():
    """Corner pole with two street-name blades (slots overridden per corner with the street's sign)."""
    a = Asset("StreetCornerSign")
    a.cylinder(0.04, 3.3, loc=(0, 0, 1.65), material="Metal_Brushed", segments=12)
    a.box((1.25, 0.02, 0.26), (0.6, 0, 3.05), "Metal_Brushed", bevel=0.004)
    a.quad(1.22, 0.24, loc=(0.6, -0.011, 3.05), material="Sign_StreetBayshore")
    a.quad(1.22, 0.24, loc=(0.6, 0.011, 3.05), rot=(0, 0, 180), material="Sign_StreetBayshore")
    a.box((0.02, 1.25, 0.26), (0, 0.6, 3.33), "Metal_Brushed", bevel=0.004)
    a.quad(1.22, 0.24, loc=(0.011, 0.6, 3.33), rot=(0, 0, 90), material="Sign_StreetCoral")
    a.quad(1.22, 0.24, loc=(-0.011, 0.6, 3.33), rot=(0, 0, -90), material="Sign_StreetCoral")
    return a, []


# =========================================================================== story props (Chapter 2)
# Usable objects: built facing -Y (the side the player stands on), origin on the ground.
def catering_cart():
    """The caterer's green cart behind the Pavilion, the guest binder on top."""
    a = Asset("CateringCart")
    a.box((1.3, 0.62, 0.78), (0, 0, 0.55), "Paint_Dumpster", bevel=0.03)
    a.box((1.34, 0.66, 0.04), (0, 0, 0.96), "Metal_Brushed", bevel=0.01)
    a.box((1.26, 0.02, 0.6), (0, -0.315, 0.55), "Canvas_White")
    for x in (-0.55, 0.55):
        for y in (-0.24, 0.24):
            a.cylinder(0.075, 0.05, loc=(x, y, 0.08), material="Rubber_Black", rot=(90, 0, 0), segments=12)
    a.cylinder(0.018, 0.62, loc=(0.72, 0, 1.02), material="Metal_Brushed", rot=(90, 0, 0), segments=8)
    for y in (-0.28, 0.28):
        a.cylinder(0.016, 0.14, loc=(0.69, y, 0.98), material="Metal_Brushed", rot=(0, 60, 0), segments=8)
    # The binder (black, a white label) and a stack of menus.
    a.box((0.34, 0.27, 0.06), (-0.2, -0.05, 1.01), "Plastic_Case", bevel=0.008)
    a.box((0.14, 0.004, 0.035), (-0.2, -0.186, 1.01), "Paper")
    a.box((0.22, 0.3, 0.03), (0.25, 0.08, 0.995), "Paper")
    a.box((0.3, 0.3, 0.12), (0.3, -0.1, 1.04), "Metal_Brushed", bevel=0.01)
    return a, []


def floor_plan_easel():
    """The donors' floor plan of the Pavilion on an easel."""
    a = Asset("FloorPlanEasel")
    for x in (-0.38, 0.38):
        a.box((0.04, 0.04, 1.75), (x, 0.05, 0.86), "Wood_Board", rot=(-8, 0, 0))
    a.box((0.04, 0.04, 1.6), (0, 0.42, 0.78), "Wood_Board", rot=(20, 0, 0))
    a.box((0.9, 0.05, 0.03), (0, -0.04, 0.62), "Wood_Board")
    a.box((0.86, 0.025, 1.12), (0, -0.07, 1.2), "Concrete_White", bevel=0.005)
    a.box((0.8, 0.004, 1.02), (0, -0.085, 1.17), "Paper")
    a.quad(0.78, 0.07, loc=(0, -0.088, 1.62), material="Sign_Pavilion")
    # The plan: walls, the vault level drawn hatched, the service corridor.
    for (x0, x1, z0, z1) in ((-0.34, 0.34, 0.74, 0.745), (-0.34, 0.34, 1.52, 1.525), (-0.34, -0.335, 0.74, 1.525), (0.335, 0.34, 0.74, 1.525),
                             (-0.34, 0.1, 1.1, 1.105), (0.1, 0.105, 0.74, 1.3), (-0.2, -0.195, 1.105, 1.525), (0.105, 0.34, 1.3, 1.305)):
        a.box((x1 - x0, 0.003, z1 - z0), ((x0 + x1) / 2, -0.088, (z0 + z1) / 2), "Plastic_Black")
    a.box((0.2, 0.003, 0.18), (0.22, -0.089, 0.86), "Plastic_CaseRed")
    return a, []


def camera_cabinet():
    """The gray cabinet every camera in the Pavilion is wired to."""
    a = Asset("CameraCabinet")
    a.box((0.8, 0.5, 0.12), (0, 0, 0.06), "Concrete_Curb")
    a.box((0.7, 0.38, 1.3), (0, 0, 0.77), "Metal_PaintedGrey", bevel=0.015)
    a.box((0.004, 0.005, 1.2), (0, -0.192, 0.77), "Plastic_Black")
    for z in (0.35, 0.45, 0.55):
        a.box((0.3, 0.005, 0.02), (0.15, -0.192, z), "Plastic_Black")
    a.box((0.05, 0.03, 0.08), (-0.06, -0.2, 0.9), "Metal_Brushed")
    a.box((0.16, 0.004, 0.1), (-0.2, -0.192, 1.25), "Paint_Yellow")
    a.cylinder(0.04, 0.5, loc=(0.25, 0.1, 1.6), material="Metal_PaintedGrey", segments=10)
    return a, []


def gate_keypad():
    """A keypad on a post at the Pavilion's north service gate."""
    a = Asset("GateKeypad")
    a.box((0.1, 0.1, 1.3), (0, 0.05, 0.65), "Metal_PaintedBlack", bevel=0.01)
    a.box((0.17, 0.07, 0.24), (0, -0.03, 1.22), "Plastic_Black", bevel=0.012)
    a.box((0.12, 0.004, 0.05), (0, -0.067, 1.3), "Screen_Off")
    for i in range(3):
        for j in range(4):
            a.box((0.026, 0.008, 0.02), (-0.035 + i * 0.035, -0.068, 1.25 - j * 0.03), "Metal_Brushed")
    a.box((0.3, 0.01, 0.16), (0, 0.11, 1.0), "Plastic_White")
    return a, []
