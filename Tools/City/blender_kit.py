"""Small modelling kit for building Unreal-ready assets from Blender Python.

Every asset is one mesh built from primitives in a single bmesh:
  * metres, Z up, origin at the asset's natural pivot (usually bottom centre),
  * real bevels on hard edges (catch highlights like real furniture does),
  * smooth shading with sharp edges above 50 degrees,
  * material slots named after the Unreal material instances (MI_<slot>),
  * UVs in metres by box projection (the Unreal material sets the tile size),
    except "graphic" slots (signs, screens, posters) that keep 0-1 UVs.
"""
import math

import bmesh
import bpy
from mathutils import Matrix, Vector

# Slots whose faces carry their own 0-1 UVs (a whole image per face).
GRAPHIC_SLOTS = {
    "Sign_Quintero", "Window_Vinyl", "Neon_Open", "Poster_WeBuy", "Poster_Layaway", "Poster_NoRefunds",
    "Poster_Fight", "Screen_Weather", "Screen_CCTV", "Mural", "StreetSign_Flores", "StreetSign_8th",
    "BusStopSign", "ExitSign", "CorkBoard", "PalmFrond", "Sign_Meridian",
}

# Slot-name prefixes that also keep their own UVs (extended by other kits, e.g. the vehicle badges).
GRAPHIC_PREFIXES = ["Sign_", "Mural", "Graffiti", "ChainLink"]

# Viewport colours so the .blend reads well when opened by hand.
VIEW_COLORS = {
    "Stucco": (0.85, 0.80, 0.68), "Paint": (0.75, 0.74, 0.70), "Vinyl": (0.55, 0.53, 0.5), "Concrete": (0.6, 0.6, 0.58),
    "Asphalt": (0.12, 0.12, 0.13), "Wood": (0.45, 0.28, 0.16), "Metal": (0.6, 0.6, 0.62), "Glass": (0.6, 0.75, 0.8),
    "Fabric": (0.1, 0.35, 0.36), "Plastic": (0.08, 0.08, 0.09), "Light": (1.0, 1.0, 0.95), "Guitar": (0.5, 0.1, 0.08),
}


def get_material(name):
    m = bpy.data.materials.get(name)
    if m is None:
        m = bpy.data.materials.new(name)
        for key, col in VIEW_COLORS.items():
            if name.startswith(key):
                m.diffuse_color = (*col, 1.0)
                break
    return m


