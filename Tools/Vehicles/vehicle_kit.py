"""Vehicle modelling kit (Blender Python): lofted car bodies, surface-projected details, doors,
wheels, interiors. Used by BuildVehicles.py; the specs live in VehicleCatalog.py.

The body is one lofted shell. Every station along the car (d = metres back from the front bumper)
gets a cross-section ring built from the car's silhouette (top profile, belt line, plan width,
ground clearance, wheel arches, tumblehome). Each ring segment carries a tag (underbody, wheel well,
rocker, side, sill, greenhouse, roof edge, roof, or tub for open beds and cockpits), so faces can be
given materials (paint, glass, trim) and cut into doors by position, not by hand.

Details (lights, grilles, badges, intakes, vents) are projected onto the shell along a view axis
with a BVH ray cast, so they hug whatever curvature the body has.
"""
import bisect
import math

import bmesh
import bpy
from mathutils import Matrix, Vector
from mathutils.bvhtree import BVHTree

import blender_kit
from blender_kit import Asset

blender_kit.GRAPHIC_PREFIXES += ["Badge_", "CarName_", "Plate_", "CarGrille_", "Car_Screen"]


# ============================================================================ curves
def mono_cubic(points):
    """Monotone cubic (Fritsch-Carlson) through (x, y) points: smooth, never overshoots."""
    xs = [p[0] for p in points]
    ys = [p[1] for p in points]
    n = len(xs)
    d = [(ys[i + 1] - ys[i]) / max(xs[i + 1] - xs[i], 1e-6) for i in range(n - 1)]
    m = [0.0] * n
    m[0], m[-1] = d[0], d[-1]
    for i in range(1, n - 1):
        m[i] = 0.0 if d[i - 1] * d[i] <= 0 else (d[i - 1] + d[i]) / 2
    for i in range(n - 1):
        if abs(d[i]) < 1e-9:
            m[i] = m[i + 1] = 0.0
            continue
        a, b = m[i] / d[i], m[i + 1] / d[i]
        s = a * a + b * b
        if s > 9:
            t = 3 / math.sqrt(s)
            m[i], m[i + 1] = t * a * d[i], t * b * d[i]

    def f(x):
        if x <= xs[0]:
            return ys[0]
        if x >= xs[-1]:
            return ys[-1]
        i = max(0, min(n - 2, bisect.bisect_right(xs, x) - 1))
        h = xs[i + 1] - xs[i]
        t = (x - xs[i]) / h
        t2, t3 = t * t, t * t * t
        return ((2 * t3 - 3 * t2 + 1) * ys[i] + (t3 - 2 * t2 + t) * h * m[i] + (-2 * t3 + 3 * t2) * ys[i + 1] + (t3 - t2) * h * m[i + 1])
    return f


def smooth(x, a, b):
    t = max(0.0, min(1.0, (x - a) / (b - a)))
    return t * t * (3 - 2 * t)


def lerp(a, b, t):
    return a + (b - a) * t


