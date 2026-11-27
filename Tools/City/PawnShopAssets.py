"""Asset library for Quintero Pawn & Loan and its block (Las Palmas, Port Alamar).

Shop-local frame: metres, origin at the front-left (south-west) corner of the building
at floor level, +X east along Avenida Flores, +Y north into the building, +Z up.
Each build_* function returns one Asset; reusable props are built once and placed
many times by BuildPawnShop.py.
"""
import math

from blender_kit import Asset

# Building dimensions (metres)
W, D = 16.0, 22.0          # footprint
T_OUT, T_IN = 0.20, 0.05   # stucco skin, interior plaster skin
PARAPET = 5.2              # side / rear parapet top
ROOF = 4.6                 # roof slab top
CEIL = 3.3                 # drop ceiling
P = 0.15                   # partition thickness


# ------------------------------------------------------------------ architecture
def build_shell():
    a = Asset("PawnShop_Shell")
    S, IN, ACC, WHITE = "Stucco_Cream", "Paint_Wall", "Stucco_Teal", "Stucco_White"
    # Front: piers, header, parapet (outer skin), storefront opening x 1.4-14.6, z 0-3.4.
    a.span(0, 1.4, 0, T_OUT, 0, PARAPET, S)
    a.span(14.6, W, 0, T_OUT, 0, PARAPET, S)
    a.span(1.4, 14.6, 0, T_OUT, 3.4, PARAPET, S)
    # Pilasters and base plinth give the facade depth.
    for x0 in (-0.08, W - 0.52):
        a.span(x0, x0 + 0.6, -0.14, T_OUT, 0, PARAPET + 0.12, S, bevel=0.02)
        a.span(x0 - 0.03, x0 + 0.63, -0.17, T_OUT, 0, 0.5, ACC, bevel=0.015)
    a.span(0.52, 1.4, -0.03, T_OUT, 0, 0.5, ACC, bevel=0.01)
    a.span(14.6, W - 0.52, -0.03, T_OUT, 0, 0.5, ACC, bevel=0.01)
    # Cornice band between storefront and parapet, and a sign cap.
    a.span(-0.1, W + 0.1, -0.22, T_OUT, 4.48, 4.72, WHITE, bevel=0.03)
    a.span(-0.05, W + 0.05, -0.12, T_OUT, 4.72, 4.78, WHITE, bevel=0.01)
    # Mission-revival raised parapet (curved shoulders), centred on the sign.
    pts = [(3.4, PARAPET - 0.01), (12.6, PARAPET - 0.01), (12.6, 6.05), (12.1, 6.1)]
    for k in range(1, 12):
        t = k / 12
        x = 12.1 - t * 4.1
        pts.append((x, 6.1 + 1.05 * math.sin(t * math.pi / 2) ** 1.5))
    pts.append((8.0, 7.15))
    mirror = [(16.0 - x, z) for x, z in reversed(pts[3:-1])]
    pts += mirror + [(3.4, 6.05)]
    a.prism(pts, 0.24, loc=(0, 0.1, 0), material=S)
    # Cap the parapet tops with a rounded coping.
    for x0, x1 in ((0, 3.4), (12.6, W)):
        a.cylinder(0.11, x1 - x0, loc=((x0 + x1) / 2, 0.1, PARAPET + 0.02), material="Tile_Barrel", rot=(0, 90, 0), segments=16)
    for k in range(len(pts) - 1):
        (x0, z0), (x1, z1) = pts[k], pts[k + 1]
        if z0 < PARAPET + 0.3 and z1 < PARAPET + 0.3:
            continue
        length = math.hypot(x1 - x0, z1 - z0)
        ang = math.degrees(math.atan2(z1 - z0, x1 - x0))
        a.cylinder(0.1, length + 0.02, loc=((x0 + x1) / 2, 0.1, (z0 + z1) / 2 + 0.03), material="Tile_Barrel", rot=(0, 90 - ang, 0), segments=12)
    # Side and rear walls (outer skin) with a rear door opening x 12.25-13.25, z 0-2.15.
    a.span(0, T_OUT, T_OUT, D, 0, PARAPET, S)
    a.span(W - T_OUT, W, T_OUT, D, 0, PARAPET, S)
    a.span(T_OUT, 12.25, D - T_OUT, D, 0, PARAPET, S)
    a.span(13.25, W - T_OUT, D - T_OUT, D, 0, PARAPET, S)
    a.span(12.25, 13.25, D - T_OUT, D, 2.15, PARAPET, S)
    for x0, x1, y0, y1 in ((0, W, D - 0.3, D), (0, 0.3, 0, D), (W - 0.3, W, 0, D)):
        if y0 == D - 0.3:
            a.cylinder(0.11, W, loc=(W / 2, D - 0.1, PARAPET + 0.02), material="Tile_Barrel", rot=(0, 90, 0), segments=16)
        else:
            a.cylinder(0.11, D, loc=((x0 + x1) / 2, D / 2, PARAPET + 0.02), material="Tile_Barrel", rot=(90, 0, 0), segments=16)
    # Interior plaster skins (only up to the drop ceiling).
    a.span(T_OUT, T_OUT + T_IN, T_OUT + T_IN, D - T_OUT - T_IN, 0, CEIL, IN)
    a.span(W - T_OUT - T_IN, W - T_OUT, T_OUT + T_IN, D - T_OUT - T_IN, 0, CEIL, IN)
    a.span(T_OUT, 1.4, T_OUT, T_OUT + T_IN, 0, CEIL, IN)
    a.span(14.6, W - T_OUT, T_OUT, T_OUT + T_IN, 0, CEIL, IN)
    a.span(T_OUT, 12.25, D - T_OUT - T_IN, D - T_OUT, 0, CEIL, IN)
    a.span(13.25, W - T_OUT, D - T_OUT - T_IN, D - T_OUT, 0, CEIL, IN)
    a.span(12.25, 13.25, D - T_OUT - T_IN, D - T_OUT, 2.15, CEIL, IN)
    # Roof slab and floors.
    a.span(T_OUT, W - T_OUT, T_OUT, D - T_OUT, ROOF - 0.2, ROOF, "Roof_Membrane")
    a.span(0.25, W - 0.25, 0.0, 13.0, -0.3, 0.0, "Vinyl_Floor")
    a.span(0.25, 13.9, 13.0, D - 0.25, -0.3, 0.0, "Concrete_Floor")
    a.span(13.9, W - 0.25, 16.5, D - 0.25, -0.3, 0.0, "Concrete_Floor")
    a.span(13.9, W - 0.25, 13.0, 16.5, -0.3, 0.0, "Vinyl_Floor")
    # Partitions (door openings 2.1 m high).
    def wall_x(x0, y0, y1, gaps=()):
        """Partition along Y at x0..x0+P with door gaps (ya, yb, head)."""
        y = y0
        for ga, gb, head in sorted(gaps):
            a.span(x0, x0 + P, y, ga, 0, CEIL, IN)
            a.span(x0, x0 + P, ga, gb, head, CEIL, IN)
            y = gb
        a.span(x0, x0 + P, y, y1, 0, CEIL, IN)

    def wall_y(y0, x0, x1, gaps=()):
        x = x0
        for ga, gb, head in sorted(gaps):
            a.span(x, ga, y0, y0 + P, 0, CEIL, IN)
            a.span(ga, gb, y0, y0 + P, head, CEIL, IN)
            x = gb
        a.span(x, x1, y0, y0 + P, 0, CEIL, IN)

    wall_y(13.0, 0.25, W - 0.25, gaps=[(12.3, 13.2, 2.1)])
    wall_x(11.6, 13.15, D - 0.25, gaps=[(14.4, 15.3, 2.1), (19.6, 20.5, 2.1)])
    wall_x(13.75, 13.15, D - 0.25, gaps=[(14.3, 15.1, 2.1), (18.0, 19.6, 2.35)])
    wall_y(16.5, 13.9, W - 0.25)
    wall_y(19.0, 6.5, 11.6)
    wall_x(6.35, 13.15, 19.15)
    # Rubber cove base around the showroom.
    for x0, x1, y0, y1 in ((0.25, 15.75, 0.25, 0.27), (0.25, 0.27, 0.25, 13.0), (15.73, 15.75, 0.25, 13.0), (0.25, 12.3, 12.98, 13.0), (13.2, 15.75, 12.98, 13.0)):
        a.span(min(x0, x1), max(x0, x1) + (0.012 if x1 - x0 < 0.05 else 0), min(y0, y1) - (0.012 if y1 - y0 < 0.05 else 0), max(y0, y1), 0, 0.1, "Rubber_Black")
    # Graphics on the facade: painted sign band and the Las Palmas mural on the east wall.
    a.quad(7.0, 1.75, loc=(8.0, -0.025, 5.72), material="Sign_Quintero")
    a.quad(8.0, 4.0, loc=(W + 0.006, 11.0, 2.4), rot=(0, 0, 90), material="Mural")
    return a