class Asset:
    """Accumulates primitives into one bmesh, then becomes an object named SM_<name>."""

    def __init__(self, name):
        self.name = name
        self.bm = bmesh.new()
        self.uv = self.bm.loops.layers.uv.new("UVMap")
        self.slots = []

    def slot(self, material):
        if material not in self.slots:
            self.slots.append(material)
        return self.slots.index(material)

    # -- merging -----------------------------------------------------------
    def _merge(self, tmp, material, matrix, smooth):
        idx = self.slot(material)
        bmesh.ops.transform(tmp, matrix=matrix, verts=tmp.verts)
        for f in tmp.faces:
            f.material_index = idx
            f.smooth = smooth
        me = bpy.data.meshes.new("tmp")
        tmp.to_mesh(me)
        tmp.free()
        self.bm.from_mesh(me)
        bpy.data.meshes.remove(me)

    @staticmethod
    def _xf(loc, rot, scale=(1, 1, 1)):
        """rot = (rx, ry, rz) in degrees, applied X then Y then Z."""
        r = Matrix.Rotation(math.radians(rot[2]), 4, "Z") @ Matrix.Rotation(math.radians(rot[1]), 4, "Y") @ Matrix.Rotation(math.radians(rot[0]), 4, "X")
        return Matrix.Translation(Vector(loc)) @ r @ Matrix.Diagonal((*scale, 1.0))

    @staticmethod
    def _new_tmp():
        tmp = bmesh.new()
        tmp.loops.layers.uv.new("UVMap")
        return tmp

    # -- primitives ----------------------------------------------------------
    def box(self, size, loc=(0, 0, 0), material="Plastic_Black", bevel=0.0, rot=(0, 0, 0), segments=2):
        """size = full extents (x, y, z), loc = centre."""
        tmp = self._new_tmp()
        bmesh.ops.create_cube(tmp, size=1.0)
        bmesh.ops.scale(tmp, vec=Vector(size), verts=tmp.verts)
        if bevel > 0:
            b = min(bevel, min(size) * 0.45)
            bmesh.ops.bevel(tmp, geom=list(tmp.edges), offset=b, segments=segments, affect="EDGES", clamp_overlap=True, profile=0.5)
        self._merge(tmp, material, self._xf(loc, rot), smooth=bevel > 0)
        return self

    def span(self, x0, x1, y0, y1, z0, z1, material, bevel=0.0):
        """Axis-aligned box from min/max corners (handy for architecture)."""
        return self.box((x1 - x0, y1 - y0, z1 - z0), ((x0 + x1) / 2, (y0 + y1) / 2, (z0 + z1) / 2), material, bevel)

    def cylinder(self, radius, depth, loc=(0, 0, 0), material="Metal_Brushed", rot=(0, 0, 0), segments=24, radius2=None, caps=True):
        tmp = self._new_tmp()
        bmesh.ops.create_cone(tmp, cap_ends=caps, cap_tris=False, segments=segments, radius1=radius,
                              radius2=radius if radius2 is None else radius2, depth=depth)
        self._merge(tmp, material, self._xf(loc, rot), smooth=True)
        # Caps should stay flat-shaded: sharp-by-angle handles that on finish().
        return self

    def sphere(self, radius, loc=(0, 0, 0), material="Metal_Chrome", scale=(1, 1, 1), segments=24, rings=12, rot=(0, 0, 0)):
        tmp = self._new_tmp()
        bmesh.ops.create_uvsphere(tmp, u_segments=segments, v_segments=rings, radius=radius)
        self._merge(tmp, material, self._xf(loc, rot, scale), smooth=True)
        return self

    def prism(self, points, depth, loc=(0, 0, 0), material="Plastic_Black", rot=(0, 0, 0), bevel=0.0):
        """Extrude a 2D outline (x, z pairs, counter-clockwise) along Y by depth (centred)."""
        tmp = self._new_tmp()
        verts = [tmp.verts.new((p[0], -depth / 2, p[1])) for p in points]
        face = tmp.faces.new(verts)
        res = bmesh.ops.extrude_face_region(tmp, geom=[face])
        moved = [e for e in res["geom"] if isinstance(e, bmesh.types.BMVert)]
        bmesh.ops.translate(tmp, vec=(0, depth, 0), verts=moved)
        bmesh.ops.recalc_face_normals(tmp, faces=tmp.faces)
        if bevel > 0:
            bmesh.ops.bevel(tmp, geom=list(tmp.edges), offset=bevel, segments=2, affect="EDGES", clamp_overlap=True, profile=0.5)
        self._merge(tmp, material, self._xf(loc, rot), smooth=bevel > 0)
        return self

    def quad(self, w, h, loc, rot=(0, 0, 0), material="Poster_WeBuy", uv=(0, 0, 1, 1), double_sided=False, lift=0.004):
        """A w x h rectangle in the local XZ plane facing -Y, with explicit UVs (for graphics).

        lift pushes it off the surface behind it (along its normal) so the two never
        z-fight; 1 mm gaps flickered into dark stripes at a distance.
        """
        tmp = self._new_tmp()
        uvl = tmp.loops.layers.uv["UVMap"]
        corners = [(-w / 2, -lift, -h / 2), (w / 2, -lift, -h / 2), (w / 2, -lift, h / 2), (-w / 2, -lift, h / 2)]
        uvs = [(uv[0], uv[1]), (uv[2], uv[1]), (uv[2], uv[3]), (uv[0], uv[3])]
        sides = [([0, 1, 2, 3], 0.0)] + ([([3, 2, 1, 0], 0.0005)] if double_sided else [])
        for order, offset in sides:
            vs = [tmp.verts.new((c[0], c[1] + offset, c[2])) for c in corners]
            f = tmp.faces.new([vs[i] for i in order])
            for loop, i in zip(f.loops, order):
                loop[uvl].uv = uvs[i]
        self._merge(tmp, material, self._xf(loc, rot), smooth=False)
        return self

    def extrude_xy(self, points, z0, z1, material="Concrete_Curb", loc=(0, 0, 0), rot=(0, 0, 0)):
        """Extrude a 2D footprint (x, y pairs, counter-clockwise seen from above) from z0 up to z1."""
        tmp = self._new_tmp()
        verts = [tmp.verts.new((p[0], p[1], z0)) for p in points]
        face = tmp.faces.new(verts)
        res = bmesh.ops.extrude_face_region(tmp, geom=[face])
        moved = [e for e in res["geom"] if isinstance(e, bmesh.types.BMVert)]
        bmesh.ops.translate(tmp, vec=(0, 0, z1 - z0), verts=moved)
        bmesh.ops.recalc_face_normals(tmp, faces=tmp.faces)
        self._merge(tmp, material, self._xf(loc, rot), smooth=False)
        return self

    def mesh(self, verts, faces, material, smooth=False):
        """Raw polygons: verts = [(x, y, z)], faces = [(i, j, k, ...)] counter-clockwise from outside."""
        tmp = self._new_tmp()
        vs = [tmp.verts.new(v) for v in verts]
        for f in faces:
            tmp.faces.new([vs[i] for i in f])
        self._merge(tmp, material, Matrix.Identity(4), smooth=smooth)
        return self

    def hip_roof(self, x0, x1, y0, y1, z, h, material="Tile_Barrel", overhang=0.4):
        """A four-sided hip roof over the rectangle, ridge along the longer side."""
        x0, x1, y0, y1 = x0 - overhang, x1 + overhang, y0 - overhang, y1 + overhang
        w, d = x1 - x0, y1 - y0
        if w >= d:
            r0, r1 = (x0 + d / 2, (y0 + y1) / 2, z + h), (x1 - d / 2, (y0 + y1) / 2, z + h)
        else:
            r0, r1 = ((x0 + x1) / 2, y0 + w / 2, z + h), ((x0 + x1) / 2, y1 - w / 2, z + h)
        v = [(x0, y0, z), (x1, y0, z), (x1, y1, z), (x0, y1, z), r0, r1]
        if w >= d:
            faces = [(0, 1, 5, 4), (2, 3, 4, 5), (1, 2, 5), (3, 0, 4), (3, 2, 1, 0)]
        else:
            faces = [(1, 2, 5, 4), (3, 0, 4, 5), (0, 1, 4), (2, 3, 5), (3, 2, 1, 0)]
        return self.mesh(v, faces, material)

    def frond(self, length, width, base, yaw, lift, droop, material="PalmFrond", segments=5):
        """An arched palm frond: a folded strip that leaves the crown at `lift` degrees above
        horizontal and bends down by `droop` degrees toward the tip. UV v runs base -> tip."""
        tmp = self._new_tmp()
        uvl = tmp.loops.layers.uv["UVMap"]
        yr = math.radians(yaw)
        fwd_h = Vector((math.cos(yr), math.sin(yr), 0.0))
        side = Vector((-math.sin(yr), math.cos(yr), 0.0))
        p = Vector(base)
        rows = []
        step = length / segments
        for i in range(segments + 1):
            t = i / segments
            if i > 0:
                ang = math.radians(lift - droop * ((t - 0.5 / segments) ** 1.4))
                p = p + (fwd_h * math.cos(ang) + Vector((0, 0, math.sin(ang)))) * step
            fold = -0.14 * width  # V-fold: leaflet edges sit lower than the midrib
            rows.append([tmp.verts.new(p - side * width / 2 + Vector((0, 0, fold))),
                         tmp.verts.new(p.copy()),
                         tmp.verts.new(p + side * width / 2 + Vector((0, 0, fold)))])
        for i in range(segments):
            v0, v1 = i / segments, (i + 1) / segments
            for j, (u0, u1) in enumerate(((0.0, 0.5), (0.5, 1.0))):
                f = tmp.faces.new([rows[i][j], rows[i][j + 1], rows[i + 1][j + 1], rows[i + 1][j]])
                for loop, uv in zip(f.loops, ((u0, v0), (u1, v0), (u1, v1), (u0, v1))):
                    loop[uvl].uv = uv
        self._merge(tmp, material, Matrix.Identity(4), smooth=True)
        return self

    def torus(self, major, minor, loc=(0, 0, 0), material="Metal_Chrome", rot=(0, 0, 0), seg=24, ring=10):
        tmp = self._new_tmp()
        verts = []
        for i in range(seg):
            a = 2 * math.pi * i / seg
            row = []
            for j in range(ring):
                b = 2 * math.pi * j / ring
                r = major + minor * math.cos(b)
                row.append(tmp.verts.new((r * math.cos(a), r * math.sin(a), minor * math.sin(b))))
            verts.append(row)
        for i in range(seg):
            for j in range(ring):
                tmp.faces.new([verts[i][j], verts[(i + 1) % seg][j], verts[(i + 1) % seg][(j + 1) % ring], verts[i][(j + 1) % ring]])
        self._merge(tmp, material, self._xf(loc, rot), smooth=True)
        return self

    def tube_path(self, points, radius, material="Metal_Chrome", segments=12):
        """A round tube along a polyline (railings, pipes, chair frames)."""
        for a, b in zip(points[:-1], points[1:]):
            a, b = Vector(a), Vector(b)
            d = b - a
            length = d.length
            if length < 1e-5:
                continue
            rot = d.to_track_quat("Z", "Y").to_euler()
            tmp = self._new_tmp()
            bmesh.ops.create_cone(tmp, cap_ends=True, cap_tris=False, segments=segments, radius1=radius, radius2=radius, depth=length)
            m = Matrix.Translation((a + b) / 2) @ rot.to_matrix().to_4x4()
            self._merge(tmp, material, m, smooth=True)
            self.sphere(radius, tuple(b), material, segments=segments, rings=6)
        return self

    # -- finishing -------------------------------------------------------------
    def finish(self, collection):
        bmesh.ops.remove_doubles(self.bm, verts=self.bm.verts, dist=0.0001)
        uvl = self.uv
        graphic = {i for i, s in enumerate(self.slots) if s in GRAPHIC_SLOTS or s.startswith(tuple(GRAPHIC_PREFIXES)) or s == "StopSign"}
        for f in self.bm.faces:
            if f.material_index in graphic:
                continue
            n = f.normal
            ax = max(range(3), key=lambda i: abs(n[i]))
            for loop in f.loops:
                co = loop.vert.co
                if ax == 2:
                    u, v = co.x, co.y * (1 if n.z > 0 else -1)
                elif ax == 0:
                    u, v = co.y * (1 if n.x < 0 else -1), co.z
                else:
                    u, v = co.x * (1 if n.y > 0 else -1), co.z
                loop[uvl].uv = (u, v)
        me = bpy.data.meshes.new("SM_" + self.name)
        self.bm.to_mesh(me)
        self.bm.free()
        for s in self.slots:
            me.materials.append(get_material(s))
        try:
            me.set_sharp_from_angle(angle=math.radians(50))
        except AttributeError:  # older Blender
            me.use_auto_smooth = True
            me.auto_smooth_angle = math.radians(50)
        obj = bpy.data.objects.new("SM_" + self.name, me)
        collection.objects.link(obj)
        return obj


def tri_count(obj):
    return sum(len(p.vertices) - 2 for p in obj.data.polygons)


def mesh_hash(obj):
    """Content hash of a mesh (vertices, faces, UVs, material slots): lets the Unreal import skip
    meshes that did not change, since Blender rewrites every .glb on each run."""
    import hashlib
    h = hashlib.md5()
    me = obj.data
    h.update(";".join(m.name for m in me.materials).encode())
    for v in me.vertices:
        h.update(("%.4f,%.4f,%.4f;" % tuple(v.co)).encode())
    for p in me.polygons:
        h.update((",".join(str(i) for i in p.vertices) + ":%d;" % p.material_index).encode())
    if me.uv_layers:
        for d in me.uv_layers[0].data:
            h.update(("%.4f,%.4f;" % tuple(d.uv)).encode())
    return h.hexdigest()