# ============================================================================ the body shape
class Shape:
    """Analytic description of one car's body, evaluated per station d."""

    def __init__(self, v):
        self.v = v
        self.L, self.W, self.H = v["L"], v["W"], v["H"]
        self.hw = v["W"] / 2
        self.r = v["r"]
        self.axles = (v["fo"], v["fo"] + v["wb"])
        self.arch_r = v["r"] + 0.045
        self.top_f = mono_cubic(v["top"])
        self.ws, self.rf, self.rr, self.rg = v["glass"]
        self.belt_f, self.belt_r = v["belt"]
        self.boxy = v.get("boxy", False)
        self.tub = []                              # (d0, d1, floor z) for open beds and cockpits
        if "bed" in v:
            b0, b1, rail = v["bed"]
            self.tub.append((b0, b1, v["ride"] + 0.62))
        if "cockpit" in v:
            c0, c1 = v["cockpit"]
            self.tub.append((c0, c1, v["ride"] + 0.22))
        self.side_glass_end = v.get("side_glass_end", self.rr - (0.04 if v["cls"] in ("SUV", "Crossover", "Luxury SUV", "Off-road", "Hatchback", "Electric crossover") else 0.10))
        if v["cls"] in ("SUV", "Crossover", "Luxury SUV", "Off-road", "Hatchback", "Electric crossover"):
            self.side_glass_end = self.rr + 0.10

    # -- profiles ------------------------------------------------------------
    def top(self, d):
        z = self.top_f(d)
        # Flat-ish glass panes between their corners (crisp cowl and roof lines).
        if self.ws < d < self.rf and self.rf - self.ws > 0.2:
            t = (d - self.ws) / (self.rf - self.ws)
            z = lerp(self.top_f(self.ws), self.top_f(self.rf), t) + 0.025 * math.sin(math.pi * t)
        elif self.rr < d < self.rg and self.rg - self.rr > 0.2 and not self.tub_at(d):
            t = (d - self.rr) / (self.rg - self.rr)
            z = lerp(self.top_f(self.rr), self.top_f(self.rg), t) + 0.03 * math.sin(math.pi * t)
        return z

    def tub_at(self, d):
        for t in self.tub:
            if t[0] <= d <= t[1]:
                return t
        return None

    def belt(self, d):
        """Window-sill / fender-top height. Over the wheels the fenders may rise above a low hood
        (supercars): the cross-section then dips between them (see ring)."""
        top = self.top(d)
        tub = self.tub_at(d)
        if tub and "bed" in self.v:
            return self.v["bed"][2]
        if self.ws <= d <= self.rg:
            base = lerp(self.belt_f, self.belt_r, (d - self.ws) / max(self.rg - self.ws, 0.01))
        else:
            base = top - 0.04
        fender = base
        fa, ra = self.axles
        fh = 2 * self.r + 0.085
        k_front = smooth(d, fa - self.arch_r - 0.35, fa - self.arch_r + 0.05) * (1 - smooth(d, max(fa + self.arch_r + 0.1, self.ws - 0.1), max(fa + self.arch_r + 0.35, self.ws + 0.15)))
        k_rear = smooth(d, ra - self.arch_r - 0.3, ra - self.arch_r + 0.05) * (1 - smooth(d, self.L - 0.25, self.L - 0.02))
        fender = max(fender, lerp(base, fh, max(k_front, k_rear)))
        if tub:
            return base
        if fender > base + 1e-4:
            return fender
        return min(base, top - 0.03)

    def bottom_center(self, d):
        """Underbody centre line: an undercut fascia at both ends (the bumper's lower edge sits back
        from its face), a chin at the front, a lifted rear valance."""
        ride = self.v["ride"]
        z = ride
        nose = self.top_f(0.0)
        if d < 0.38:
            t = smooth(d, 0.0, 0.38)
            z = lerp(ride + min(0.2, max(0.1, nose - 0.45)), ride + 0.02, t)
        e = self.L - d
        if e < 0.5:
            t = smooth(e, 0.0, 0.5)
            z = max(z, lerp(ride + (0.2 if self.v["cls"] in ("Supercar", "Hypercar", "Track supercar", "Electric hypercar") else 0.14), ride, t))
        return z

    def arch(self, d):
        """Height of the outer bottom edge: the wheel arch where a wheel is."""
        z = self.bottom_center(d)
        for a in self.axles:
            if abs(d - a) < self.arch_r:
                z = max(z, self.r + math.sqrt(self.arch_r ** 2 - (d - a) ** 2))
        return z

    def half_width(self, d):
        w = self.hw
        nr, tr = self.v.get("nose_r", 0.3), self.v.get("tail_r", 0.2)
        if d < nr:
            w -= nr - math.sqrt(max(0.0, nr * nr - (nr - d) ** 2))
        e = self.L - d
        if e < tr:
            w -= tr - math.sqrt(max(0.0, tr * tr - (tr - e) ** 2))
        h = self.v.get("haunch", 0.0)
        w += h * math.exp(-((d - self.axles[1]) / 0.6) ** 2) + 0.4 * h * math.exp(-((d - self.axles[0]) / 0.45) ** 2)
        return w - h * 0.5   # haunches add to a slightly narrower waist, total width stays W

    # -- cross-section -------------------------------------------------------
    def ring(self, d):
        """Half ring (y >= 0) from bottom centre to top centre: list of (y, z) and per-segment tags."""
        v = self.v
        boxy = self.boxy
        zc = self.bottom_center(d)
        zo = max(zc, self.arch(d))
        w = self.half_width(d)
        # Lower body tucks under, the widest point is high on the door, a crisp shoulder line,
        # then the upper body leans in to the glass.
        wl = w - (0.03 if boxy else 0.075)
        wbelt = w - (0.012 if boxy else 0.035)
        rr = 0.05 if boxy else 0.07
        wi = min(self.hw - v["tw"] - 0.13, wl - rr - 0.02)
        top = self.top(d)
        zbelt = self.belt(d)
        tub = self.tub_at(d)
        lo = zo + rr
        flare = (0.012 if boxy else 0.02) * smooth(zo - zc, 0.0, 0.2)
        zm = lo + max(0.02, (zbelt - lo) * 0.58)
        zs = zbelt - min(0.05, max(0.012, (zbelt - zm) * 0.45))
        pts = [(0.0, zc), (wi, zc), (wi, zo), (wl - rr + flare * 1.6, zo),
               (wl - rr * 0.29 + flare * 1.4, zo + rr * 0.29), (wl + flare, lo),
               (lerp(wl, w, 0.78) + flare * 0.5, lerp(lo, zm, 0.55)), (w, zm),
               (w - 0.002, lerp(zm, zs, 0.6)), (w - (0.003 if boxy else 0.006), zs), (wbelt, zbelt)]
        tags = ["under", "well", "well" if zo > zc + 0.01 else "under", "rocker", "rocker", "side_low", "side_low", "side", "side", "side"]
        if tub:
            floor = tub[2]
            pts += [(wbelt - 0.03, zbelt + 0.004),
                    (wbelt - 0.045, zbelt + 0.004), (wbelt - 0.06, zbelt), (wbelt - 0.075, zbelt - 0.01),
                    (wbelt - 0.085, lerp(zbelt, floor, 0.5)), (wbelt - 0.09, floor),
                    ((wbelt - 0.09) * 0.66, floor), ((wbelt - 0.09) * 0.33, floor), (0.0, floor)]
            tags += ["sill", "rail", "rail", "rail", "tub", "tub", "tub", "tub", "tub"]
            return pts, tags
        gh = max(0.0, top - zbelt)
        T = v.get("tumble", 0.18) * self.hw * smooth(gh, 0.05, 0.3)
        wr = max(0.15, wbelt - 0.03 - T)
        cr = min(0.045 if boxy else 0.085, max(0.006, gh * 0.4))
        crown = (0.012 if boxy else 0.03) * (0.5 + 0.5 * smooth(gh, 0.02, 0.2))
        ztop = max(top, zbelt + 0.016)
        p11 = (wbelt - 0.025, zbelt + min(0.012, gh * 0.3))
        p14 = (wr, max(p11[1] + 0.002, ztop - crown - cr))
        g1 = (lerp(p11[0], p14[0], 0.36) + 0.006 * smooth(gh, 0.1, 0.3), lerp(p11[1], p14[1], 0.36))
        g2 = (lerp(p11[0], p14[0], 0.7) + 0.005 * smooth(gh, 0.1, 0.3), lerp(p11[1], p14[1], 0.7))

        def roof_z(y):
            return ztop - crown * (y / max(wr, 0.01)) ** 2
        y16 = max(0.05, wr - cr)
        p16 = (y16, roof_z(y16))
        p15 = (wr - cr * 0.29, lerp(p14[1], p16[1], 0.71))
        normal = [p11, g1, g2, p14, p15, p16, (y16 * 0.66, roof_z(y16 * 0.66)), (y16 * 0.33, roof_z(y16 * 0.33)), (0.0, ztop)]
        # Sculpted fenders: the fender top runs inboard, then falls into a lower hood or deck.
        vf = smooth(zbelt - top, 0.0, 0.07)
        if vf > 0:
            def hood_z(y):
                return top - 0.02 * (y / max(wbelt - 0.24, 0.05)) ** 2
            yv = wbelt - 0.24
            valley = [(wbelt - 0.03, zbelt + 0.003), (wbelt - 0.065, zbelt - 0.004), (wbelt - 0.11, lerp(zbelt, top, 0.35)),
                      (wbelt - 0.155, lerp(zbelt, top, 0.75)), (wbelt - 0.195, top + 0.008), (yv, hood_z(yv)),
                      (yv * 0.66, hood_z(yv * 0.66)), (yv * 0.33, hood_z(yv * 0.33)), (0.0, top)]
            normal = [(lerp(a[0], b[0], vf), lerp(a[1], b[1], vf)) for a, b in zip(normal, valley)]
        pts += normal
        tags += ["sill", "gh", "gh", "gh", "roof_edge", "roof_edge", "roof", "roof", "roof"]
        return pts, tags


