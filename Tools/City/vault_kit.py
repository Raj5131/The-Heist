"""The Meridian Pavilion's vault level, built underground (40 m down, out of sight of the city), plus the
pieces the game moves at runtime (the vault door, the crown, the ledger case) and the cast's shoes.

Local frame of the vault level: metres, x east, y north, z up, floor at 0; placed at ORIGIN (city frame).
  Service stairs  x -1.6..1.6, y 4..18.5   top landing (z 4.5) at the north end, 25 steps down to the south
  Corridor        x -1.2..1.2, y -4..4
  Antechamber     x -5..5,     y -14..-4   the round vault door in its south wall
  Vault           x -4..4,     y -22.8..-14.8   gold, the Delphine Crown on its plinth, Varga's ledger
  Old tunnel      east out of the vault, then south 56 m to the storm-drain stairs (up to z 4.5 at y -84.5)
The game teleports Eli between the surface and the two landings (service stair door, storm drain).
"""
import math

ORIGIN = (-592.0, 180.0, -40.0)
STORE = (-592.0, 180.0, -55.0)            # runtime-only meshes are parked here (exported, never seen)
KIOSK = (-595.0, 198.4)                    # the service-stair door on the forecourt (door faces south)
DRAIN = (-600.0, 100.0)                    # the storm drain on the promenade where the tunnel comes up

# Points the game uses (local frame): Eli arrives on these landings, the door, the loot, the exit hatch.
TOP_LANDING = (0.0, 17.0, 4.5)
EXIT_LANDING = (7.0, -83.0, 4.5)
VAULT_DOOR_HINGE = (-1.75, -14.05, 1.8)
CROWN = (0.0, -18.8, 1.02)
LEDGER = (2.6, -21.0, 0.92)

WALL, CONC, FLOOR, STEEL, GREY, BLACK = "Concrete_Raw", "Concrete_Raw", "Concrete_Floor", "Metal_Brushed", "Metal_PaintedGrey", "Metal_PaintedBlack"


def wall_x(a, x0, x1, y, z0, z1, mat=WALL, t=0.3, holes=()):
    """A wall along x centred on y, with rectangular holes (hx0, hx1, hz0, hz1)."""
    _wall(a, x0, x1, z0, z1, holes, lambda u0, u1, w0, w1: a.span(u0, u1, y - t / 2, y + t / 2, w0, w1, mat))


def wall_y(a, y0, y1, x, z0, z1, mat=WALL, t=0.3, holes=()):
    _wall(a, y0, y1, z0, z1, holes, lambda u0, u1, w0, w1: a.span(x - t / 2, x + t / 2, u0, u1, w0, w1, mat))


def _wall(a, u0, u1, z0, z1, holes, put):
    hs = sorted(holes)
    u = u0
    for h0, h1, hz0, hz1 in hs:
        if h0 > u + 0.01:
            put(u, h0, z0, z1)
        if hz0 > z0 + 0.01:
            put(h0, h1, z0, hz0)
        if hz1 < z1 - 0.01:
            put(h0, h1, hz1, z1)
        u = h1
    if u1 > u + 0.01:
        put(u, u1, z0, z1)


def slab(a, x0, x1, y0, y1, z, mat, t=0.3):
    a.span(x0, x1, y0, y1, z - t, z, mat)


def light_bar(a, x, y, z, length=1.2, along="y", mat="Light_Emergency"):
    """A caged ceiling fitting: steel housing with a glowing strip."""
    sx, sy = (0.22, length) if along == "y" else (length, 0.22)
    a.box((sx + 0.06, sy + 0.06, 0.08), (x, y, z - 0.04), GREY)
    a.box((sx, sy, 0.03), (x, y, z - 0.095), mat)


def stairs(a, x0, x1, y_top, z_top, n, rise, run, direction):
    """n solid steps descending from (y_top, z_top) along direction (-1 south, +1 north)."""
    for i in range(n):
        ya, yb = y_top + direction * i * run, y_top + direction * (i + 1) * run
        top = z_top - (i + 1) * rise
        a.span(x0, x1, min(ya, yb), max(ya, yb), -0.3, top, FLOOR)
        ny = ya if direction < 0 else ya       # nosing on the step's high edge
        a.span(x0 + 0.05, x1 - 0.05, min(ny, ny + direction * 0.05), max(ny, ny + direction * 0.05), top - 0.01, top + 0.012, STEEL)