def build_drop_ceiling():
    a = Asset("PawnShop_Ceiling")
    a.span(0.25, W - 0.25, 0.25, D - 0.25, CEIL, CEIL + 0.02, "Ceiling_Tile")
    # T-bar grid: 0.6 m across, 1.2 m along.
    x = 0.25 + 0.55
    while x < W - 0.3:
        a.span(x - 0.012, x + 0.012, 0.25, D - 0.25, CEIL - 0.012, CEIL, "Metal_TBar")
        x += 0.6
    y = 0.25 + 1.2
    while y < D - 0.3:
        a.span(0.25, W - 0.25, y - 0.012, y + 0.012, CEIL - 0.012, CEIL, "Metal_TBar")
        y += 1.2
    return a


def build_storefront():
    a = Asset("Storefront")
    AL = "Metal_Aluminum"
    m = 0.05
    def post(x, z0=0.0, z1=3.4):
        a.span(x - m, x + m, 0.06, 0.18, z0, z1, AL, bevel=0.005)
    for x in (1.45, 4.2, 7.0, 9.0, 11.8, 14.55):
        post(x, 0.5 if x in (4.2, 11.8) else 0.0)
    for x0, x1 in ((1.4, 7.0), (9.0, 14.6)):
        a.span(x0, x1, 0.04, 0.2, 0.5, 0.56, AL, bevel=0.005)
        a.span(x0, x1, 0.06, 0.18, 2.4, 2.46, AL, bevel=0.005)
    a.span(1.4, 14.6, 0.06, 0.18, 3.34, 3.4, AL, bevel=0.005)
    a.span(7.0, 9.0, 0.06, 0.18, 2.4, 2.46, AL, bevel=0.005)
    # Glass (single panes in each bay).
    for x0, x1, z0, z1 in ((1.5, 4.15, 0.56, 2.4), (4.25, 6.95, 0.56, 2.4), (9.05, 11.75, 0.56, 2.4), (11.85, 14.5, 0.56, 2.4),
                           (1.5, 6.95, 2.46, 3.34), (7.05, 8.95, 2.46, 3.34), (9.05, 14.5, 2.46, 3.34)):
        a.span(x0, x1, 0.115, 0.125, z0, z1, "Glass_Clear")
    # Cut-vinyl lettering on the outside of the left window.
    a.quad(2.4, 1.2, loc=(2.82, 0.105, 1.55), material="Window_Vinyl")
    # Roll-down shutter housing above the storefront (under the awning).
    a.span(1.3, 14.7, -0.32, 0.0, 3.4, 3.72, "Metal_PaintedGrey", bevel=0.02)
    for x in (1.35, 14.65):
        a.span(x - 0.04, x + 0.04, -0.12, 0.0, 0.0, 3.4, "Metal_PaintedGrey", bevel=0.01)  # shutter guide rails
    return a


def build_awning():
    a = Asset("Awning")
    x0, x1, depth, z_wall, z_front = 1.2, 14.8, 1.5, 4.05, 3.45
    slope = math.degrees(math.atan2(z_wall - z_front, depth))
    length = math.hypot(depth, z_wall - z_front)
    a.box((x1 - x0, length, 0.02), ((x0 + x1) / 2, -depth / 2, (z_wall + z_front) / 2), "Fabric_Awning", rot=(-slope, 0, 0))
    a.box((x1 - x0, 0.02, 0.28), ((x0 + x1) / 2, -depth, z_front - 0.13), "Fabric_Awning", bevel=0.008)
    for x in (x0, x1):
        a.prism([(-depth, z_front - 0.27), (0, z_wall), (0, z_front - 0.27)], 0.02, loc=(x, 0, 0), material="Fabric_Awning", rot=(0, 0, 90))
    a.tube_path([(x0, -depth + 0.02, z_front + 0.02), (x1, -depth + 0.02, z_front + 0.02)], 0.018, "Metal_PaintedBlack")
    for x in (x0 + 0.1, (x0 + x1) / 2, x1 - 0.1):
        a.tube_path([(x, -0.02, z_wall - 0.02), (x, -depth + 0.02, z_front + 0.02)], 0.015, "Metal_PaintedBlack")
    return a


def build_door_glass():
    """Storefront door leaf. Hinge at origin, leaf runs along -Y (Unreal +Y), 0.9 x 2.4 m."""
    a = Asset("Door_GlassLeaf")
    w, h, t, rail = 0.9, 2.4, 0.045, 0.09
    a.span(-t / 2, t / 2, -w, -w + rail, 0, h, "Metal_Aluminum", bevel=0.004)
    a.span(-t / 2, t / 2, -rail, 0, 0, h, "Metal_Aluminum", bevel=0.004)
    a.span(-t / 2, t / 2, -w, 0, 0, 0.25, "Metal_Aluminum", bevel=0.004)
    a.span(-t / 2, t / 2, -w, 0, h - rail, h, "Metal_Aluminum", bevel=0.004)
    a.span(-0.006, 0.006, -w + rail, -rail, 0.25, h - rail, "Glass_Clear")
    for side in (-1, 1):  # push bars both faces
        a.tube_path([(side * 0.05, -w + 0.12, 1.05), (side * 0.07, -w + 0.12, 1.05), (side * 0.07, -0.15, 1.05), (side * 0.05, -0.15, 1.05)], 0.016, "Metal_Brushed")
    return a


def build_door_interior():
    """Painted solid-core interior door, 0.9 x 2.1 m, lever handles both sides."""
    a = Asset("Door_InteriorLeaf")
    w, h, t = 0.88, 2.08, 0.044
    a.span(-t / 2, t / 2, -w, 0, 0.0, h, "Paint_Door", bevel=0.004)
    for z0, z1 in ((0.25, 0.95), (1.15, 1.9)):  # recessed panel mouldings
        for side in (-1, 1):
            a.span(side * t / 2 - 0.003, side * t / 2 + 0.003, -w + 0.14, -0.14, z0, z1, "Paint_Door", bevel=0.002)
    for side in (-1, 1):
        a.cylinder(0.03, 0.02, loc=(side * (t / 2 + 0.01), -w + 0.07, 1.0), material="Metal_Brushed", rot=(0, 90, 0))
        a.box((0.02, 0.13, 0.022), (side * (t / 2 + 0.035), -w + 0.115, 1.0), "Metal_Brushed", bevel=0.008)
    for z in (0.25, 1.05, 1.85):
        a.cylinder(0.01, 0.1, loc=(0, -0.005, z), material="Metal_Brushed")
    return a


def build_door_metal():
    """Steel back door with panic bar, 1.0 x 2.15 m."""
    a = Asset("Door_MetalLeaf")
    w, h, t = 0.98, 2.13, 0.05
    a.span(-t / 2, t / 2, -w, 0, 0.0, h, "Metal_PaintedGrey", bevel=0.006)
    a.span(-t / 2 - 0.01, -t / 2, -w + 0.1, -0.1, 0.95, 1.06, "Metal_Brushed", bevel=0.01)  # panic bar inside
    a.box((0.04, 0.03, 0.12), (t / 2 + 0.02, -w + 0.08, 1.0), "Metal_Brushed", bevel=0.01)
    a.span(t / 2, t / 2 + 0.004, -w + 0.05, -0.05, 0.02, 0.3, "Metal_Brushed")  # kick plate
    return a


def build_door_frame(width=0.9, height=2.1, name="DoorFrame_Interior"):
    """Casing around an interior opening. Origin = hinge side, bottom, in the wall centre."""
    a = Asset(name)
    c, wall = 0.07, P + 0.03
    a.span(-wall / 2, wall / 2, -width - c, -width, 0, height + c, "Paint_Trim", bevel=0.008)
    a.span(-wall / 2, wall / 2, 0, c, 0, height + c, "Paint_Trim", bevel=0.008)
    a.span(-wall / 2, wall / 2, -width - c, c, height, height + c, "Paint_Trim", bevel=0.008)
    return a


# ------------------------------------------------------------------ fixtures & lighting
def build_troffer():
    a = Asset("CeilingTroffer")
    a.span(-0.3, 0.3, -0.6, 0.6, -0.012, 0.09, "Metal_TBar", bevel=0.005)
    a.span(-0.27, 0.27, -0.57, 0.57, -0.016, -0.012, "Light_Troffer")
    return a


def build_security_dome():
    a = Asset("SecurityDome")
    a.cylinder(0.07, 0.02, loc=(0, 0, -0.01), material="Plastic_White")
    a.sphere(0.06, loc=(0, 0, -0.02), material="Glass_Dark", scale=(1, 1, 0.8))
    return a


def build_exit_sign():
    a = Asset("ExitSign")
    a.box((0.34, 0.05, 0.2), (0, 0, 0), "Plastic_White", bevel=0.01)
    a.quad(0.3, 0.15, loc=(0, -0.026, 0), material="ExitSign")
    a.quad(0.3, 0.15, loc=(0, 0.026, 0), rot=(0, 0, 180), material="ExitSign")
    return a


