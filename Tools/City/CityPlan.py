"""Port Alamar city plan: streets, blocks, districts and what stands on every block (data only).

City frame: metres from the city centre, x east, y north (see Docs/CITY_DESIGN.md).
The Las Palmas street built by BuildLasPalmas.py uses the pawn-shop frame, which is this
frame shifted by SHOP_ORIGIN; LP_EXTENT is that street's footprint in the city frame and is
left alone by the city generator (its roads join it edge to edge).

Shared by BuildCity.py (geometry, layout), MakeCityTextures.py (signs) and, later, the map/minimap.
Everything is deterministic: the same plan always produces the same city.
"""
import math
import random

SHOP_ORIGIN = (180.0, 10.0)
LP_EXTENT = (20.0, 340.0, -42.0, 46.0)        # x0, x1, y0, y1 of the existing Las Palmas street

SHORE_X = -610.0                               # seawall along the bay (water to the west)
# Playable area this pass (x0, x1, y0, y1): the seawall, and the far curbs of 12th St, Pelican St
# and Royal Palm Ave. The edge streets themselves are walkable; the blocks beyond are backdrop.
PLAY = (-610.0, 569.5, -241.4, 339.4)
BACKDROP = (-610.0, 760.0, -420.0, 560.0)      # massing beyond the edge, so streets never end in a void
CURB = 0.16

# Coast (Stage 3): the land is a peninsula; Calusa Bay wraps it on every side. LAND is the
# coastline (x0, x1, y0, y1); between BACKDROP and LAND is a low strip of shore land.
LAND = (SHORE_X, 920.0, -560.0, 700.0)
WATER_Z = -1.2                                 # bay surface (m)
SWIM_LIMIT = 260.0                             # how far from the coast a swimmer may go (m)
ISLAND = (-1560.0, -1360.0, -1600.0, 1700.0)   # Gulf Strand barrier island on the horizon


class Street:
    """A straight street. axis 'x' runs east-west at y = c; axis 'y' runs north-south at x = c."""

    def __init__(self, name, axis, c, width, sidewalk=3.5, lo=None, hi=None, median=0.0, kind="local", parking=False, signal=False):
        self.name, self.axis, self.c, self.width = name, axis, c, width
        self.sidewalk, self.median, self.kind, self.parking, self.signal = sidewalk, median, kind, parking, signal
        self.lo, self.hi = lo, hi

    @property
    def a0(self):
        return self.c - self.width / 2

    @property
    def a1(self):
        return self.c + self.width / 2


# East-west streets (y = c)
EW = [
    Street("Pelican St", "x", -232.0, 12.0, 3.34),
    Street("Gulf St", "x", -116.0, 12.0, 3.34),
    Street("Avenida Flores", "x", 0.345, 11.99, 3.5, kind="arterial", parking=True, signal=True),
    Street("Coral Way", "x", 112.0, 14.0, 3.5, kind="collector", parking=True, signal=True),
    Street("Hibiscus St", "x", 222.0, 12.0, 3.34),
    Street("Royal Palm Ave", "x", 330.0, 12.0, 3.34),
    Street("Meridian Blvd", "x", 432.0, 22.0, 3.5, median=4.0, kind="arterial", signal=True),
]
# North-south streets (x = c)
NS = [
    Street("Bayshore Dr", "y", -570.0, 22.0, 4.0, median=4.0, kind="arterial", signal=True),
    Street("Calusa Blvd", "y", -462.0, 24.0, 4.0, median=5.0, kind="arterial", signal=True),
    Street("Tarpon Ave", "y", -355.0, 12.0, 3.5, parking=True),
    Street("Mangrove Ave", "y", -250.0, 12.0, 3.5, parking=True),
    Street("Heron Ave", "y", -150.0, 12.0, 3.5),
    Street("Coquina Ave", "y", -66.0, 12.0, 3.34),
    Street("7th St", "y", 12.0, 12.0, 3.34),
    Street("8th St", "y", 158.0, 12.0, 3.34),
    Street("9th St", "y", 250.0, 12.0, 3.34),
    Street("10th St", "y", 349.66, 12.0, 3.34),
    Street("11th St", "y", 442.0, 12.0, 3.34),
    Street("12th St", "y", 560.0, 12.0, 3.34),
    Street("Route 19", "y", 680.0, 30.0, 3.5, median=6.0, kind="arterial", signal=True),
]
STREETS = EW + NS
for s in NS:
    s.lo, s.hi = BACKDROP[2], BACKDROP[3]