def handrail(a, x, y_top, z_top, y_bot, z_bot):
    a.tube_path([(x, y_top + 0.4 * (1 if y_top > y_bot else -1), z_top + 0.9), (x, y_top, z_top + 0.9), (x, y_bot, z_bot + 0.9),
                 (x, y_bot - 0.4 * (1 if y_top > y_bot else -1), z_bot + 0.9)], 0.025, STEEL, segments=8)


def vault_level(Asset):
    """The architecture: one mesh (collision from the triangles)."""
    a = Asset("Vault_Level")
    # ---- service stairs: top landing (north), 25 steps down to the south, lower landing
    slab(a, -1.6, 1.6, 15.0, 18.5, 4.5, FLOOR)
    a.span(-1.6, 1.6, 15.0, 18.5, -0.3, 4.2, CONC)                 # fill under the landing
    stairs(a, -1.3, 1.3, 15.0, 4.5, 25, 0.18, 0.3, -1)
    slab(a, -1.6, 1.6, 4.0, 7.6, 0.0, FLOOR)
    for x in (-1.45, 1.45):
        handrail(a, x, 15.0, 4.5, 7.5, 0.0)
    wall_y(a, 4.0, 18.5, -1.75, -0.3, 7.9)
    wall_y(a, 4.0, 18.5, 1.75, -0.3, 7.9)
    wall_x(a, -1.9, 1.9, 18.65, -0.3, 7.9)
    wall_x(a, -1.9, 1.9, 3.85, -0.3, 7.9, holes=[(-1.2, 1.2, 0.0, 3.0)])
    slab(a, -1.9, 1.9, 3.7, 18.8, 7.9, CONC)
    a.box((0.9, 0.06, 2.1), (0.0, 18.47, 5.55), "Metal_PaintedGrey")   # the door Eli came in by (top landing)
    a.box((0.06, 0.12, 0.12), (0.3, 18.42, 5.5), STEEL)
    for z, y in ((7.85, 16.5), (7.85, 11.0), (7.85, 6.0)):
        light_bar(a, 0.0, y, z, 1.0)
    # ---- corridor
    slab(a, -1.2, 1.2, -4.0, 4.0, 0.0, FLOOR)
    slab(a, -1.35, 1.35, -4.0, 4.0, 3.3, CONC)
    wall_y(a, -4.0, 4.0, -1.35, -0.3, 3.3)
    wall_y(a, -4.0, 4.0, 1.35, -0.3, 3.3)
    for y in (2.0, -2.0):
        light_bar(a, 0.0, y, 3.0, 1.0)
    a.tube_path([(-1.12, 3.9, 2.7), (-1.12, -3.9, 2.7)], 0.07, GREY)       # conduit
    a.tube_path([(-1.05, 3.9, 2.5), (-1.05, -3.9, 2.5)], 0.04, STEEL)
    # ---- antechamber
    slab(a, -5.0, 5.0, -14.0, -4.0, 0.0, FLOOR)
    slab(a, -5.15, 5.15, -14.9, -3.85, 4.8, CONC)
    wall_y(a, -14.0, -4.0, -5.15, -0.3, 4.8)
    wall_y(a, -14.0, -4.0, 5.15, -0.3, 4.8)
    wall_x(a, -5.3, 5.3, -4.0, -0.3, 4.8, holes=[(-1.2, 1.2, 0.0, 3.0)])
    # the vault wall: 0.8 m of steel-faced concrete, a square opening the round door closes
    wall_x(a, -5.3, 5.3, -14.4, -0.3, 4.8, GREY, t=0.8, holes=[(-1.5, 1.5, 0.05, 3.55)])
    a.torus(1.95, 0.14, loc=(0.0, -13.98, 1.8), material=STEEL, rot=(90, 0, 0), seg=48, ring=10)
    a.torus(2.2, 0.06, loc=(0.0, -13.97, 1.8), material="Metal_Chrome", rot=(90, 0, 0), seg=48, ring=8)
    for ang in range(0, 360, 30):                                          # bolts round the frame
        r = math.radians(ang)
        a.cylinder(0.05, 0.08, loc=(2.08 * math.cos(r), -13.95, 1.8 + 2.08 * math.sin(r)), material="Metal_Chrome", rot=(90, 0, 0), segments=10)
    a.box((1.0, 0.08, 0.6), (2.9, -13.96, 1.6), BLACK)                      # the door's control panel
    a.box((0.8, 0.02, 0.12), (2.9, -13.92, 1.75), "Signal_Red")
    # guard post: desk, monitors, a chair
    a.span(3.2, 4.9, -9.0, -5.0, 0.0, 0.9, GREY)
    a.span(3.15, 4.95, -9.05, -4.95, 0.9, 0.95, BLACK)
    for y in (-8.2, -7.0, -5.8):
        a.box((0.08, 1.0, 0.62), (4.6, y, 1.35), BLACK)
        a.box((0.02, 0.92, 0.54), (4.55, y, 1.35), "Screen_CCTV")
    a.box((0.55, 0.55, 0.06), (2.6, -7.0, 0.48), BLACK)
    a.box((0.06, 0.55, 0.6), (2.32, -7.0, 0.8), BLACK)
    for x, y in ((-3.5, -6.0), (3.5, -12.0), (-3.5, -12.0)):
        light_bar(a, x, y, 4.5, 1.6)
    for y in (-11.0, -9.0, -7.0):
        a.tube_path([(-4.95, y, 0.0), (-4.95, y, 4.5)], 0.06, GREY)       # risers
    # ---- the vault
    slab(a, -4.0, 4.0, -22.8, -14.8, 0.0, "Metal_PaintedBlack")
    slab(a, -4.15, 4.15, -22.95, -14.8, 4.0, GREY)
    wall_y(a, -22.95, -14.8, -4.15, -0.3, 4.0, GREY)
    wall_y(a, -22.95, -14.8, 4.15, -0.3, 4.0, GREY, holes=[(-19.5, -17.5, 0.0, 2.5)])
    wall_x(a, -4.3, 4.3, -22.95, -0.3, 4.0, GREY)
    # safe-deposit boxes on the back wall
    for i in range(10):
        for j in range(6):
            x = -3.6 + i * 0.5
            if x > 1.1:
                continue
            a.box((0.46, 0.06, 0.4), (x + 0.25, -22.76, 0.4 + j * 0.44), STEEL, bevel=0.01)
            a.box((0.08, 0.03, 0.05), (x + 0.25, -22.72, 0.4 + j * 0.44), "Metal_Chrome")
    # gold: racks along both side walls, stacked bars
    for x0 in (-3.95, 3.25):
        for k in range(4):
            y0 = -21.6 + k * 1.55
            if x0 > 0 and -19.6 < y0 + 1.3 and y0 < -17.4:
                continue                                                    # keep the tunnel door clear
            for shelf in (0.35, 1.05, 1.75):
                a.span(x0, x0 + 0.7, y0, y0 + 1.3, shelf - 0.04, shelf, STEEL)
                for r_ in range(3):
                    for c_ in range(5):
                        bx = x0 + 0.12 + r_ * 0.22
                        by = y0 + 0.12 + c_ * 0.24
                        a.box((0.18, 0.08, 0.06), (bx, by, shelf + 0.03), "Metal_Gold", bevel=0.01)
                        if (r_ + c_) % 2 == 0:
                            a.box((0.18, 0.08, 0.06), (bx, by, shelf + 0.09), "Metal_Gold", bevel=0.01)
            for px in (x0 + 0.03, x0 + 0.67):
                for py in (y0 + 0.03, y0 + 1.27):
                    a.span(px - 0.025, px + 0.025, py - 0.025, py + 0.025, 0.0, 2.1, STEEL)
    # the crown's plinth, a velvet cushion, a glass case and a light above it
    a.span(-0.5, 0.5, -19.3, -18.3, 0.0, 0.95, BLACK)
    a.span(-0.55, 0.55, -19.35, -18.25, 0.95, 0.98, "Metal_Gold")
    a.box((0.56, 0.56, 0.05), (0.0, -18.8, 1.0), "Fabric_Velvet", bevel=0.02)
    a.span(-0.45, 0.45, -19.25, -18.35, 0.98, 1.72, "Glass_Display")
    a.box((0.6, 0.6, 0.04), (0.0, -18.8, 3.96), "Light_Gold")
    # the archive: Varga's ledger lives in a steel case on the reading table
    a.span(1.9, 3.3, -21.45, -20.55, 0.86, 0.9, STEEL)
    for lx in (1.95, 3.25):
        for ly in (-21.4, -20.6):
            a.span(lx - 0.03, lx + 0.03, ly - 0.03, ly + 0.03, 0.0, 0.86, STEEL)
    a.span(1.5, 3.9, -22.75, -22.2, 0.0, 2.0, GREY)                     # archive cabinets
    for i in range(4):
        for j in range(4):
            a.box((0.5, 0.03, 0.04), (1.8 + i * 0.6, -22.18, 0.3 + j * 0.48), "Metal_Chrome")
    for x, y in ((-2.4, -16.5), (2.4, -16.5), (-2.4, -21.0)):
        light_bar(a, x, y, 3.7, 1.2, mat="Light_Gold")
    # ---- the old service tunnel: east out of the vault, then south to the storm-drain stairs
    slab(a, 4.15, 8.0, -19.5, -17.5, 0.0, FLOOR)
    slab(a, 4.15, 8.15, -19.65, -17.35, 2.7, CONC)
    wall_x(a, 4.15, 8.15, -17.35, -0.3, 2.7)
    wall_y(a, -19.5, -17.2, 8.15, -0.3, 2.7)
    slab(a, 6.0, 8.0, -74.0, -19.5, 0.0, FLOOR)
    slab(a, 5.85, 8.15, -74.0, -19.5, 2.7, CONC)
    wall_y(a, -74.0, -17.35, 5.85, -0.3, 2.7, holes=[(-19.5, -17.5, 0.0, 2.5)])
    wall_y(a, -74.0, -19.5, 8.15, -0.3, 2.7)
    a.span(6.0, 8.0, -74.0, -19.5, 0.0, 0.015, "Glass_Water")             # standing water down the middle
    for y in range(-70, -20, 8):
        light_bar(a, 7.0, y, 2.4, 0.9)
    a.tube_path([(5.98, -19.8, 2.1), (5.98, -73.8, 2.1)], 0.16, "Metal_PaintedGrey")
    a.tube_path([(5.98, -19.8, 1.7), (5.98, -73.8, 1.7)], 0.09, STEEL)
    a.tube_path([(8.02, -19.8, 2.3), (8.02, -73.8, 2.3)], 0.05, BLACK)
    # storm-drain stairs: up to the south, landing, ladder and the hatch overhead
    stairs(a, 6.0, 8.0, -81.5, 4.5, 25, 0.18, 0.3, 1)                   # steps rise toward -81.5
    slab(a, 5.4, 8.6, -84.5, -81.5, 4.5, FLOOR)
    a.span(5.4, 8.6, -84.5, -81.5, -0.3, 4.2, CONC)
    wall_y(a, -84.7, -74.0, 5.85, -0.3, 7.9)
    wall_y(a, -84.7, -74.0, 8.15, -0.3, 7.9)
    wall_x(a, 5.7, 8.3, -84.65, -0.3, 7.9)
    slab(a, 5.7, 8.3, -84.8, -74.0, 7.9, CONC)
    for x in (6.15, 7.85):
        handrail(a, x, -81.5, 4.5, -74.0, 0.0)
    for k in range(9):                                                   # ladder up to the hatch
        a.tube_path([(6.6, -84.4, 4.8 + k * 0.32), (7.4, -84.4, 4.8 + k * 0.32)], 0.02, STEEL, segments=6)
    for x in (6.6, 7.4):
        a.tube_path([(x, -84.4, 4.6), (x, -84.4, 7.7)], 0.025, STEEL, segments=6)
    a.cylinder(0.45, 0.1, loc=(7.0, -84.0, 7.85), material=STEEL, segments=24)
    for z, y in ((7.85, -82.5), (7.85, -77.0)):
        light_bar(a, 7.0, y, z, 0.9)
    return a