def build_neon_open():
    a = Asset("NeonOpen")
    a.box((0.92, 0.03, 0.47), (0, 0.02, 0), "Plastic_Black", bevel=0.01)
    a.quad(0.88, 0.44, loc=(0, 0.004, 0), material="Neon_Open")
    for x in (-0.38, 0.38):
        a.cylinder(0.003, 0.6, loc=(x, 0.02, 0.53), material="Metal_Chrome", segments=6)
    return a


def build_gooseneck():
    a = Asset("GooseneckLamp")
    a.cylinder(0.05, 0.03, loc=(0, -0.015, 0), material="Metal_PaintedBlack", rot=(90, 0, 0))
    pts = [(0, -0.03, 0)]
    for k in range(1, 9):
        t = k / 8
        pts.append((0, -0.03 - 0.55 * math.sin(t * math.pi / 2), 0.35 * math.sin(t * math.pi) - 0.05 * t))
    a.tube_path(pts, 0.018, "Metal_PaintedBlack", segments=10)
    a.cylinder(0.16, 0.14, loc=(0, -0.6, -0.05), material="Metal_PaintedBlack", radius2=0.05, rot=(-20, 0, 0))
    a.cylinder(0.14, 0.01, loc=(0, -0.62, -0.12), material="Light_Warm", rot=(-20, 0, 0))
    return a


def build_wallpack():
    a = Asset("WallPack")
    a.box((0.32, 0.18, 0.24), (0, -0.09, 0), "Metal_PaintedGrey", bevel=0.02)
    a.box((0.26, 0.01, 0.12), (0, -0.185, -0.04), "Light_Street", rot=(-25, 0, 0))
    return a


def build_downspout():
    a = Asset("Downspout")
    a.box((0.1, 0.075, PARAPET - 0.6), (0, -0.04, (PARAPET - 0.6) / 2 + 0.15), "Metal_PaintedGrey", bevel=0.01)
    a.box((0.1, 0.3, 0.075), (0, -0.14, 0.15), "Metal_PaintedGrey", bevel=0.01, rot=(-35, 0, 0))
    a.box((0.22, 0.24, 0.24), (0, -0.04, PARAPET - 0.35), "Metal_PaintedGrey", bevel=0.01)
    return a


def build_meter():
    a = Asset("ElectricMeter")
    a.box((0.36, 0.14, 0.5), (0, -0.07, 1.4), "Metal_PaintedGrey", bevel=0.015)
    a.cylinder(0.09, 0.08, loc=(0, -0.17, 1.45), material="Glass_Clear", rot=(90, 0, 0))
    a.box((0.06, 0.06, 1.3), (0.12, -0.04, 2.2), "Metal_PaintedGrey", bevel=0.01)
    a.box((0.06, 0.06, 1.0), (0.0, -0.04, 0.65), "Metal_PaintedGrey", bevel=0.01)
    return a


def build_roof_ac():
    a = Asset("RoofAC")
    a.box((1.4, 1.1, 0.9), (0, 0, 0.55), "Metal_PaintedGrey", bevel=0.03)
    a.box((1.5, 1.2, 0.1), (0, 0, 0.05), "Metal_PaintedBlack", bevel=0.01)
    a.cylinder(0.42, 0.05, loc=(0, 0, 1.02), material="Plastic_Black")
    for k in range(6):
        a.box((0.05, 0.8, 0.01), (-0.3 + k * 0.12, 0, 1.06), "Metal_PaintedGrey")
    for x in (-0.7, 0.7):
        for k in range(8):
            a.box((0.01, 0.9, 0.03), (x, 0, 0.25 + k * 0.08), "Metal_PaintedBlack")
    return a


# ------------------------------------------------------------------ showroom furniture
def build_display_case():
    """Glass jewelry counter, 1.8 x 0.6 x 1.0 m. Front (customer side) faces -Y."""
    a = Asset("DisplayCase")
    L, Dd = 1.8, 0.6
    a.span(-L / 2, L / 2, -Dd / 2 + 0.06, Dd / 2, 0.0, 0.08, "Rubber_Black")
    a.span(-L / 2, L / 2, -Dd / 2, Dd / 2, 0.08, 0.6, "Laminate_Black", bevel=0.01)
    a.span(-L / 2 - 0.01, L / 2 + 0.01, -Dd / 2 - 0.01, Dd / 2 + 0.01, 0.6, 0.63, "Wood_Counter", bevel=0.008)
    a.span(-L / 2 + 0.03, L / 2 - 0.03, -Dd / 2 + 0.03, Dd / 2 - 0.03, 0.63, 0.645, "Fabric_Velvet")
    for x in (-L / 2 + 0.012, L / 2 - 0.012):
        for y in (-Dd / 2 + 0.012, Dd / 2 - 0.012):
            a.span(x - 0.012, x + 0.012, y - 0.012, y + 0.012, 0.63, 1.0, "Metal_Aluminum")
    a.span(-L / 2, L / 2, -Dd / 2, Dd / 2, 0.99, 1.0, "Glass_Display")                     # top
    a.span(-L / 2 + 0.024, L / 2 - 0.024, -Dd / 2, -Dd / 2 + 0.008, 0.63, 0.99, "Glass_Display")  # front
    for x in (-L / 2, L / 2 - 0.008):
        a.span(x, x + 0.008, -Dd / 2 + 0.024, Dd / 2 - 0.024, 0.63, 0.99, "Glass_Display")
    a.span(-L / 2 + 0.03, L / 2 - 0.03, Dd / 2 - 0.01, Dd / 2, 0.63, 0.99, "Laminate_Black")      # staff side panel
    a.span(-L / 2 + 0.03, L / 2 - 0.03, -0.25, 0.25, 0.8, 0.808, "Glass_Display")                  # glass shelf
    a.span(-L / 2 + 0.03, L / 2 - 0.03, -Dd / 2 + 0.03, -Dd / 2 + 0.045, 0.975, 0.985, "LED_Strip")
    # Sliding staff doors on the back of the base.
    for x in (-0.45, 0.45):
        a.span(x - 0.42, x + 0.42, Dd / 2, Dd / 2 + 0.006, 0.12, 0.56, "Wood_Counter", bevel=0.003)
    # Merchandise: velvet ring trays, watches on pillows, chains.
    for i, x in enumerate((-0.55, 0.0, 0.55)):
        a.box((0.42, 0.26, 0.035), (x, -0.05, 0.662), "Fabric_Velvet", bevel=0.008)
        for r in range(3):
            for c in range(6):
                a.torus(0.011, 0.0032, loc=(x - 0.15 + c * 0.06, -0.12 + r * 0.07, 0.684), material="Metal_Chrome" if (r + c + i) % 3 else "Metal_Brushed", rot=(90, 0, 0), seg=12, ring=6)
    for k in range(4):
        x = -0.6 + k * 0.4
        a.box((0.09, 0.07, 0.05), (x, 0.0, 0.833), "Fabric_Velvet", bevel=0.015)
        a.cylinder(0.021, 0.012, loc=(x, -0.04, 0.85), material="Metal_Brushed", rot=(80, 0, 0))
        a.cylinder(0.017, 0.004, loc=(x, -0.047, 0.851), material="Glass_Clear", rot=(80, 0, 0))
    return a


def build_wall_case():
    """Tall glass wall cabinet, 1.2 x 0.45 x 2.1 m, front faces -Y."""
    a = Asset("WallCase")
    w, d, h = 1.2, 0.45, 2.1
    a.span(-w / 2, w / 2, -d / 2, d / 2, 0, 0.12, "Laminate_Black")
    a.span(-w / 2, w / 2, d / 2 - 0.02, d / 2, 0.12, h, "Laminate_Black")
    for x in (-w / 2, w / 2 - 0.03):
        a.span(x, x + 0.03, -d / 2, d / 2, 0.12, h, "Wood_Counter", bevel=0.004)
    a.span(-w / 2, w / 2, -d / 2, d / 2, h - 0.06, h, "Wood_Counter", bevel=0.006)
    for z in (0.6, 1.05, 1.5):
        a.span(-w / 2 + 0.03, w / 2 - 0.03, -d / 2 + 0.03, d / 2 - 0.02, z, z + 0.008, "Glass_Display")
    for x0 in (-w / 2 + 0.03, 0.0):
        a.span(x0, x0 + w / 2 - 0.03, -d / 2, -d / 2 + 0.008, 0.12, h - 0.06, "Glass_Display")
    a.span(-w / 2 + 0.03, w / 2 - 0.03, -d / 2 + 0.03, -d / 2 + 0.05, h - 0.08, h - 0.07, "LED_Strip")
    # Contents: watch boxes, a camera, a trophy, cigar box, binoculars.
    items = [(-0.35, 0.65, (0.16, 0.12, 0.09), "Plastic_Black"), (0.0, 0.65, (0.14, 0.1, 0.1), "Wood_Counter"), (0.33, 0.65, (0.2, 0.12, 0.12), "Metal_Brushed"),
             (-0.3, 1.1, (0.12, 0.1, 0.2), "Metal_Chrome"), (0.1, 1.1, (0.24, 0.14, 0.06), "Wood_Door"), (0.35, 1.1, (0.1, 0.1, 0.1), "Plastic_Black"),
             (-0.2, 1.55, (0.18, 0.12, 0.13), "Plastic_Grey"), (0.25, 1.55, (0.15, 0.15, 0.22), "Metal_Brushed")]
    for x, z, size, mat in items:
        a.box(size, (x, 0.0, z + 0.008 + size[2] / 2), mat, bevel=0.01)
    a.cylinder(0.05, 0.03, loc=(-0.45, 0.0, 0.135), material="Metal_Chrome")
    a.cylinder(0.02, 0.18, loc=(-0.45, 0.0, 0.24), material="Metal_Chrome")
    a.sphere(0.06, loc=(-0.45, 0.0, 0.36), material="Metal_Chrome")
    return a


