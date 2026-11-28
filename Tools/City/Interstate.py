"""I-9, the Port Alamar Spur: an elevated six-lane interstate along the south side of the city.

One source for both the geometry (BuildCity.py builds the meshes from it) and the traffic lanes
(MakeTrafficNet.py writes them for the game), so cars drive exactly on the paint.

City frame, metres (x east, y north, z up). The viaduct runs east-west just south of Pelican St,
over the strip that used to be backdrop. Two half-diamond interchanges connect it to the grid:
  Exit 1  Calusa Blvd (downtown): westbound off-ramp, eastbound on-ramp
  Exit 2  11th St (Las Palmas):  eastbound off-ramp, westbound on-ramp
Between them the spur is open; beyond them it is closed (storm damage since Hurricane Delphine):
the deck continues to barriers over the bay in the west and past 12th St in the east.
"""
import math

Y = -268.0                 # centre line
Z = 9.0                    # deck top
X_W, X_E = -760.0, 740.0   # deck extent (closed barriers near both ends)
LANES = 3
LW = 3.6
MEDIAN = 0.9
INNER = 1.2
OUTER = 2.8
HALF = MEDIAN / 2 + INNER + LANES * LW + OUTER          # half width of the deck (~15.25 m)
DECK_T = 1.9                                             # deck depth (girder)
TERM_N = -248.5            # ramp terminals: north (westbound ramps) and south (eastbound ramps)
TERM_S = -290.0
RAMP_W = 6.0
RAMP_LEN = 220.0           # junction with the main line, measured from the cross street
SOUTH_EDGE = -306.0        # the playable edge moves here (south of the ramps)
SPEED = 105.0              # km/h main line
RAMP_SPEED = 60.0

INTERCHANGES = [
    dict(street="Calusa Blvd", x=-462.0, exit="1", dest="Calusa Blvd / Downtown", ramps=("wb_off", "eb_on")),
    dict(street="11th St", x=442.0, exit="2", dest="11th St / Las Palmas", ramps=("eb_off", "wb_on")),
]
OPEN = (INTERCHANGES[0]["x"] + RAMP_LEN, INTERCHANGES[1]["x"] - RAMP_LEN)   # main line with traffic


def lane_y(direction, k):
    """Lane centre; direction +1 eastbound (south half), -1 westbound (north half); k 0 = inner lane."""
    off = MEDIAN / 2 + INNER + (k + 0.5) * LW
    return Y - off if direction > 0 else Y + off


def ease_linear(u, e=0.2):
    """0..1 with a constant slope in the middle and eased ends (peak grade only 1.25x the average)."""
    u = max(0.0, min(1.0, u))
    a = 1.0 / (e * (1.0 - e))                # acceleration over the eased ends (the curve ends at 1)
    if u < e:
        return 0.5 * a * u * u
    if u > 1.0 - e:
        return 1.0 - 0.5 * a * (1.0 - u) ** 2
    return 0.5 * a * e * e + a * e * (u - e)


# Along a ramp, s runs 0 at the street terminal .. 1 where it joins the main line. The ramp climbs to
# deck height first (CLIMB), runs level beside the deck, and only then slides sideways onto it (SLIDE),
# through a gap in the deck's edge barrier: no step or wall where ramp and deck meet.
CLIMB = (0.04, 0.64)
SLIDE = (0.70, 1.0)
DECK_GAP = 0.015          # the ramp top sits this far under the deck surface where the two overlap


def ramp_profile(s):
    """Height of a ramp at s (0 street .. 1 main line): ~7% average grade, ~9% at most."""
    return Z * ease_linear((s - CLIMB[0]) / (CLIMB[1] - CLIMB[0]))


def cross_half(street_width):
    return street_width / 2 + 4.0          # stop line clear of the crossing street and its crosswalk


def ramp(kind, x0, street_width):
    """Centre-line polyline (x, y, z) of a ramp in its direction of travel, sampled every ~6 m."""
    ch = cross_half(street_width)
    if kind == "wb_off":       # main line (east of the street) -> north terminal, travelling west
        xs, xe, y0, y1 = x0 + RAMP_LEN, x0 + ch, lane_y(-1, LANES - 1), TERM_N
    elif kind == "wb_on":      # north terminal -> main line west of the street, travelling west
        xs, xe, y0, y1 = x0 - ch, x0 - RAMP_LEN, TERM_N, lane_y(-1, LANES - 1)
    elif kind == "eb_off":     # main line (west of the street) -> south terminal, travelling east
        xs, xe, y0, y1 = x0 - RAMP_LEN, x0 - ch, lane_y(1, LANES - 1), TERM_S
    else:                      # eb_on: south terminal -> main line east of the street, travelling east
        xs, xe, y0, y1 = x0 + ch, x0 + RAMP_LEN, TERM_S, lane_y(1, LANES - 1)
    on = kind.endswith("_on")
    y_term, y_lane = (y0, y1) if on else (y1, y0)
    n = max(8, int(abs(xe - xs) / 6.0))
    pts = []
    for i in range(n + 1):
        t = i / n
        x = xs + (xe - xs) * t
        s_ = t if on else 1.0 - t
        u = max(0.0, min(1.0, (s_ - SLIDE[0]) / (SLIDE[1] - SLIDE[0])))
        u = u * u * (3 - 2 * u)
        y = y_term + (y_lane - y_term) * u
        pts.append((x, y, ramp_profile(s_)))
    return pts


def main_line_lanes():
    """Traffic lanes of the open stretch: (direction, k, [(x, y, z), ...]) in travel order."""
    out = []
    x0, x1 = OPEN
    for d in (1, -1):
        for k in range(LANES):
            xs, xe = (x0, x1) if d > 0 else (x1, x0)
            n = max(2, int(abs(xe - xs) / 40.0))
            out.append((d, k, [(xs + (xe - xs) * i / n, lane_y(d, k), Z) for i in range(n + 1)]))
    return out


def fan(start, end, n=8):
    """A short S-curve between two points at the same height (lane drops into an exit)."""
    (xs, ys, zs), (xe, ye, ze) = start, end
    pts = []
    for i in range(n + 1):
        t = i / n
        u = t * t * (3 - 2 * t)
        pts.append((xs + (xe - xs) * t, ys + (ye - ys) * u, zs + (ze - zs) * t))
    return pts


def pier_xs():
    """Pier positions along the deck: every 32 m, clear of the cross streets and the terminals."""
    import CityPlan as CP
    xs = []
    x = X_W + 10.0
    while x < X_E - 5.0:
        if not any(abs(x - s.c) < s.width / 2 + 3.0 for s in CP.NS):
            xs.append(x)
        x += 32.0
    return xs