def vault_door(Asset):
    """The round door, built round its hinge (local origin = hinge, closed it lies along +x, faces -y)."""
    a = Asset("Vault_DoorBig")
    a.cylinder(1.75, 0.55, loc=(1.75, 0.0, 0.0), material=GREY, rot=(90, 0, 0), segments=48)
    a.cylinder(1.45, 0.07, loc=(1.75, 0.31, 0.0), material=STEEL, rot=(90, 0, 0), segments=48)
    a.torus(1.62, 0.05, loc=(1.75, 0.3, 0.0), material="Metal_Chrome", rot=(90, 0, 0), seg=48, ring=8)
    for ang in range(0, 360, 24):                                         # locking bolts round the rim
        r = math.radians(ang)
        a.cylinder(0.09, 0.4, loc=(1.75 + 1.72 * math.cos(r), 0.0, 1.72 * math.sin(r)), material="Metal_Chrome",
                   rot=(0, 90, -ang), segments=12)
    for z in (-1.0, 1.0):                                                 # hinge barrels
        a.cylinder(0.14, 0.6, loc=(0.0, 0.0, z), material=STEEL, segments=16)
    a.cylinder(0.2, 0.12, loc=(2.85, 0.36, 0.55), material=BLACK, rot=(90, 0, 0), segments=24)   # the dial housing
    return a


