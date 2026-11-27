"""Draw the in-game map of Port Alamar (minimap and pause map) from the city data.

  python3 Tools/City/MakeGameMap.py   ->  ArtSource/City/Textures/T_HeistMap.png (4096 x 4096, UI texture)

Covers MAP_EXTENT (city metres, x east, y north; north is up in the image). The C++ map widget uses the
same extent (HeistMap::Extent) to place markers, so keep the two in sync.
Style: dark land, lighter blocks, roads in light grey (arterials brighter), building footprints, parks and
plazas in a dark teal-green, the bay in very dark turquoise. Drawn at 2x and downsampled for clean edges.
"""
import json
import os
import sys

from PIL import Image, ImageDraw, ImageFilter

HERE = os.path.dirname(os.path.abspath(__file__))
sys.path.insert(0, HERE)
import CityPlan as CP  # noqa: E402
import LasPalmasData as LP  # noqa: E402

ROOT = os.path.abspath(os.path.join(HERE, "..", ".."))
OUT = os.path.join(ROOT, "ArtSource", "UI", "T_HeistMap.png")
MAP_EXTENT = (-1200.0, 1300.0, -1150.0, 1350.0)   # x0, x1, y0, y1 (2.5 km square)
SIZE = 4096
SS = 2
W = SIZE * SS
X0, X1, Y0, Y1 = MAP_EXTENT

WATER = (9, 30, 34)
LAND = (30, 33, 35)
SHORE = (36, 40, 42)
BLOCK = (42, 46, 48)
BUILDING = (58, 63, 66)
BUILDING_EDGE = (24, 26, 28)
PARK = (24, 58, 52)
ROAD = (104, 110, 113)
ARTERIAL = (150, 156, 158)
SIDEWALK = (66, 71, 74)

img = Image.new("RGB", (W, W), WATER)
d = ImageDraw.Draw(img)


def px(x, y):
    return ((x - X0) / (X1 - X0) * W, (Y1 - y) / (Y1 - Y0) * W)


def rect(x0, x1, y0, y1, fill, outline=None, width=0):
    a, b = px(min(x0, x1), max(y0, y1)), px(max(x0, x1), min(y0, y1))
    d.rectangle((a[0], a[1], b[0], b[1]), fill=fill, outline=outline, width=width)


# Land, the shore strip, the island and the causeway.
lx0, lx1, ly0, ly1 = CP.LAND
rect(lx0, lx1, ly0, ly1, SHORE)
bx0, bx1, by0, by1 = CP.BACKDROP
rect(bx0, bx1, by0, by1, LAND)
ix0, ix1, iy0, iy1 = CP.ISLAND
rect(ix0, ix1 + 40, iy0, iy1, SHORE)
rect(ix1 + 30, CP.SHORE_X - 150, 196, 212, ROAD)
rect(CP.SHORE_X - 150, CP.SHORE_X, 196, 212, ROAD)

# Blocks and what's on them.
plan = json.load(open(os.path.join(ROOT, "ArtSource", "City", "CityPlan.json")))
for b in plan["blocks"]:
    x0, x1, y0, y1 = b["rect"]
    park = b["recipe"] in ("parque_delphine", "bayfront_park", "pavilion_plaza", "waterfront_promenade", "waterfront_marina", "meridian_pavilion")
    rect(x0, x1, y0, y1, PARK if b["recipe"] in ("parque_delphine", "bayfront_park") else (SIDEWALK if park else BLOCK))
for f in plan["footprints"]:
    x0, x1, y0, y1 = f["rect"]
    if f["kind"] in ("park",):
        continue
    if f["kind"] == "parking":
        rect(x0, x1, y0, y1, SIDEWALK)
        continue
    inset = 1.5 if f["kind"] not in ("house",) else 0.0
    rect(x0 + inset, x1 - inset, y0 + inset, y1 - inset, BUILDING, BUILDING_EDGE, SS)

# The Las Palmas strip along Avenida Flores (shop frame + SHOP_ORIGIN) and the pawn shop.
ox, oy = CP.SHOP_ORIGIN
lpx0, lpx1, lpy0, lpy1 = CP.LP_EXTENT
rect(lpx0, lpx1, lpy0, lpy1, BLOCK)
for b in LP.BUILDINGS:
    if b["side"] == "N":
        y0, y1 = LP.NORTH_FACE_Y + b.get("setback", 0), LP.NORTH_FACE_Y + b.get("setback", 0) + b["depth"]
    else:
        y0, y1 = LP.SOUTH_FACE_Y - b.get("setback", 0) - b["depth"], LP.SOUTH_FACE_Y - b.get("setback", 0)
    rect(b["x0"] + ox, b["x1"] + ox, y0 + oy, y1 + oy, BUILDING, BUILDING_EDGE, SS)
rect(0 + ox, 16 + ox, 0 + oy, 22 + oy, BUILDING, BUILDING_EDGE, SS)

# Streets on top (arterials wider and brighter), the Las Palmas avenue and its cross streets included.
for s in plan["streets"]:
    col = ARTERIAL if s["kind"] in ("arterial", "collector") else ROAD
    half = s["width"] / 2
    if s["axis"] == "x":
        rect(s["lo"], s["hi"], s["c"] - half, s["c"] + half, col)
    else:
        rect(s["c"] - half, s["c"] + half, s["lo"], s["hi"], col)
# Pavilion deck over the water and the marina docks.
rect(CP.SHORE_X - 70, CP.SHORE_X, 114, 220, SIDEWALK)
rect(CP.SHORE_X - 52, CP.SHORE_X - 18, 140, 196, BUILDING, BUILDING_EDGE, SS)
for k in range(3):
    yy = -116 + 18 + k * 30
    rect(CP.SHORE_X - 60, CP.SHORE_X, yy - 1.5, yy + 1.5, SIDEWALK)

# I-9 on top of everything: the viaduct (open stretch bright, closed ends dimmer), the ramps.
import Interstate as I9  # noqa: E402
HWY = (214, 168, 70)
HWY_CLOSED = (120, 104, 70)
rect(I9.X_W, I9.OPEN[0], I9.Y - I9.HALF, I9.Y + I9.HALF, HWY_CLOSED)
rect(I9.OPEN[1], I9.X_E, I9.Y - I9.HALF, I9.Y + I9.HALF, HWY_CLOSED)
rect(I9.OPEN[0], I9.OPEN[1], I9.Y - I9.HALF, I9.Y + I9.HALF, HWY)
_w = {s.name: s.width for s in CP.NS}
for ic in I9.INTERCHANGES:
    for kind in ic["ramps"]:
        pts = [px(x, y) for x, y, _z in I9.ramp(kind, ic["x"], _w[ic["street"]])]
        d.line(pts, fill=HWY, width=max(2, int(I9.RAMP_W / (X1 - X0) * W)))
    rect(ic["x"] - _w[ic["street"]] / 2, ic["x"] + _w[ic["street"]] / 2, I9.TERM_S - 4, CP.PLAY[2], ROAD)

img = img.resize((SIZE, SIZE), Image.LANCZOS).filter(ImageFilter.SMOOTH)
img.save(OUT)
print("map", OUT, img.size, "extent", MAP_EXTENT)
