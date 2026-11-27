"""Cayo Rosa: the second island, a separate small town across the bay (Stage 16).

Shared layout (BuildCity.py builds it, MakeTrafficNet.py writes its roads, MakeGameMap.py draws it).
City frame, metres. About nine blocks (3 x 3), ~420 m of open water south of Port Alamar, no bridge:
reached by boat later (Admin mode for now). Its own character: a Keys town of conch cottages with tin
roofs and picket fences, a pastel deco main street facing the harbour, coral-stone walks, a plaza with a
bandstand, a beach and a lighthouse on the point.
"""

# Street grid: east-west streets (y = c) and north-south streets (x = c), local, 11 m wide.
EW = [("Harbor Row", -1018.0), ("Conch Ave", -1120.0), ("Mango St", -1222.0), ("Lighthouse Rd", -1324.0)]
NS = [("Flamingo St", -330.0), ("Seagrape Ln", -228.0), ("Gumbo Limbo Ln", -126.0), ("Bight St", -24.0)]
WIDTH = 11.0
SIDEWALK = 3.0
LAND = (-372.0, 18.0, -1366.0, -976.0)        # x0, x1, y0, y1 of the island (a beach adds 26 m south and west)
BEACH = 26.0
Z = 0.0
SPEED = 40.0
POINT = (40.0, -1390.0)                        # lighthouse point (south-east)
SWIM = 180.0                                   # swim limit off its coast


def blocks():
    """The 3 x 3 blocks between the streets (x0, x1, y0, y1, i, j), curb to curb."""
    xs = sorted(c for _n, c in NS)
    ys = sorted(c for _n, c in EW)
    out = []
    for i in range(len(xs) - 1):
        for j in range(len(ys) - 1):
            out.append((xs[i] + WIDTH / 2, xs[i + 1] - WIDTH / 2, ys[j] + WIDTH / 2, ys[j + 1] - WIDTH / 2, i, j))
    return out


def recipe(i, j):
    """What stands on each block: the plaza in the middle, main street on the harbour side, cottages."""
    if (i, j) == (1, 1):
        return "plaza"
    if j == 2:
        return "main_street"         # north row, facing Harbor Row and the harbour
    if (i, j) == (2, 0):
        return "inn"
    return "cottages"