def vault_wheel(Asset):
    a = Asset("Vault_WheelBig")
    a.torus(0.55, 0.05, material="Metal_Chrome", rot=(90, 0, 0), seg=32, ring=8)
    a.cylinder(0.12, 0.16, material="Metal_Chrome", rot=(90, 0, 0), segments=16)
    for k in range(4):
        ang = k * 45
        a.box((1.1, 0.05, 0.05), (0, 0, 0), "Metal_Chrome", rot=(0, ang, 0))
    return a


def crown(Asset):
    """The Delphine Crown: gold band, points with pearls, gems, a velvet cap."""
    a = Asset("Vault_Crown")
    a.cylinder(0.11, 0.06, loc=(0, 0, 0.03), material="Metal_Gold", segments=32)
    a.torus(0.11, 0.012, loc=(0, 0, 0.0), material="Metal_Gold", seg=32, ring=8)
    a.torus(0.11, 0.01, loc=(0, 0, 0.06), material="Metal_Gold", seg=32, ring=8)
    a.sphere(0.095, loc=(0, 0, 0.07), material="Fabric_Velvet", scale=(1, 1, 0.75), segments=20, rings=10)
    for k in range(8):
        ang = math.radians(k * 45)
        x, y = 0.112 * math.cos(ang), 0.112 * math.sin(ang)
        a.cylinder(0.018, 0.1, loc=(x, y, 0.11), material="Metal_Gold", radius2=0.004, segments=8)
        a.sphere(0.012, loc=(x, y, 0.165), material="Plastic_White", segments=10, rings=6)
        a.sphere(0.014, loc=(1.03 * x, 1.03 * y, 0.03), material="Gem_Ruby" if k % 2 else "Gem_Emerald", segments=10, rings=6)
    for k in range(2):
        a.torus(0.06, 0.008, loc=(0, 0, 0.14), material="Metal_Gold", rot=(90, 0, k * 90), seg=24, ring=6)
    a.sphere(0.022, loc=(0, 0, 0.21), material="Metal_Gold", segments=12, rings=8)
    a.box((0.012, 0.012, 0.05), (0, 0, 0.245), "Metal_Gold")
    a.box((0.04, 0.012, 0.012), (0, 0, 0.255), "Metal_Gold")
    return a