for s in EW:  # east-west streets start at Bayshore Drive (the waterfront strip is continuous)
    s.lo, s.hi = NS[0].a0, BACKDROP[1]


def street(name):
    return next(s for s in STREETS if s.name == name)


def intersections():
    """(ew, ns, x, y) for every crossing inside the backdrop."""
    out = []
    for e in EW:
        for n in NS:
            if e.lo <= n.c <= e.hi and n.lo <= e.c <= n.hi:
                out.append((e, n, n.c, e.c))
    return out


# --------------------------------------------------------------------------- blocks
class Block:
    """The land between four streets, from curb to curb (the pad includes the sidewalk ring)."""

    def __init__(self, i, j, x0, x1, y0, y1, streets):
        self.i, self.j = i, j
        self.x0, self.x1, self.y0, self.y1 = x0, x1, y0, y1
        self.streets = streets            # dict side -> Street ('W', 'E', 'S', 'N'), None = no street
        self.sidewalk = {k: (s.sidewalk + CURB if s else 0.0) for k, s in streets.items()}

    @property
    def inner(self):
        """Building land inside the sidewalk ring."""
        sw = self.sidewalk
        return (self.x0 + sw["W"], self.x1 - sw["E"], self.y0 + sw["S"], self.y1 - sw["N"])

    @property
    def centre(self):
        return ((self.x0 + self.x1) / 2, (self.y0 + self.y1) / 2)

    @property
    def district(self):
        cx, cy = self.centre
        if cx < -20:
            return "Bayfront"
        return "LasPalmas"

    @property
    def playable(self):
        cx, cy = self.centre
        return PLAY[0] <= cx <= PLAY[1] and PLAY[2] <= cy <= PLAY[3]

    def overlaps_lp(self):
        x0, x1, y0, y1 = LP_EXTENT
        return self.x0 < x1 and self.x1 > x0 and self.y0 < y1 and self.y1 > y0


def blocks():
    """Every block between consecutive streets inside the backdrop (row-major, south to north)."""
    xs = sorted(NS, key=lambda s: s.c)
    ys = sorted(EW, key=lambda s: s.c)
    out = []
    # The waterfront strip between the seawall and Bayshore Drive is its own column (-1).
    cols = [(None, xs[0])] + list(zip(xs[:-1], xs[1:])) + [(xs[-1], None)]
    rows = [(None, ys[0])] + list(zip(ys[:-1], ys[1:])) + [(ys[-1], None)]
    for j, (s0, n0) in enumerate(rows):
        for i, (w, e) in enumerate(cols):
            x0 = w.a1 if w else SHORE_X
            x1 = e.a0 if e else BACKDROP[1]
            # A street that does not reach this block is not its edge: blocks on either side of
            # its line meet at the centre line (the waterfront strip runs unbroken past them).
            s = s0 if s0 and s0.lo <= x0 + 0.01 and s0.hi >= x1 - 0.01 else None
            n = n0 if n0 and n0.lo <= x0 + 0.01 and n0.hi >= x1 - 0.01 else None
            y0 = s.a1 if s else (s0.c if s0 else BACKDROP[2])
            y1 = n.a0 if n else (n0.c if n0 else BACKDROP[3])
            if x1 - x0 < 8 or y1 - y0 < 8:
                continue
            out.append(Block(i - 1, j - 1, x0, x1, y0, y1, {"W": w, "E": e, "S": s, "N": n}))
    return out


# --------------------------------------------------------------------------- what stands where
# Key: (column, row). Column 0 is Bayshore..Calusa, -1 the waterfront strip; row 0 is Pelican..Gulf.
# Landmarks are hand-placed; every other block is filled by its district's recipe (seeded).
LANDMARKS = {
    (-1, 1): "waterfront_marina",
    (-1, 2): "waterfront_promenade",
    (-1, 3): "meridian_pavilion",
    (-1, 4): "bayfront_park",
    (0, 1): "calusa_trust",
    (0, 2): "one_bayshore",
    (0, 3): "pavilion_plaza",
    (0, 4): "alcazar_hotel",
    (1, 1): "office_and_garage",
    (1, 2): "city_hall",
    (1, 3): "varga_tower",
    (1, 4): "condo_pair",
    (2, 2): "sandpiper_hotel",
    (3, 2): "deco_row",
    (2, 3): "office_grid_block",
    (5, 2): "supermarket",
    (8, 3): "parque_delphine",
    (9, 2): "gas_station",
}