# ============================================================================ geometry helpers
def point_in_poly(p, poly):
    x, y = p
    inside = False
    j = len(poly) - 1
    for i in range(len(poly)):
        xi, yi = poly[i]
        xj, yj = poly[j]
        if (yi > y) != (yj > y) and x < (xj - xi) * (y - yi) / (yj - yi + 1e-12) + xi:
            inside = not inside
        j = i
    return inside


def closest_on_poly(p, poly):
    best, bd = None, 1e9
    for i in range(len(poly)):
        a, b = Vector(poly[i]), Vector(poly[(i + 1) % len(poly)])
        ab = b - a
        t = max(0.0, min(1.0, (Vector(p) - a).dot(ab) / max(ab.length_squared, 1e-12)))
        q = a + ab * t
        dd = (q - Vector(p)).length
        if dd < bd:
            best, bd = (q.x, q.y), dd
    return best


def ellipse(cu, cv, ru, rv, n=24, rot=0.0):
    c, s = math.cos(rot), math.sin(rot)
    out = []
    for i in range(n):
        a = 2 * math.pi * i / n
        x, y = ru * math.cos(a), rv * math.sin(a)
        out.append((cu + x * c - y * s, cv + x * s + y * c))
    return out


def rounded_rect(u0, v0, u1, v1, r, n=4):
    r = min(r, (u1 - u0) / 2 - 1e-4, (v1 - v0) / 2 - 1e-4)
    out = []
    for cu, cv, a0 in ((u1 - r, v0 + r, -90), (u1 - r, v1 - r, 0), (u0 + r, v1 - r, 90), (u0 + r, v0 + r, 180)):
        for k in range(n + 1):
            a = math.radians(a0 + 90 * k / n)
            out.append((cu + r * math.cos(a), cv + r * math.sin(a)))
    return out