def ledger_case(Asset):
    a = Asset("Vault_LedgerCase")
    a.box((0.5, 0.36, 0.11), (0, 0, 0.055), "Metal_Aluminum", bevel=0.015)
    a.box((0.52, 0.02, 0.02), (0, 0, 0.055), BLACK)
    a.box((0.16, 0.03, 0.03), (0, -0.19, 0.08), BLACK)
    for x in (-0.15, 0.15):
        a.box((0.04, 0.025, 0.03), (x, -0.185, 0.06), "Metal_Chrome")
    return a


def tunnel_gate(Asset):
    """Steel bars across the tunnel door until the vault is open (the game slides them away)."""
    a = Asset("Vault_TunnelGate")
    a.span(-0.03, 0.03, -1.0, 1.0, 0.0, 2.5, GREY)
    for k in range(9):
        a.span(-0.05, 0.05, -0.95 + k * 0.237, -0.92 + k * 0.237, 0.0, 2.5, STEEL)
    return a


def kiosk(Asset):
    """The service-stair head-house on the forecourt: concrete box, steel door facing south, a sign."""
    a = Asset("Vault_Kiosk")
    a.span(-1.3, 1.3, -1.0, 1.0, 0.0, 2.8, "Concrete_White")
    a.span(-1.4, 1.4, -1.1, 1.1, 2.8, 2.95, "Metal_PaintedGrey")
    a.box((1.0, 0.06, 2.2), (0.0, -1.03, 1.1), "Metal_PaintedGrey")
    a.box((0.06, 0.08, 0.14), (0.35, -1.08, 1.05), STEEL)
    a.box((0.9, 0.03, 0.22), (0.0, -1.04, 2.45), "Plastic_Black")
    a.box((0.82, 0.02, 0.06), (0.0, -1.06, 2.45), "Light_Emergency")
    return a