def build_work_counter():
    a = Asset("WorkCounter")
    a.span(-0.8, 0.8, -0.3, 0.3, 0, 0.9, "Laminate_Black", bevel=0.008)
    a.span(-0.82, 0.82, -0.32, 0.32, 0.9, 0.94, "Wood_Counter", bevel=0.008)
    for x in (-0.4, 0.4):
        a.span(x - 0.36, x + 0.36, -0.305, -0.3, 0.1, 0.82, "Wood_Counter", bevel=0.003)
        a.box((0.12, 0.02, 0.02), (x, -0.315, 0.75), "Metal_Brushed", bevel=0.006)
    return a


def build_register():
    """POS terminal + cash drawer + receipt printer. Faces -Y (customer)."""
    a = Asset("Register")
    a.box((0.42, 0.42, 0.11), (0, 0, 0.055), "Plastic_Black", bevel=0.01)
    a.box((0.06, 0.06, 0.18), (0, 0.06, 0.2), "Plastic_Black", bevel=0.01)
    a.box((0.38, 0.03, 0.26), (0, 0.04, 0.38), "Plastic_Black", bevel=0.012, rot=(-15, 0, 0))
    a.box((0.34, 0.004, 0.21), (0, 0.022, 0.38), "Glass_Dark", rot=(-15, 0, 0))
    a.box((0.14, 0.18, 0.12), (0.3, 0.0, 0.06), "Plastic_White", bevel=0.015)
    a.box((0.1, 0.1, 0.06), (-0.12, -0.32, 0.03), "Plastic_Black", bevel=0.01)  # card reader
    return a


def build_guitar_electric():
    """Solid-body electric, hung face-out (front faces -Y). Origin at the hang point (headstock)."""
    a = Asset("Guitar_Electric")
    body = []
    for k in range(40):
        t = 2 * math.pi * k / 40
        r = 0.2 + 0.03 * math.cos(2 * t) - 0.02 * math.cos(3 * t)
        x = r * math.cos(t) * (1.0 if math.cos(t) >= 0 else 0.95)
        z = 0.24 * math.sin(t) + (0.03 * math.cos(t) if math.sin(t) > 0.5 else 0)
        if math.sin(t) > 0.75 and abs(math.cos(t)) < 0.35:  # cutaway horns
            z -= 0.06
        body.append((x, z))
    a.prism(body, 0.045, loc=(0, 0, -1.0), material="Guitar_Body", bevel=0.008)
    a.box((0.055, 0.025, 0.62), (0, 0.0, -0.55), "Wood_Neck", bevel=0.008)
    a.box((0.06, 0.004, 0.6), (0, -0.014, -0.55), "Wood_Door")
    a.box((0.085, 0.018, 0.19), (0.012, 0.0, -0.13), "Guitar_Body", bevel=0.01, rot=(0, 8, 0))
    for k in range(6):
        a.cylinder(0.006, 0.03, loc=(0.045, -0.012, -0.06 - k * 0.028), material="Metal_Chrome", rot=(0, 90, 0), segments=8)
    for z in (-0.95, -1.05):
        a.box((0.075, 0.012, 0.022), (0, -0.026, z), "Plastic_Black", bevel=0.004)
    a.box((0.07, 0.01, 0.025), (0, -0.026, -1.15), "Metal_Chrome", bevel=0.004)
    for k, (x, z) in enumerate(((0.1, -1.08), (0.13, -1.14), (0.1, -1.18))):
        a.cylinder(0.014, 0.02, loc=(x, -0.03, z), material="Metal_Chrome", rot=(90, 0, 0), segments=12)
    a.box((0.03, 0.04, 0.04), (0, 0.03, 0.0), "Metal_PaintedBlack", bevel=0.008)  # wall hanger
    return a


def build_guitar_acoustic():
    a = Asset("Guitar_Acoustic")
    body = []
    for k in range(48):
        t = 2 * math.pi * k / 48
        z = 0.25 * math.sin(t)
        waist = 0.16 + 0.06 * math.sin(t) ** 2 * (1 if math.sin(t) < 0 else 0.4) - 0.045 * math.cos(2 * t) * 0
        lower = 0.2 if math.sin(t) < 0 else 0.155
        r = lower - 0.035 * math.exp(-((math.sin(t) - 0.15) ** 2) / 0.02)
        body.append((r * math.cos(t) * 1.0, z))
    a.prism(body, 0.1, loc=(0, 0.02, -1.02), material="Guitar_Sunburst", bevel=0.01)
    a.cylinder(0.045, 0.003, loc=(0, -0.031, -0.93), material="Plastic_Black", rot=(90, 0, 0), segments=24)
    a.torus(0.05, 0.004, loc=(0, -0.031, -0.93), material="Wood_Counter", rot=(90, 0, 0), seg=24, ring=6)
    a.box((0.12, 0.012, 0.025), (0, -0.033, -1.12), "Wood_Door", bevel=0.004)
    a.box((0.05, 0.025, 0.6), (0, 0.0, -0.5), "Wood_Neck", bevel=0.008)
    a.box((0.08, 0.018, 0.17), (0, 0.0, -0.12), "Wood_Door", bevel=0.01)
    for side in (-1, 1):
        for k in range(3):
            a.cylinder(0.006, 0.03, loc=(side * 0.05, 0.0, -0.07 - k * 0.04), material="Metal_Chrome", rot=(0, 90, 0), segments=8)
    a.box((0.03, 0.04, 0.04), (0, 0.03, 0.0), "Metal_PaintedBlack", bevel=0.008)
    return a


def build_amp():
    a = Asset("Amp")
    a.box((0.56, 0.27, 0.46), (0, 0, 0.23), "Plastic_Black", bevel=0.02)
    a.span(-0.25, 0.25, -0.137, -0.13, 0.04, 0.36, "Fabric_Grille")
    a.span(-0.27, 0.27, -0.14, -0.12, 0.37, 0.44, "Metal_Brushed")
    for k in range(6):
        a.cylinder(0.012, 0.02, loc=(-0.2 + k * 0.06, -0.15, 0.405), material="Plastic_Black", rot=(90, 0, 0), segments=12)
    a.box((0.18, 0.03, 0.025), (0, 0, 0.475), "Plastic_Black", bevel=0.01)
    for x in (-0.24, 0.24):
        for y in (-0.1, 0.1):
            a.cylinder(0.02, 0.02, loc=(x, y, 0.0), material="Rubber_Black", segments=10)
    return a


def build_slatwall():
    a = Asset("SlatwallPanel")
    a.span(-0.6, 0.6, -0.02, 0.0, 0.1, 2.5, "Slatwall_White")
    return a


def build_wall_shelf():
    """Steel wall shelving 1.2 x 0.45 x 2.1 m, front faces -Y."""
    a = Asset("WallShelf")
    w, d = 1.2, 0.45
    for x in (-w / 2 + 0.02, w / 2 - 0.02):
        for y in (-d / 2 + 0.02, d / 2 - 0.02):
            a.box((0.035, 0.035, 2.1), (x, y, 1.05), "Metal_PaintedGrey", bevel=0.004)
    for z in (0.12, 0.58, 1.04, 1.5, 1.96):
        a.box((w, d, 0.025), (0, 0, z), "Metal_PaintedGrey", bevel=0.004)
        a.box((w, 0.01, 0.06), (0, -d / 2, z + 0.01), "Metal_PaintedGrey", bevel=0.003)
    a.span(-w / 2, w / 2, d / 2 - 0.006, d / 2, 0.1, 2.1, "Metal_PaintedGrey")
    return a