def mirror_u(poly):
    return [(-u, v) for (u, v) in reversed(poly)]


class Projector:
    """Ray-casts 2D outlines onto a car shell. Planes: front, rear, left (+Y), right (-Y), top."""

    def __init__(self, bm, L, W):
        self.bvh = BVHTree.FromBMesh(bm)
        self.L, self.W = L, W

    def ray(self, plane, u, v):
        L, W = self.L, self.W
        if plane == "front":
            return Vector((L, u, v)), Vector((-1, 0, 0))
        if plane == "rear":
            return Vector((-L, u, v)), Vector((1, 0, 0))
        if plane == "left":
            return Vector((u, W, v)), Vector((0, -1, 0))
        if plane == "right":
            return Vector((u, -W, v)), Vector((0, 1, 0))
        return Vector((u, v, 4.0)), Vector((0, 0, -1))      # top: u = x, v = y

    def hit(self, plane, u, v):
        o, d = self.ray(plane, u, v)
        loc, nrm, _i, _dist = self.bvh.ray_cast(o, d, 10.0)
        if loc is None:
            return None, None
        if nrm.dot(d) > 0:
            nrm = -nrm
        return loc, nrm


# ============================================================================ car asset builder
class CarAsset(Asset):
    """An Asset with lofted shells, projected decals and raw bmesh merges (keeps material indices and UVs)."""

    def add_bmesh(self, src, matnames):
        """Merge a bmesh whose face material_index points into matnames (UVs kept)."""
        me = bpy.data.meshes.new("tmp")
        src.to_mesh(me)
        remap = [self.slot(n) for n in matnames]
        for p in me.polygons:
            p.material_index = remap[p.material_index] if p.material_index < len(remap) else 0
        self.bm.from_mesh(me)
        bpy.data.meshes.remove(me)

    def decal(self, proj, plane, outline, material, offset=0.004, res=0.015, sides=0.0, uv=None, flip=False):
        """Project a filled 2D outline onto the shell; sides > 0 adds a wall down toward the surface."""
        us = [p[0] for p in outline]
        vs = [p[1] for p in outline]
        u0, u1, v0, v1 = min(us), max(us), min(vs), max(vs)
        nu = max(2, int(math.ceil((u1 - u0) / res)))
        nv = max(2, int(math.ceil((v1 - v0) / res)))
        tmp = bmesh.new()
        uvl = tmp.loops.layers.uv.new("UVMap")
        grid = {}
        for i in range(nu + 1):
            for j in range(nv + 1):
                p = (lerp(u0, u1, i / nu), lerp(v0, v1, j / nv))
                if not point_in_poly(p, outline):
                    p = closest_on_poly(p, outline)
                loc, nrm = proj.hit(plane, p[0], p[1])
                if loc is None:
                    continue
                grid[(i, j)] = (tmp.verts.new(loc + nrm * offset), p, loc + nrm * (offset - sides) if sides > 0 else None)
        faces = []
        for i in range(nu):
            for j in range(nv):
                ks = [(i, j), (i + 1, j), (i + 1, j + 1), (i, j + 1)]
                if not all(k in grid for k in ks):
                    continue
                vv = [grid[k][0] for k in ks]
                if len({id(x) for x in vv}) < 4:
                    continue
                if (vv[0].co - vv[2].co).length < 1e-5 and (vv[1].co - vv[3].co).length < 1e-5:
                    continue
                try:
                    f = tmp.faces.new(vv if not flip else list(reversed(vv)))
                except ValueError:
                    continue
                faces.append((f, [grid[k][1] for k in (ks if not flip else list(reversed(ks)))]))
        for f, uvs in faces:
            for loop, p in zip(f.loops, uvs):
                loop[uvl].uv = uv(p[0], p[1]) if uv else (p[0], p[1])
        bmesh.ops.remove_doubles(tmp, verts=tmp.verts, dist=0.0008)
        bmesh.ops.dissolve_degenerate(tmp, dist=0.0002, edges=tmp.edges)
        if sides > 0:
            edges = [e for e in tmp.edges if e.is_boundary]
            ret = bmesh.ops.extrude_edge_only(tmp, edges=edges)
            moved = [g for g in ret["geom"] if isinstance(g, bmesh.types.BMVert)]
            for vtx in moved:
                n = vtx.normal if vtx.normal.length > 0.5 else Vector((0, 0, 1))
                vtx.co -= n * sides
        if len(tmp.faces) == 0:
            tmp.free()
            return self
        bmesh.ops.recalc_face_normals(tmp, faces=tmp.faces) if sides > 0 else None
        me = bpy.data.meshes.new("tmp")
        tmp.to_mesh(me)
        tmp.free()
        idx = self.slot(material)
        for p in me.polygons:
            p.material_index = idx
            p.use_smooth = True
        self.bm.from_mesh(me)
        bpy.data.meshes.remove(me)
        return self

    def path(self, proj, plane, uvs, offset=0.0):
        out = []
        for u, v in uvs:
            loc, nrm = proj.hit(plane, u, v)
            if loc is not None:
                out.append(tuple(loc + nrm * offset))
        return out