# Business and building names used on signs (generated by MakeCityTextures.city_signs).
CITY_SIGNS = {
    "Sign_CalusaTrust": (["CALUSA TRUST"], (14, 22, 30), (236, 238, 240), "crown"),
    "Sign_Varga": (["VARGA"], (12, 12, 14), (240, 240, 236), "crown"),
    "Sign_OneBayshore": (["ONE BAYSHORE"], (230, 228, 222), (24, 30, 36), "plaque"),
    "Sign_Alcazar": (["HOTEL ALCAZAR"], (238, 228, 206), (110, 34, 28), "plaque"),
    "Sign_Sandpiper": (["Sandpiper"], (0, 0, 0), (250, 120, 150), "script"),
    "Sign_CityHall": (["CITY OF PORT ALAMAR", "CITY HALL"], (232, 226, 210), (40, 40, 44), "plaque"),
    "Sign_Pavilion": (["MERIDIAN PAVILION"], (240, 240, 238), (20, 20, 22), "plaque"),
    "Sign_Coral": (["THE CORAL"], (0, 0, 0), (120, 230, 230), "deco"),
    "Sign_Breakers": (["BREAKERS"], (0, 0, 0), (250, 210, 120), "deco"),
    "Sign_Tropicaire": (["TROPICAIRE"], (0, 0, 0), (255, 140, 190), "deco"),
    "Sign_Seminole": (["SEMINOLE"], (0, 0, 0), (150, 220, 255), "deco"),
    "Sign_Publix": (["SUNFRESH", "MARKET"], (26, 100, 60), (250, 250, 246), "band"),
    "Sign_Gas": (["CALUSA GAS"], (190, 26, 30), (255, 255, 255), "band"),
    "Sign_Parking": (["PARKING"], (20, 60, 140), (255, 255, 255), "band"),
    "Sign_Harbor": (["HARBOR HOUSE"], (236, 236, 232), (20, 60, 90), "plaque"),
    "Sign_Bank": (["GULF FIRST BANK"], (238, 238, 236), (20, 50, 90), "plaque"),
    "Sign_Laundry": (["WASH & FOLD", "LAVANDERÍA"], (40, 120, 170), (255, 255, 255), "band"),
    "Sign_Cuban": (["LA CARRETA DE ORO", "COMIDA CUBANA"], (180, 30, 26), (255, 240, 220), "band"),
    "Sign_Liquor": (["CORAL WAY LIQUORS"], (16, 16, 18), (250, 220, 90), "band"),
    "Sign_Dental": (["SONRISA DENTAL"], (236, 240, 244), (30, 110, 150), "band"),
    "Sign_Tienda": (["TIENDA EL SOL", "ROPA · ZAPATOS"], (250, 200, 40), (40, 30, 20), "band"),
    "Sign_Seguros": (["SEGUROS RAMÍREZ", "AUTO · HOME · FLOOD"], (240, 240, 236), (150, 30, 30), "band"),
    "Sign_Escuela": (["ESCUELA LAS PALMAS"], (236, 232, 222), (30, 60, 110), "plaque"),
    "Sign_Ferreteria": (["FERRETERÍA HERNÁNDEZ", "HARDWARE · PAINT · KEYS"], (230, 120, 20), (20, 20, 20), "band"),
    "Sign_Pollo": (["POLLO TROPICAL STAND"], (250, 180, 40), (120, 20, 20), "band"),
    "Sign_Lotto": (["LOTTO · ATM · CAFÉ"], (20, 80, 50), (250, 250, 240), "band"),
    "Sign_StreetBayshore": (["BAYSHORE DR"], (20, 90, 60), (250, 250, 250), "street"),
    "Sign_StreetCalusa": (["CALUSA BLVD"], (20, 90, 60), (250, 250, 250), "street"),
    "Sign_StreetCoral": (["CORAL WAY"], (20, 90, 60), (250, 250, 250), "street"),
}

# Las Palmas back-street businesses for generated corner stores (sign ids above).
CORNER_SIGNS = ["Sign_Laundry", "Sign_Cuban", "Sign_Liquor", "Sign_Dental", "Sign_Tienda", "Sign_Seguros",
                "Sign_Ferreteria", "Sign_Pollo", "Sign_Lotto"]