def build_gondola():
    """Double-sided island shelving, 1.2 x 0.9 x 1.5 m with a pegboard spine."""
    a = Asset("Gondola")
    w, d = 1.2, 0.9
    a.span(-w / 2, w / 2, -d / 2, d / 2, 0, 0.12, "Metal_PaintedGrey", bevel=0.008)
    a.span(-w / 2, w / 2, -0.03, 0.03, 0.12, 1.5, "Pegboard")
    for x in (-w / 2, w / 2 - 0.04):
        a.span(x, x + 0.04, -0.05, 0.05, 0.12, 1.52, "Metal_PaintedGrey", bevel=0.005)
    for side in (-1, 1):
        for z in (0.45, 0.9):
            a.span(-w / 2, w / 2, min(side * 0.04, side * d / 2), max(side * 0.04, side * d / 2), z, z + 0.02, "Metal_PaintedGrey", bevel=0.004)
    return a


def build_tv_flat():
    """42-inch flatscreen on its stand, screen faces -Y. Screen slot can be overridden."""
    a = Asset("TV_Flat")
    w, h = 0.96, 0.56
    a.box((w, 0.04, h), (0, 0, 0.12 + h / 2), "Plastic_Black", bevel=0.006)
    a.span(-w / 2 + 0.012, w / 2 - 0.012, -0.0205, -0.02, 0.132, 0.108 + h, "Screen_Off")
    a.box((0.06, 0.03, 0.12), (0, 0.03, 0.08), "Plastic_Black", bevel=0.006)
    a.box((0.32, 0.18, 0.016), (0, 0.02, 0.008), "Plastic_Black", bevel=0.006)
    return a


def build_tv_wall():
    """65-inch wall-mounted TV (weather channel), screen faces -Y, origin at its centre."""
    a = Asset("TV_Wall")
    w, h = 1.45, 0.83
    a.box((w, 0.05, h), (0, 0, 0), "Plastic_Black", bevel=0.006)
    a.quad(w - 0.024, h - 0.024, loc=(0, -0.0255, 0), material="Screen_Weather")
    a.box((0.4, 0.05, 0.3), (0, 0.05, 0), "Metal_PaintedBlack")
    return a


def build_tv_crt():
    a = Asset("TV_CRT")
    a.box((0.56, 0.48, 0.46), (0, 0.02, 0.23), "Plastic_Grey", bevel=0.04)
    a.box((0.42, 0.02, 0.32), (-0.04, -0.225, 0.25), "Glass_Dark", bevel=0.02)
    for k in range(3):
        a.cylinder(0.012, 0.02, loc=(0.22, -0.23, 0.32 - k * 0.07), material="Plastic_Black", rot=(90, 0, 0), segments=10)
    return a


def build_speaker():
    a = Asset("SpeakerTower")
    a.box((0.24, 0.3, 1.0), (0, 0, 0.5), "Wood_Door", bevel=0.01)
    for z, r in ((0.85, 0.035), (0.68, 0.075), (0.45, 0.075), (0.22, 0.075)):
        a.cylinder(r, 0.02, loc=(0, -0.155, z), material="Plastic_Black", rot=(90, 0, 0), segments=20)
        a.sphere(r * 0.35, loc=(0, -0.165, z), material="Plastic_Grey", scale=(1, 0.4, 1), segments=12, rings=6)
    return a


def build_console():
    a = Asset("GameConsole")
    a.box((0.39, 0.26, 0.08), (0, 0, 0.04), "Plastic_White", bevel=0.02)
    a.box((0.37, 0.24, 0.01), (0, 0, 0.083), "Plastic_Black", bevel=0.004)
    a.box((0.15, 0.1, 0.05), (0.3, 0, 0.025), "Plastic_Black", bevel=0.02)
    return a


def build_laptop():
    a = Asset("Laptop")
    a.box((0.34, 0.24, 0.018), (0, 0, 0.009), "Metal_Brushed", bevel=0.006)
    return a


def build_tool_case():
    a = Asset("ToolCase")
    a.box((0.46, 0.34, 0.12), (0, 0, 0.06), "Plastic_Case", bevel=0.02)
    a.box((0.46, 0.005, 0.01), (0, -0.172, 0.06), "Plastic_Black")
    a.box((0.14, 0.03, 0.03), (0, -0.19, 0.08), "Plastic_Black", bevel=0.01)
    for x in (-0.15, 0.15):
        a.box((0.04, 0.02, 0.04), (x, -0.176, 0.06), "Metal_Brushed", bevel=0.006)
    return a


def build_drill():
    a = Asset("PowerDrill")
    a.box((0.2, 0.06, 0.07), (0.0, 0, 0.21), "Plastic_Case", bevel=0.02)
    a.box((0.05, 0.05, 0.14), (-0.02, 0, 0.12), "Plastic_Black", bevel=0.015, rot=(0, -12, 0))
    a.box((0.1, 0.08, 0.06), (-0.025, 0, 0.03), "Plastic_Black", bevel=0.015)
    a.cylinder(0.022, 0.06, loc=(0.13, 0, 0.21), material="Metal_Brushed", rot=(0, 90, 0), segments=12)
    return a


def build_outboard():
    """Used outboard motor on a wooden stand: a very Gulf Coast pawn shop item."""
    a = Asset("OutboardMotor")
    for x in (-0.3, 0.3):
        a.box((0.06, 0.6, 0.06), (x, 0, 0.03), "Wood_Door", bevel=0.01)
        a.box((0.06, 0.06, 1.0), (x, 0.2, 0.5), "Wood_Door", bevel=0.01)
    a.box((0.72, 0.1, 0.08), (0, 0.2, 1.0), "Wood_Door", bevel=0.01)
    a.box((0.12, 0.16, 0.16), (0, 0.12, 1.0), "Metal_PaintedBlack", bevel=0.02)  # clamp bracket
    a.box((0.42, 0.55, 0.5), (0, -0.12, 1.33), "Plastic_White", bevel=0.09)        # cowling
    a.box((0.43, 0.56, 0.04), (0, -0.12, 1.12), "Plastic_Black", bevel=0.01)
    a.box((0.16, 0.22, 0.62), (0, -0.05, 0.78), "Metal_PaintedBlack", bevel=0.03)  # midsection
    a.box((0.12, 0.42, 0.14), (0, -0.1, 0.42), "Metal_PaintedBlack", bevel=0.04)   # gearcase
    a.box((0.02, 0.3, 0.16), (0, -0.05, 0.3), "Metal_PaintedBlack", bevel=0.006)   # skeg
    a.cylinder(0.04, 0.12, loc=(0, -0.34, 0.42), material="Metal_Brushed", rot=(90, 0, 0), segments=14)
    for k in range(3):
        ang = k * 120
        a.box((0.17, 0.012, 0.08), (0.08 * math.cos(math.radians(ang)), -0.4, 0.42 + 0.08 * math.sin(math.radians(ang))), "Metal_Brushed", bevel=0.005, rot=(0, -ang, 0))
    a.tube_path([(0.0, 0.18, 1.2), (0.0, 0.45, 1.25)], 0.02, "Plastic_Black")  # tiller
    return a


def build_dive_tank():
    a = Asset("DiveTank")
    a.cylinder(0.09, 0.56, loc=(0, 0, 0.33), material="Metal_Safe", segments=24)
    a.sphere(0.09, loc=(0, 0, 0.61), material="Metal_Safe", scale=(1, 1, 0.5))
    a.sphere(0.09, loc=(0, 0, 0.05), material="Metal_Safe", scale=(1, 1, 0.45))
    a.cylinder(0.025, 0.06, loc=(0, 0, 0.67), material="Metal_Chrome", segments=12)
    a.cylinder(0.02, 0.06, loc=(0.03, 0, 0.69), material="Metal_Chrome", rot=(0, 90, 0), segments=12)
    a.cylinder(0.022, 0.012, loc=(0, 0, 0.71), material="Plastic_Black", segments=12)
    a.cylinder(0.092, 0.05, loc=(0, 0, 0.45), material="Plastic_Black", segments=24)
    return a


def build_dive_helmet():
    """Vintage hard-hat diving helmet on a wooden base (nickel, not brass)."""
    a = Asset("DiveHelmet")
    a.box((0.42, 0.42, 0.06), (0, 0, 0.03), "Wood_Door", bevel=0.01)
    a.cylinder(0.2, 0.1, loc=(0, 0, 0.11), material="Metal_Chrome", radius2=0.17, segments=32)
    a.sphere(0.17, loc=(0, 0, 0.3), material="Metal_Chrome", segments=32, rings=16)
    for ang in (-90, 0, 180):
        r = math.radians(ang)
        loc = (math.cos(r) * 0.165, math.sin(r) * 0.165, 0.3)
        a.torus(0.055, 0.014, loc=loc, material="Metal_Brushed", rot=(90, 0, ang + 90), seg=20, ring=8)
        a.cylinder(0.05, 0.01, loc=loc, material="Glass_Dark", rot=(90, 0, ang + 90), segments=20)
    a.torus(0.045, 0.012, loc=(0, 0, 0.47), material="Metal_Brushed", seg=20, ring=8)
    return a