# ============================================================================ loft
def loft_body(shape, stations):
    """Build the outer shell bmesh. Returns (bm, matnames, face_info) where face_info[f.index] =
    (dmid, tag, side) and material indices are into matnames (initially all 0 = unassigned)."""
    bm = bmesh.new()
    rings = []
    tags = None
    L = shape.L
    for d in stations:
        half, t = shape.ring(d)
        tags = t
        full = half + [(-y, z) for (y, z) in reversed(half[1:-1])]
        x = L / 2 - d
        rings.append([bm.verts.new((x, y, z)) for (y, z) in full])
    n = len(rings[0])
    nh = len(tags)
    seg_tags = tags + list(reversed(tags))                 # mirrored half uses the same tags backwards
    info = {}
    faces = []
    for i in range(len(rings) - 1):
        a, b = rings[i], rings[i + 1]
        dmid = (stations[i] + stations[i + 1]) / 2
        for k in range(n):
            k2 = (k + 1) % n
            quad = [a[k], a[k2], b[k2], b[k]]
            if len({v.co.to_tuple(5) for v in quad}) < 3:
                continue
            try:
                f = bm.faces.new(quad)
            except ValueError:
                continue
            side = 1 if k < nh else -1
            faces.append((f, dmid, seg_tags[k], side))
    # Caps: front and rear (n-gons, concave for open beds; triangulated below).
    for ring_, dcap, tag in ((rings[0], stations[0], "cap_front"), (rings[-1], stations[-1], "cap_rear")):
        try:
            f = bm.faces.new(ring_)
            faces.append((f, dcap, tag, 0))
        except ValueError:
            pass
    bmesh.ops.remove_doubles(bm, verts=bm.verts, dist=0.0005)
    bm.faces.ensure_lookup_table()
    live = [(f, dm, tg, sd) for (f, dm, tg, sd) in faces if f.is_valid]
    bmesh.ops.recalc_face_normals(bm, faces=[x[0] for x in live])
    return bm, live