def drain_hatch(Asset):
    a = Asset("Vault_DrainHatch")
    a.cylinder(0.55, 0.06, loc=(0, 0, 0.0), material=BLACK, segments=28)
    a.cylinder(0.48, 0.07, loc=(0, 0, 0.005), material=STEEL, segments=28)
    for k in range(-3, 4):
        a.box((0.04, 0.85 * math.sqrt(max(0.0, 1 - (k / 3.6) ** 2)), 0.02), (k * 0.12, 0, 0.04), BLACK)
    return a


def sneaker(Asset):
    """A low sneaker, built with its origin on the ground under the ankle, toe toward -y (game +Y).
    Extruded outlines (their faces always point out): sole, upper, toe cap, heel counter, collar."""
    a = Asset("Cast_Sneaker")
    heel, toe, W = 0.085, -0.215, 0.056       # Blender y of heel and toe (toe forward = -y), half width

    def outline(scale_w, y0, y1, n=16):
        pts = []
        for i in range(n):
            t = i / (n - 1)
            y = y0 + (y1 - y0) * t
            u = (y - heel) / (toe - heel)                     # 0 at the heel, 1 at the toe
            w = W * scale_w * (0.80 + 0.20 * math.sin(math.pi * min(1.0, u * 1.25))) * (0.82 if u > 0.9 else 1.0)
            pts.append((w, y))
        right = pts
        left = [(-x, y) for x, y in reversed(pts)]
        return right + left
    a.extrude_xy(outline(1.0, heel, toe), 0.0, 0.032, "Plastic_White")                      # sole
    a.extrude_xy(outline(0.93, heel - 0.004, toe + 0.012), 0.032, 0.072, "Plastic_Case")    # upper, toe box
    a.extrude_xy(outline(0.88, heel - 0.006, -0.02), 0.072, 0.118, "Plastic_Case")         # upper round the ankle
    a.extrude_xy(outline(0.8, -0.03, -0.12), 0.072, 0.082, "Plastic_White")                # laces
    a.extrude_xy(outline(0.9, heel + 0.002, heel - 0.035), 0.0, 0.125, "Plastic_White")     # heel counter
    return a


def build(place, finish, Asset):
    ox, oy, oz = ORIGIN
    place(finish(vault_level(Asset)), ox, oy, oz, 0.0, cull=0, shadow=True)
    place(finish(kiosk(Asset)), KIOSK[0], KIOSK[1], 0.0, 0.0, cull=0)
    place(finish(drain_hatch(Asset)), DRAIN[0], DRAIN[1], 0.0, 0.0, cull=300, collision="none")
    # Runtime pieces: exported and imported like everything else, parked out of sight below the vault.
    sx, sy, sz = STORE
    for k, builder in enumerate((vault_door, vault_wheel, crown, ledger_case, tunnel_gate, sneaker)):
        place(finish(builder(Asset)), sx + k * 5.0, sy, sz, 0.0, cull=0, shadow=False, collision="none")