def build_jukebox():
    a = Asset("Jukebox")
    a.box((0.9, 0.62, 1.25), (0, 0, 0.625), "Wood_Door", bevel=0.03)
    a.cylinder(0.45, 0.62, loc=(0, 0, 1.25), material="Wood_Door", rot=(90, 0, 0), segments=40)
    a.span(-0.36, 0.36, -0.32, -0.3, 0.75, 1.2, "Glass_Clear")
    a.cylinder(0.36, 0.02, loc=(0, -0.31, 1.25), material="Glass_Clear", rot=(90, 0, 0), segments=40)
    a.torus(0.4, 0.025, loc=(0, -0.31, 1.25), material="Light_Warm", rot=(90, 0, 0), seg=40, ring=8)
    for x in (-0.42, 0.42):
        a.box((0.04, 0.02, 1.1), (x, -0.31, 0.6), "Light_Warm", bevel=0.01)
    a.span(-0.36, 0.36, -0.32, -0.3, 0.12, 0.6, "Fabric_Grille")
    a.span(-0.3, 0.3, -0.32, -0.31, 0.65, 0.72, "Metal_Chrome")
    return a


def build_potted_palm():
    a = Asset("PottedPalm")
    a.cylinder(0.24, 0.5, loc=(0, 0, 0.25), material="Plastic_Grey", radius2=0.2, segments=28)
    a.cylinder(0.22, 0.02, loc=(0, 0, 0.49), material="Mulch", segments=28)
    for k in range(7):
        ang = k * 51.4 + 20
        r = math.radians(ang)
        a.cylinder(0.012, 0.6, loc=(math.cos(r) * 0.03, math.sin(r) * 0.03, 0.78), material="PalmTrunk", rot=(6 * math.sin(r), -6 * math.cos(r), 0), segments=8)
        a.frond(0.85, 0.42, (math.cos(r) * 0.05, math.sin(r) * 0.05, 1.05), ang, 45 - (k % 2) * 25, 70)
    return a


def build_floor_mat():
    a = Asset("FloorMat")
    a.box((1.5, 0.9, 0.012), (0, 0, 0.006), "Rubber_Mat", bevel=0.004)
    return a


# ------------------------------------------------------------------ office, storage, staff areas
def build_desk():
    a = Asset("Desk")
    a.box((1.5, 0.75, 0.035), (0, 0, 0.745), "Wood_Counter", bevel=0.006)
    a.box((0.42, 0.68, 0.72), (0.5, 0.0, 0.36), "Metal_PaintedGrey", bevel=0.008)
    for k in range(3):
        a.box((0.38, 0.01, 0.2), (0.5, -0.345, 0.14 + k * 0.23), "Metal_PaintedGrey", bevel=0.004)
        a.box((0.12, 0.02, 0.015), (0.5, -0.36, 0.2 + k * 0.23), "Metal_Brushed", bevel=0.005)
    a.box((0.03, 0.68, 0.72), (-0.72, 0, 0.36), "Metal_PaintedGrey", bevel=0.006)
    a.box((1.0, 0.02, 0.45), (-0.2, 0.33, 0.5), "Metal_PaintedGrey", bevel=0.004)
    # Clutter: papers, a mug, a ledger, a phone.
    a.box((0.3, 0.22, 0.012), (-0.35, -0.12, 0.769), "Paper", rot=(0, 0, 8))
    a.box((0.22, 0.3, 0.03), (-0.55, 0.15, 0.778), "Leather_Brown", bevel=0.006, rot=(0, 0, -5))
    a.cylinder(0.04, 0.1, loc=(0.45, 0.2, 0.813), material="Porcelain_White", segments=16)
    a.box((0.2, 0.22, 0.06), (0.62, -0.1, 0.792), "Plastic_Black", bevel=0.015)
    return a


def build_office_chair():
    a = Asset("OfficeChair")
    a.box((0.5, 0.48, 0.08), (0, 0, 0.48), "Fabric_Seat", bevel=0.03)
    a.box((0.46, 0.07, 0.55), (0, 0.24, 0.85), "Fabric_Seat", bevel=0.03, rot=(-8, 0, 0))
    a.cylinder(0.025, 0.3, loc=(0, 0, 0.3), material="Metal_Chrome", segments=12)
    for k in range(5):
        ang = math.radians(k * 72)
        a.box((0.3, 0.04, 0.03), (math.cos(ang) * 0.15, math.sin(ang) * 0.15, 0.08), "Plastic_Black", bevel=0.01, rot=(0, 0, math.degrees(ang)))
        a.sphere(0.03, loc=(math.cos(ang) * 0.29, math.sin(ang) * 0.29, 0.03), material="Plastic_Black", segments=10, rings=6)
    for x in (-0.27, 0.27):
        a.box((0.04, 0.3, 0.03), (x, 0.0, 0.68), "Plastic_Black", bevel=0.01)
        a.box((0.03, 0.03, 0.18), (x, 0.05, 0.59), "Plastic_Black", bevel=0.008)
    return a


def build_filing_cabinet():
    a = Asset("FilingCabinet")
    a.box((0.46, 0.7, 1.32), (0, 0, 0.66), "Metal_PaintedGrey", bevel=0.01)
    for k in range(4):
        z = 0.18 + k * 0.32
        a.box((0.42, 0.012, 0.29), (0, -0.351, z), "Metal_PaintedGrey", bevel=0.006)
        a.box((0.14, 0.03, 0.025), (0, -0.37, z + 0.08), "Metal_Brushed", bevel=0.008)
        a.box((0.07, 0.006, 0.035), (0, -0.36, z + 0.03), "Paper")
    return a


def build_safe():
    a = Asset("Safe")
    a.box((0.8, 0.72, 1.3), (0, 0, 0.67), "Metal_Safe", bevel=0.03)
    a.box((0.66, 0.04, 1.12), (0, -0.37, 0.69), "Metal_Safe", bevel=0.015)
    a.cylinder(0.08, 0.04, loc=(0.0, -0.405, 0.95), material="Metal_Chrome", rot=(90, 0, 0), segments=32)
    a.cylinder(0.05, 0.02, loc=(0.0, -0.43, 0.95), material="Plastic_Black", rot=(90, 0, 0), segments=24)
    for k in range(3):
        ang = k * 120
        r = math.radians(ang)
        a.box((0.03, 0.03, 0.14), (0.0 + 0.09 * math.cos(r) * 0.0, -0.42, 0.62), "Metal_Chrome", bevel=0.01, rot=(0, ang, 0))
    a.cylinder(0.035, 0.05, loc=(0, -0.42, 0.62), material="Metal_Chrome", rot=(90, 0, 0), segments=16)
    for z in (0.3, 1.05):
        a.cylinder(0.025, 0.12, loc=(-0.36, -0.37, z), material="Metal_Chrome", segments=12)
    a.box((0.84, 0.76, 0.04), (0, 0, 0.02), "Metal_PaintedBlack", bevel=0.01)
    return a


def build_lockbox_body():
    a = Asset("Lockbox_Body")
    a.box((0.4, 0.26, 0.1), (0, 0, 0.05), "Metal_PaintedBlack", bevel=0.008)
    a.span(-0.18, 0.18, -0.11, 0.11, 0.08, 0.1001, "Fabric_Velvet")
    a.box((0.06, 0.012, 0.04), (0, -0.135, 0.07), "Metal_Chrome", bevel=0.004)
    # What Rosa kept: the dive watch, the phone, the keys, the envelope.
    a.cylinder(0.022, 0.012, loc=(-0.1, 0.0, 0.106), material="Metal_Brushed", segments=20)
    a.box((0.025, 0.1, 0.006), (-0.1, 0.0, 0.103), "Rubber_Black")
    a.box((0.075, 0.15, 0.009), (0.02, 0.01, 0.105), "Plastic_Black", bevel=0.004)
    a.box((0.13, 0.09, 0.006), (0.11, 0.0, 0.112), "Paper", rot=(0, 0, 10))
    a.torus(0.015, 0.003, loc=(-0.02, -0.07, 0.104), material="Metal_Chrome", seg=12, ring=6)
    return a


def build_lockbox_lid():
    """Lid hinged along its back edge: origin at the hinge, lid extends toward -Y."""
    a = Asset("Lockbox_Lid")
    a.box((0.4, 0.26, 0.03), (0, -0.13, 0.015), "Metal_PaintedBlack", bevel=0.008)
    a.box((0.08, 0.02, 0.012), (0, -0.25, 0.034), "Metal_Chrome", bevel=0.004)
    return a


def build_monitor():
    a = Asset("CCTVMonitor")
    a.box((0.52, 0.05, 0.34), (0, 0, 0.3), "Plastic_Black", bevel=0.008)
    a.quad(0.49, 0.31, loc=(0, -0.0255, 0.3), material="Screen_CCTV")
    a.box((0.05, 0.05, 0.13), (0, 0.04, 0.08), "Plastic_Black", bevel=0.01)
    a.box((0.22, 0.16, 0.015), (0, 0.03, 0.008), "Plastic_Black", bevel=0.006)
    return a