# I-9 signs (Stage 15): overhead exit guide signs, the interstate shield, the closed ends.
CITY_SIGNS["Sign_I9Exit1"] = (["EXIT 1", "Calusa Blvd", "Downtown  Bayfront"], (20, 90, 60), (250, 250, 250), "highway")
CITY_SIGNS["Sign_I9Exit2"] = (["EXIT 2", "11th St", "Las Palmas"], (20, 90, 60), (250, 250, 250), "highway")
CITY_SIGNS["Sign_I9Shield"] = (["INTERSTATE", "9"], (20, 90, 60), (250, 250, 250), "shield")
CITY_SIGNS["Sign_I9Closed"] = (["ROAD CLOSED", "I-9 damaged by Delphine", "Use Exit 1 or Exit 2"], (240, 120, 20), (16, 16, 16), "closed")
# Every other street gets its own green name blade too (Stage 14 corner signs).
for _s in EW + NS:
    _k = "Sign_Street" + "".join(c for c in _s.name.title() if c.isalnum())
    if _k not in CITY_SIGNS:
        CITY_SIGNS[_k] = ([_s.name.upper().replace(" ST", " ST").replace(" AVE", " AVE")], (20, 90, 60), (250, 250, 250), "street")


def street_sign_key(s):
    k = "Sign_Street" + "".join(c for c in s.name.title() if c.isalnum())
    return {"Sign_StreetBayshoreDr": "Sign_StreetBayshore", "Sign_StreetCalusaBlvd": "Sign_StreetCalusa", "Sign_StreetCoralWay": "Sign_StreetCoral"}.get(k, k)


STUCCO = ["Stucco_Cream", "Stucco_White", "Stucco_Coral", "Stucco_Pink", "Stucco_Mint", "Stucco_Peach", "Stucco_Sky",
          "Stucco_Lemon", "Stucco_Sand", "Stucco_Lavender"]
TRIMS = ["Stucco_White", "Stucco_Teal", "Stucco_Coral", "Stucco_Cream"]
CURTAIN = ["Curtain_Blue", "Curtain_Green", "Curtain_Silver", "Curtain_Bronze", "Curtain_Teal"]
CAR_PAINTS = ["Car_White", "Car_Silver", "Car_Black", "Car_Red", "Car_Blue", "Car_Grey", "Car_White", "Car_Sand", "Car_Teal", "Car_Silver"]


def rng_for(*key):
    """A random generator seeded from a key, so each block is stable across rebuilds."""
    seed = 0
    for k in key:
        for ch in str(k):
            seed = (seed * 131 + ord(ch)) & 0xFFFFFFFF
    return random.Random(seed)


def bayfront_recipe(b):
    """Pick parcels and typologies for an unlisted downtown block: the skyline steps down
    from the bay toward Las Palmas (core towers, then mid-rise, then low commercial)."""
    r = rng_for("bay", b.i, b.j)
    if b.i < 0:
        return "waterfront_promenade"
    if b.i <= 2:
        options = ["tower_on_podium", "condo_and_garage", "offices_pair", "condo_pair"]
        weights = [3, 2.5, 1.5, 1.5]
    elif b.i <= 4:
        options = ["offices_pair", "condo_and_garage", "deco_corner", "garage_and_lowrise", "tower_on_podium"]
        weights = [2.5, 1.5, 2, 1.2, 0.8 if b.j in (1, 2) else 0.0]
    else:
        options = ["garage_and_lowrise", "surface_lot_and_office", "deco_corner"]
        weights = [1.5, 1.5, 1.5]
    return r.choices(options, weights)[0]


def lasp_recipe(b):
    r = rng_for("lp", b.i, b.j)
    # Blocks touching Coral Way or Gulf St get shops on those frontages; the rest are houses.
    return r.choice(["houses", "houses", "houses_and_apartments", "houses", "church_and_houses" if b.j == 3 else "houses_and_apartments"])


def recipe(b):
    if (b.i, b.j) in LANDMARKS:
        return LANDMARKS[(b.i, b.j)]
    if not b.playable:
        return "backdrop"
    return bayfront_recipe(b) if b.district == "Bayfront" else lasp_recipe(b)


def describe():
    """Human-readable summary (python3 Tools/City/CityPlan.py)."""
    bs = blocks()
    play = [b for b in bs if b.playable]
    print("streets %d, intersections %d, blocks %d (%d playable)" % (len(STREETS), len(intersections()), len(bs), len(play)))
    print("playable area %.0f x %.0f m = %.2f km2" % (PLAY[1] - PLAY[0], PLAY[3] - PLAY[2], (PLAY[1] - PLAY[0]) * (PLAY[3] - PLAY[2]) / 1e6))
    for b in play:
        print("  (%2d,%2d) %-9s %-24s x %7.1f..%7.1f  y %7.1f..%7.1f" % (b.i, b.j, b.district, recipe(b), b.x0, b.x1, b.y0, b.y1))


if __name__ == "__main__":
    describe()