def build_desk_lamp():
    a = Asset("DeskLamp")
    a.cylinder(0.08, 0.02, loc=(0, 0, 0.01), material="Metal_PaintedBlack", segments=20)
    a.tube_path([(0, 0, 0.02), (0.03, 0.0, 0.3), (0.2, 0.0, 0.42)], 0.01, "Metal_PaintedBlack", segments=8)
    a.cylinder(0.08, 0.12, loc=(0.24, 0, 0.38), material="Metal_PaintedBlack", radius2=0.03, rot=(0, 30, 0), segments=20)
    a.sphere(0.03, loc=(0.25, 0, 0.35), material="Light_Warm", segments=12, rings=6)
    return a


def build_corkboard():
    a = Asset("CorkBoard")
    a.box((1.2, 0.03, 0.9), (0, 0, 0), "Wood_Counter", bevel=0.008)
    a.quad(1.14, 0.84, loc=(0, -0.016, 0), material="CorkBoard")
    return a


def build_storage_shelf():
    """Heavy steel storage rack 1.8 x 0.6 x 2.4 m with particle-board decks, front faces -Y."""
    a = Asset("StorageShelf")
    w, d = 1.8, 0.6
    for x in (-w / 2 + 0.04, w / 2 - 0.04):
        for y in (-d / 2 + 0.04, d / 2 - 0.04):
            a.box((0.07, 0.07, 2.4), (x, y, 1.2), "Metal_Rack", bevel=0.006)
    for z in (0.15, 0.9, 1.65, 2.35):
        for y in (-d / 2 + 0.04, d / 2 - 0.04):
            a.box((w, 0.05, 0.1), (0, y, z), "Metal_Rack", bevel=0.006)
        a.box((w - 0.1, d - 0.1, 0.02), (0, 0, z + 0.055), "Wood_Board")
    return a


def build_box(name, size, label=True):
    a = Asset(name)
    a.box(size, (0, 0, size[2] / 2), "Cardboard", bevel=0.006)
    a.box((size[0] + 0.002, 0.05, 0.002), (0, 0, size[2] + 0.001), "Tape")
    if label:
        a.box((0.12, 0.002, 0.08), (size[0] * 0.2, -size[1] / 2 - 0.001, size[2] * 0.6), "Paper")
    return a


def build_bin():
    a = Asset("PlasticBin")
    a.box((0.6, 0.4, 0.3), (0, 0, 0.15), "Plastic_Grey", bevel=0.03)
    a.box((0.63, 0.43, 0.04), (0, 0, 0.32), "Plastic_Case", bevel=0.015)
    return a


def build_toilet():
    a = Asset("Toilet")
    a.box((0.38, 0.22, 0.38), (0, 0.22, 0.6), "Porcelain_White", bevel=0.04)
    a.cylinder(0.12, 0.38, loc=(0, -0.05, 0.19), material="Porcelain_White", radius2=0.16, segments=24)
    a.sphere(0.2, loc=(0, -0.12, 0.38), material="Porcelain_White", scale=(0.9, 1.2, 0.18), segments=24, rings=10)
    a.box((0.06, 0.03, 0.02), (-0.15, 0.24, 0.8), "Metal_Chrome", bevel=0.008)
    return a


def build_sink():
    a = Asset("WallSink")
    a.box((0.5, 0.42, 0.18), (0, -0.21, 0.78), "Porcelain_White", bevel=0.04)
    a.tube_path([(0, -0.04, 0.87), (0, -0.04, 0.95), (0, -0.16, 0.95)], 0.012, "Metal_Chrome")
    a.cylinder(0.03, 0.4, loc=(0, -0.05, 0.5), material="Metal_Chrome", segments=12)
    a.box((0.44, 0.02, 0.6), (0, -0.01, 1.5), "Mirror", bevel=0.005)
    a.box((0.28, 0.12, 0.36), (0.5, -0.06, 1.35), "Plastic_White", bevel=0.02)
    return a


def build_kitchenette():
    a = Asset("Kitchenette")
    a.box((1.8, 0.6, 0.88), (0, 0, 0.44), "Wood_Door", bevel=0.008)
    a.box((1.82, 0.62, 0.04), (0, 0, 0.9), "Laminate_Grey", bevel=0.006)
    a.span(-0.5, 0.0, -0.22, 0.2, 0.86, 0.921, "Metal_Brushed")
    a.tube_path([(-0.25, 0.25, 0.92), (-0.25, 0.25, 1.15), (-0.25, 0.05, 1.15)], 0.012, "Metal_Chrome")
    for x in (-0.45, 0.0, 0.45):
        a.box((0.42, 0.01, 0.7), (x, -0.3, 0.42), "Wood_Door", bevel=0.004)
    # Microwave and coffee maker on the counter.
    a.box((0.5, 0.38, 0.3), (0.55, 0.05, 1.07), "Plastic_Black", bevel=0.02)
    a.box((0.32, 0.01, 0.2), (0.5, -0.145, 1.07), "Glass_Dark")
    a.box((0.2, 0.25, 0.36), (0.15, 0.1, 1.1), "Plastic_Black", bevel=0.02)
    a.cylinder(0.065, 0.12, loc=(0.15, 0.03, 0.98), material="Glass_Clear", segments=16)
    return a


def build_mini_fridge():
    a = Asset("MiniFridge")
    a.box((0.5, 0.55, 0.85), (0, 0, 0.425), "Plastic_White", bevel=0.02)
    a.box((0.48, 0.015, 0.83), (0, -0.28, 0.425), "Plastic_White", bevel=0.01)
    a.box((0.03, 0.04, 0.3), (0.2, -0.3, 0.55), "Metal_Chrome", bevel=0.01)
    return a


def build_water_heater():
    a = Asset("WaterHeater")
    a.cylinder(0.28, 1.4, loc=(0, 0, 0.72), material="Plastic_White", segments=28)
    a.cylinder(0.25, 0.04, loc=(0, 0, 1.44), material="Metal_Brushed", segments=28)
    for x in (-0.1, 0.1):
        a.cylinder(0.02, 0.8, loc=(x, 0, 1.84), material="Metal_Copper", segments=10)
    return a


def build_water_cooler():
    a = Asset("WaterCooler")
    a.box((0.32, 0.32, 0.95), (0, 0, 0.475), "Plastic_White", bevel=0.02)
    a.cylinder(0.13, 0.42, loc=(0, 0, 1.17), material="Glass_Water", segments=24)
    a.box((0.14, 0.03, 0.06), (0, -0.17, 0.75), "Plastic_Grey", bevel=0.01)
    return a


# ------------------------------------------------------------------ street
def build_ground():
    """The shop's own parcel: side parking lot, alleys, the vacant lot east and the planter.
    Streets, sidewalks and the lots beyond belong to the Las Palmas street mesh."""
    a = Asset("Lot_Ground")
    a.span(-14, -0.05, 0.0, 27, -0.3, -0.02, "Asphalt_Lot")       # parking lot
    a.span(16.05, 20, 0.0, 22, -0.3, -0.02, "Asphalt_Lot")         # side alley
    a.span(-14, 30, 22, 27, -0.3, -0.02, "Asphalt_Lot")            # rear alley
    a.span(20, 30, 0.0, 22, -0.3, -0.01, "Grass")                  # vacant lot east
    a.span(-0.05, 0.0, 0.0, 22.0, -0.3, -0.02, "Concrete_Curb")
    a.span(-9.0, -5.0, 9.5, 12.5, -0.02, 0.13, "Concrete_Curb", bevel=0.03)
    a.span(-8.85, -5.15, 9.65, 12.35, 0.13, 0.135, "Mulch")
    return a


def build_road_markings():
    """Parking stalls in the shop's lot (street markings are in the Las Palmas mesh)."""
    a = Asset("RoadMarkings")
    for k in range(6):
        x = -13.5 + k * 2.6
        a.span(x, x + 0.1, 15.0, 20.5, -0.019, -0.015, "Paint_White")
    return a


def build_wheel_stop():
    a = Asset("WheelStop")
    a.box((1.8, 0.15, 0.1), (0, 0, 0.05), "Concrete_Curb", bevel=0.02)
    return a


def build_streetlight():
    """Octagonal concrete pole with a mast arm and an LED cobra head (8.5 m)."""
    a = Asset("StreetLight")
    a.cylinder(0.16, 0.5, loc=(0, 0, 0.25), material="Concrete_Curb", segments=8)
    a.cylinder(0.13, 8.0, loc=(0, 0, 4.4), material="Concrete_Pole", radius2=0.08, segments=8)
    a.tube_path([(0, 0, 8.0), (0, -0.6, 8.35), (0, -2.2, 8.5)], 0.045, "Metal_PaintedGrey", segments=10)
    a.box((0.32, 0.75, 0.14), (0, -2.45, 8.45), "Metal_PaintedGrey", bevel=0.04)
    a.box((0.26, 0.55, 0.01), (0, -2.5, 8.375), "Light_Street")
    return a


def build_palm_tree(height=7.0, name="PalmTree"):
    """Sabal palm (Florida's state tree): fibrous trunk with leaf boots, 16 frond cards."""
    a = Asset(name)
    seg = 10
    pts = [(0.05 * math.sin(k * 0.7), 0.04 * math.cos(k * 0.5), height * k / seg) for k in range(seg + 1)]
    for k in range(seg):
        (x0, y0, z0), (x1, y1, z1) = pts[k], pts[k + 1]
        r0 = 0.2 - 0.04 * (k / seg)
        a.cylinder(r0, z1 - z0 + 0.02, loc=((x0 + x1) / 2, (y0 + y1) / 2, (z0 + z1) / 2), material="PalmTrunk", radius2=r0 - 0.004, segments=12)
        if k >= seg - 3:  # criss-cross leaf boots near the crown
            for j in range(4):
                ang = j * 90 + k * 45
                r = math.radians(ang)
                a.box((0.08, 0.2, 0.04), (x0 + math.cos(r) * r0, y0 + math.sin(r) * r0, z0 + 0.25), "PalmTrunk", rot=(35, 0, ang + 90), bevel=0.01)
    top = Vector_like(pts[-1])
    a.sphere(0.24, loc=top, material="PalmTrunk", scale=(1, 1, 0.8), segments=12, rings=8)
    # 18 arched fronds in three tiers: young upright ones, a level ring, and old drooping ones.
    for j in range(18):
        tier = j % 3
        ang = j * 20.0 + tier * 7.0
        lift, droop, length = ((55, 45, 2.3), (25, 70, 2.7), (0, 95, 2.6))[tier]
        a.frond(length, 1.15, (top[0], top[1], top[2] + 0.05), ang, lift, droop)
    return a


def Vector_like(p):
    return (p[0], p[1], p[2])


def build_tree_grate():
    a = Asset("TreeGrate")
    a.span(-0.75, 0.75, -0.75, 0.75, -0.05, 0.0, "Mulch")
    for x0, x1, y0, y1 in ((-0.8, 0.8, -0.8, -0.72), (-0.8, 0.8, 0.72, 0.8), (-0.8, -0.72, -0.72, 0.72), (0.72, 0.8, -0.72, 0.72)):
        a.span(x0, x1, y0, y1, -0.01, 0.012, "Metal_PaintedBlack")
    return a


def build_bus_stop():
    a = Asset("BusStop")
    a.box((1.8, 0.45, 0.05), (0, 0, 0.47), "Wood_Board", bevel=0.01)
    a.box((1.8, 0.05, 0.4), (0, 0.22, 0.8), "Wood_Board", bevel=0.01, rot=(-10, 0, 0))
    for x in (-0.8, 0.8):
        a.box((0.06, 0.4, 0.45), (x, 0.0, 0.225), "Metal_PaintedBlack", bevel=0.01)
        a.box((0.06, 0.06, 0.5), (x, 0.22, 0.75), "Metal_PaintedBlack", bevel=0.01)
    a.cylinder(0.04, 2.9, loc=(1.3, -0.1, 1.45), material="Metal_Brushed", segments=12)
    a.box((0.32, 0.02, 0.48), (1.3, -0.13, 2.55), "Metal_Brushed", bevel=0.005)
    a.quad(0.3, 0.45, loc=(1.3, -0.141, 2.55), material="BusStopSign")
    a.quad(0.3, 0.45, loc=(1.3, -0.119, 2.55), rot=(0, 0, 180), material="BusStopSign")
    return a


def build_street_sign():
    a = Asset("StreetSignPole")
    a.cylinder(0.04, 3.2, loc=(0, 0, 1.6), material="Metal_Brushed", segments=12)
    a.box((1.1, 0.02, 0.28), (0.5, 0, 3.0), "Metal_Brushed", bevel=0.004)
    a.quad(1.08, 0.26, loc=(0.5, -0.011, 3.0), material="StreetSign_Flores")
    a.quad(1.08, 0.26, loc=(0.5, 0.011, 3.0), rot=(0, 0, 180), material="StreetSign_Flores")
    a.box((0.02, 0.8, 0.28), (0, 0.4, 3.3), "Metal_Brushed", bevel=0.004)
    a.quad(0.78, 0.26, loc=(0.011, 0.4, 3.3), rot=(0, 0, 90), material="StreetSign_8th")
    a.quad(0.78, 0.26, loc=(-0.011, 0.4, 3.3), rot=(0, 0, -90), material="StreetSign_8th")
    return a


def build_hydrant():
    a = Asset("FireHydrant")
    a.cylinder(0.13, 0.08, loc=(0, 0, 0.04), material="Paint_Red", segments=16)
    a.cylinder(0.11, 0.5, loc=(0, 0, 0.33), material="Paint_Red", segments=16)
    a.sphere(0.115, loc=(0, 0, 0.58), material="Paint_Red", scale=(1, 1, 0.7), segments=16, rings=8)
    a.cylinder(0.03, 0.06, loc=(0, 0, 0.68), material="Paint_Red", segments=5)
    for ang in (0, 180, 270):
        r = math.radians(ang)
        a.cylinder(0.045, 0.1, loc=(math.cos(r) * 0.13, math.sin(r) * 0.13, 0.42), material="Paint_Red", rot=(0, 90, ang), segments=12)
    return a


def build_trash_bin():
    a = Asset("TrashBin")
    a.cylinder(0.3, 0.9, loc=(0, 0, 0.45), material="Metal_PaintedBlack", segments=24)
    a.cylinder(0.33, 0.12, loc=(0, 0, 0.96), material="Metal_PaintedBlack", radius2=0.2, segments=24)
    a.cylinder(0.27, 0.86, loc=(0, 0, 0.47), material="Plastic_Black", segments=24, caps=False)
    return a


def build_dumpster():
    a = Asset("Dumpster")
    a.box((1.9, 1.2, 1.2), (0, 0, 0.68), "Paint_Dumpster", bevel=0.03)
    a.box((1.95, 1.25, 0.08), (0, 0.0, 1.32), "Plastic_Black", bevel=0.02, rot=(4, 0, 0))
    for x in (-0.8, 0.8):
        for y in (-0.45, 0.45):
            a.cylinder(0.06, 0.05, loc=(x, y, 0.06), material="Rubber_Black", rot=(90, 0, 0), segments=12)
    a.box((2.1, 0.08, 0.08), (0, -0.62, 1.0), "Paint_Dumpster", bevel=0.01)
    return a


def build_dev_sign():
    """Billboard on the cleared lot across the street: Varga's development."""
    a = Asset("DevBillboard")
    for x in (-2.4, 2.4):
        a.box((0.15, 0.15, 4.2), (x, 0.05, 2.1), "Wood_Board", bevel=0.01)
    a.box((6.2, 0.1, 2.6), (0, 0, 3.3), "Wood_Board", bevel=0.01)
    a.quad(6.0, 2.4, loc=(0, -0.051, 3.3), material="Sign_Meridian")
    return a


ALL = [
    build_shell, build_drop_ceiling, build_storefront, build_awning, build_door_glass, build_door_interior, build_door_metal,
    lambda: build_door_frame(0.9, 2.1, "DoorFrame_Interior"), lambda: build_door_frame(0.8, 2.1, "DoorFrame_Narrow"),
    build_troffer, build_security_dome, build_exit_sign, build_neon_open, build_gooseneck, build_wallpack, build_downspout, build_meter,
    build_roof_ac, build_display_case, build_wall_case, build_work_counter, build_register, build_guitar_electric, build_guitar_acoustic,
    build_amp, build_slatwall, build_wall_shelf, build_gondola, build_tv_flat, build_tv_wall, build_tv_crt, build_speaker, build_console,
    build_laptop, build_tool_case, build_drill, build_outboard, build_dive_tank, build_dive_helmet, build_jukebox, build_potted_palm,
    build_floor_mat, build_desk, build_office_chair, build_filing_cabinet, build_safe, build_lockbox_body, build_lockbox_lid, build_monitor,
    build_desk_lamp, build_corkboard, build_storage_shelf,
    lambda: build_box("Box_Small", (0.35, 0.3, 0.25)), lambda: build_box("Box_Medium", (0.5, 0.4, 0.4)), lambda: build_box("Box_Large", (0.7, 0.5, 0.5)),
    build_bin, build_toilet, build_sink, build_kitchenette, build_mini_fridge, build_water_heater, build_water_cooler,
    build_ground, build_road_markings, build_wheel_stop, build_streetlight, lambda: build_palm_tree(7.0, "PalmTree"),
    lambda: build_palm_tree(5.2, "PalmTree_Short"), build_tree_grate, build_bus_stop, build_street_sign, build_hydrant, build_trash_bin,
    build_dumpster, build_dev_sign,
]
