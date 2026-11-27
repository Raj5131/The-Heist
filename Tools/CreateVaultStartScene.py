"""Build a realistic dark vault background with animated recessed strip lights."""
import bpy
import math
import os
from mathutils import Vector

ROOT = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
OUT = os.path.join(ROOT, "Content", "Art", "VaultStartScreen")
os.makedirs(OUT, exist_ok=True)


def mat(name, color, metallic=0.0, roughness=0.5, emission=0.0):
    m = bpy.data.materials.new(name)
    m.diffuse_color = (*color, 1.0)
    m.use_nodes = True
    b = m.node_tree.nodes.get("Principled BSDF")
    b.inputs["Base Color"].default_value = (*color, 1.0)
    b.inputs["Metallic"].default_value = metallic
    b.inputs["Roughness"].default_value = roughness
    b.inputs["Emission Color"].default_value = (*color, 1.0)
    b.inputs["Emission Strength"].default_value = emission
    return m


def box(name, location, dimensions, material, bevel=0.0):
    bpy.ops.mesh.primitive_cube_add(location=location)
    o = bpy.context.object
    o.name, o.dimensions = name, dimensions
    bpy.ops.object.transform_apply(location=False, rotation=False, scale=True)
    if bevel:
        mod = o.modifiers.new("Soft edges", "BEVEL")
        mod.width, mod.segments = bevel, 2
    o.data.materials.append(material)
    return o


def cyl(name, location, radius, depth, material, rotation=(0, 0, 0), vertices=32):
    bpy.ops.mesh.primitive_cylinder_add(vertices=vertices, radius=radius, depth=depth, location=location, rotation=rotation)
    o = bpy.context.object
    o.name = name
    o.data.materials.append(material)
    mod = o.modifiers.new("Soft edges", "BEVEL")
    mod.width, mod.segments = 0.03, 2
    return o


def light(name, location, energy, color, size=1.0):
    d = bpy.data.lights.new(name, "POINT")
    d.energy, d.color, d.shadow_soft_size = energy, color, size
    o = bpy.data.objects.new(name, d)
    bpy.context.collection.objects.link(o)
    o.location = location
    return o


def aim(obj, target):
    obj.rotation_euler = (Vector(target) - obj.location).to_track_quat("-Z", "Y").to_euler()


bpy.ops.object.select_all(action="SELECT")
bpy.ops.object.delete(use_global=False)

black = mat("Black powder-coated steel", (0.007, 0.01, 0.014), 0.8, 0.27)
shadow = mat("Shadow steel", (0.002, 0.003, 0.005), 0.7, 0.44)
metal = mat("Brushed vault metal", (0.023, 0.028, 0.034), 0.92, 0.25)
edge = mat("Machined black edge", (0.010, 0.014, 0.019), 0.96, 0.16)
concrete = mat("Dark concrete", (0.008, 0.011, 0.015), 0.04, 0.90)

# A compact room and large simple wall plates provide depth without expensive textures.
box("Floor", (0, 1, -0.15), (14, 14, 0.3), concrete)
box("Ceiling", (0, 1, 7.8), (14, 14, 0.25), shadow)
box("Back wall", (0, 6.5, 3.85), (14, 0.3, 7.9), shadow)
box("Left wall", (-7, 1, 3.85), (0.3, 11, 7.9), black)
box("Right wall", (7, 1, 3.85), (0.3, 11, 7.9), black)
for side in (-1, 1):
    for y in (-2, 1.5, 5):
        box("Wall plate", (side * 6.82, y, 3.7), (0.08, 3, 6.9), metal, 0.025)
for z in (1.2, 3.2, 5.2):
    box("Back wall seam", (0, 6.29, z), (13.5, 0.03, 0.04), edge)

# Two recessed overhead fluorescent bars replace the earlier dot lights.
for i, y_light in enumerate((-1.8, 2.2)):
    box("Ceiling trough", (0, y_light, 7.61), (9.4, 1.05, 0.15), edge, 0.04)
    strip = mat("FlickerStrip_%d" % i, (0.55, 0.70, 0.78), 0.0, 0.22, 12.0)
    box("Flickering ceiling bar", (0, y_light, 7.50), (8.55, 0.46, 0.04), strip, 0.015)
    glow = strip.node_tree.nodes.get("Principled BSDF").inputs["Emission Strength"]
    for frame, value in ((1, 12), (21 + i * 7, 12), (24 + i * 7, 1.8), (26 + i * 7, 10), (49 + i * 3, 12), (51 + i * 3, 0.8), (53 + i * 3, 12), (72, 12)):
        glow.default_value = value
        glow.keyframe_insert("default_value", frame=frame)
    light("Strip spill", (0, y_light, 7.2), 360, (0.56, 0.70, 0.80), 4.0)

# ---------------------------------------------------------------------------
# Detailed vault door. Blender axes: X right, Y away from the camera, Z up.
# Object-name prefixes decide how Tools/SplitVaultGLB.py splits the scene for
# Unreal: "Door " moves with the door, "Handle " spins, "Dial knob" spins,
# "Locking bolt" retracts, everything else is the static room.
# ---------------------------------------------------------------------------
brass = mat("Brass plate", (0.78, 0.60, 0.32), 1.0, 0.3)
led = mat("Status LED", (1.0, 0.05, 0.03), 0.0, 0.4, 6.0)
FACE_ROT = (math.radians(90), 0, 0)          # cylinders / tori facing the camera
DC = Vector((0, 5.92, 3.8))                  # door centre
FRONT = 5.70                                  # door front face (Y)
WHEEL = Vector((0, 5.25, 3.4))               # handle wheel centre
DIAL = Vector((1.85, 5.56, 4.75))            # combination dial centre
HINGE_X, HINGE_Y = -3.6, 5.5                  # door swing axis (matches Unreal)


def activate(o):
    bpy.ops.object.select_all(action="DESELECT")
    o.select_set(True)
    bpy.context.view_layer.objects.active = o


def cut(target, cutter):
    """Boolean-subtract cutter from target, then remove the cutter."""
    mod = target.modifiers.new("Cut", "BOOLEAN")
    mod.operation, mod.object = "DIFFERENCE", cutter
    activate(target)
    bpy.ops.object.modifier_apply(modifier=mod.name)
    bpy.data.objects.remove(cutter, do_unlink=True)


def ring(name, location, r_out, r_in, depth, material, verts=96):
    bpy.ops.mesh.primitive_cylinder_add(vertices=verts, radius=r_out, depth=depth, location=location, rotation=FACE_ROT)
    o = bpy.context.object
    o.name = name
    bpy.ops.mesh.primitive_cylinder_add(vertices=verts, radius=r_in, depth=depth + 0.4, location=location, rotation=FACE_ROT)
    cut(o, bpy.context.object)
    o.data.materials.append(material)
    bev = o.modifiers.new("Soft edges", "BEVEL")
    bev.width, bev.segments, bev.limit_method = 0.02, 2, "ANGLE"
    return o


def torus(name, location, major, minor, material, rotation=FACE_ROT, seg=96):
    bpy.ops.mesh.primitive_torus_add(major_radius=major, minor_radius=minor, major_segments=seg, minor_segments=12,
                                     location=location, rotation=rotation)
    o = bpy.context.object
    o.name = name
    o.data.materials.append(material)
    bpy.ops.object.shade_smooth()
    return o


def radial(angle_deg, radius, centre, y):
    a = math.radians(angle_deg)
    return Vector((centre.x + math.sin(a) * radius, y, centre.z + math.cos(a) * radius)), a


def rivet(name, location, r=0.05, material=None):
    bpy.ops.mesh.primitive_uv_sphere_add(segments=10, ring_count=6, radius=r, location=location)
    o = bpy.context.object
    o.name = name
    o.scale = (1, 0.45, 1)
    bpy.ops.object.transform_apply(location=False, rotation=False, scale=True)
    o.data.materials.append(material or edge)
    bpy.ops.object.shade_smooth()
    return o


# -- Static frame set into the back wall --------------------------------------
surround = box("Frame surround", (0, 6.30, 3.8), (9.4, 0.10, 7.3), edge, 0.02)
bpy.ops.mesh.primitive_cylinder_add(vertices=96, radius=4.32, depth=1.0, location=(0, 6.30, 3.8), rotation=FACE_ROT)
cut(surround, bpy.context.object)
for i in range(18):                                    # rivets around the surround plate
    x = -4.45 + i * (8.9 / 17)
    rivet("Frame rivet", (x, 6.23, 7.27))
    rivet("Frame rivet", (x, 6.23, 0.33))
for i in range(1, 14):
    z = 0.33 + i * (6.94 / 14)
    rivet("Frame rivet", (-4.45, 6.23, z))
    rivet("Frame rivet", (4.45, 6.23, z))
ring("Frame ring", (0, 6.02, 3.8), 4.32, 3.60, 0.56, metal)          # deep steel jamb
torus("Frame collar", (0, 5.76, 3.8), 3.90, 0.16, edge)              # rounded front lip
for ang in range(0, 360, 15):                                         # bolts on the jamb face
    pos, a = radial(ang, 4.12, DC, 5.73)
    cyl("Frame bolt", pos, 0.055, 0.05, edge, FACE_ROT, 6)

# Hinges on the left: static barrels and brackets; the door carries the arms.
for z in (2.1, 5.5):
    cyl("Hinge barrel", (HINGE_X, HINGE_Y, z), 0.17, 0.78, edge, (0, 0, 0), 24)
    cyl("Hinge cap", (HINGE_X, HINGE_Y, z + 0.42), 0.12, 0.06, metal, (0, 0, 0), 24)
    cyl("Hinge cap", (HINGE_X, HINGE_Y, z - 0.42), 0.12, 0.06, metal, (0, 0, 0), 24)
    box("Hinge bracket", (-4.05, 5.82, z), (0.75, 0.42, 0.62), edge, 0.03)
    for dz in (-0.2, 0.2):
        rivet("Hinge rivet", (-4.25, 5.60, z + dz), 0.045)

# -- Door slab and face ----------------------------------------------------------
cyl("Door slab", DC, 3.55, 0.44, metal, FACE_ROT, 128).modifiers["Soft edges"].width = 0.06
torus("Door edge lip", (0, FRONT, 3.8), 3.50, 0.05, edge)
torus("Door face ring", (0, FRONT - 0.01, 3.8), 3.28, 0.035, edge)
torus("Door face ring", (0, FRONT - 0.01, 3.8), 2.82, 0.03, edge)
cyl("Door inner plate", (0, FRONT - 0.02, 3.8), 2.72, 0.05, black, FACE_ROT, 128)
for r in (2.3, 1.85):                                    # machined grooves on the plate
    torus("Door groove", (0, FRONT - 0.045, 3.8), r, 0.012, edge)
for ang in range(0, 360, 18):                            # hex bolt heads between the rings
    pos, a = radial(ang + 9, 3.05, DC, FRONT - 0.03)
    o = cyl("Door bolt head", pos, 0.075, 0.06, edge, FACE_ROT, 6)
    o.rotation_euler[1] = a
cyl("Door wheel boss", (WHEEL.x, 5.55, WHEEL.z), 0.34, 0.26, edge, FACE_ROT, 48)
cyl("Door wheel boss", (WHEEL.x, 5.42, WHEEL.z), 0.24, 0.06, metal, FACE_ROT, 48)
nameplate = box("Door nameplate", (0, FRONT - 0.04, 1.52), (1.5, 0.03, 0.34), brass, 0.012)
for x in (-0.66, 0.66):
    rivet("Door nameplate screw", (x, FRONT - 0.06, 1.52), 0.025, edge)
for z in (2.1, 5.5):                                     # hinge arms tie the slab to the barrels
    box("Door hinge arm", (-3.25, 5.58, z), (0.75, 0.2, 0.42), edge, 0.03)
    cyl("Door hinge knuckle", (HINGE_X, HINGE_Y, z), 0.19, 0.2, metal, (0, 0, 0), 24)

# Combination dial: fixed graduated ring on the door, spinning knob on top.
cyl("Door dial ring", (DIAL.x, 5.66, DIAL.z), 0.56, 0.05, metal, FACE_ROT, 64)
torus("Door dial ring lip", (DIAL.x, 5.64, DIAL.z), 0.56, 0.018, edge, seg=64)
for i in range(50):
    pos, a = radial(i * 7.2, 0.49, DIAL, 5.632)
    tick = box("Door dial tick", pos, (0.014, 0.012, 0.09 if i % 5 == 0 else 0.05), black)
    tick.rotation_euler[1] = a
box("Door dial index", (DIAL.x, 5.632, DIAL.z + 0.6), (0.05, 0.02, 0.07), brass)
cyl("Dial knob body", (DIAL.x, DIAL.y, DIAL.z), 0.36, 0.16, edge, FACE_ROT, 64)
cyl("Dial knob face", (DIAL.x, 5.475, DIAL.z), 0.29, 0.02, metal, FACE_ROT, 64)
cyl("Dial knob grip", (DIAL.x, 5.465, DIAL.z), 0.09, 0.04, edge, FACE_ROT, 24)
for i in range(36):                                      # knurled grip
    pos, a = radial(i * 10, 0.365, DIAL, DIAL.y)
    g = box("Dial knob ridge", pos, (0.03, 0.15, 0.02), edge)
    g.rotation_euler[1] = a
for i in range(10):                                      # number marks on the knob face
    pos, a = radial(i * 36, 0.24, DIAL, 5.462)
    m = box("Dial knob mark", pos, (0.012, 0.008, 0.05), black)
    m.rotation_euler[1] = a

# Spoked handle wheel (spins as one piece).
torus("Handle rim", WHEEL, 0.95, 0.055, edge)
cyl("Handle hub", WHEEL, 0.2, 0.26, metal, FACE_ROT, 32)
cyl("Handle hub cap", (WHEEL.x, WHEEL.y - 0.14, WHEEL.z), 0.12, 0.04, edge, FACE_ROT, 32)
for ang in range(0, 360, 60):
    a = math.radians(ang)
    d = Vector((math.sin(a), 0, math.cos(a)))
    cyl("Handle spoke", WHEEL + d * 0.57, 0.04, 0.76, edge, (0, a, 0), 16)
    cyl("Handle knob", WHEEL + d * 0.95 + Vector((0, -0.13, 0)), 0.065, 0.26, metal, FACE_ROT, 20)
    rivet("Handle knob end", WHEEL + d * 0.95 + Vector((0, -0.27, 0)), 0.07, metal)

# Locking bolts that run out of the door edge into the jamb (retract when unlocking).
for ang in range(15, 360, 30):
    a = math.radians(ang)
    d = Vector((math.sin(a), 0, math.cos(a)))
    cyl("Locking bolt", DC + d * 3.68, 0.13, 0.78, metal, (0, a, 0), 24)

# -- Room dressing -------------------------------------------------------------
box("Threshold plate", (0, 5.35, 0.02), (8.2, 1.5, 0.05), edge, 0.01)
for i in range(9):
    rivet("Threshold rivet", (-3.9 + i * 0.975, 4.66, 0.05), 0.04)
for side in (-1, 1):                                     # rivets down the wall-plate edges
    for y in (-2, 1.5, 5):
        for dy in (-1.38, 1.38):
            for k in range(12):
                rivet("Wall rivet", (side * 6.77, y + dy, 0.55 + k * 0.56), 0.04)

# Conduit along the right wall feeding a keypad next to the door.
cyl("Conduit run", (6.55, 0.15, 6.95), 0.055, 12.3, black, (math.radians(90), 0, 0), 16)
cyl("Conduit run", (5.92, 6.25, 6.95), 0.055, 1.27, black, (0, math.radians(90), 0), 16)
cyl("Conduit drop", (5.3, 6.25, 5.85), 0.055, 2.2, black, (0, 0, 0), 16)
for y in range(-5, 7, 2):
    box("Conduit clamp", (6.6, y, 6.95), (0.14, 0.08, 0.16), metal, 0.01)
box("Keypad housing", (5.3, 6.24, 4.45), (0.55, 0.12, 0.8), edge, 0.02)
box("Keypad bezel", (5.3, 6.17, 4.55), (0.42, 0.03, 0.5), black, 0.01)
for r_ in range(4):
    for c_ in range(3):
        box("Keypad key", (5.18 + c_ * 0.12, 6.15, 4.72 - r_ * 0.11), (0.08, 0.025, 0.07), metal, 0.008)
box("Keypad screen", (5.3, 6.155, 4.94), (0.32, 0.02, 0.1), black)
cyl("Status LED", (5.48, 6.15, 4.17), 0.025, 0.03, led, FACE_ROT, 12)

# Minimal cold fill. The bar lights remain the visible practical lighting.
light("Door fill", (0, 0.8, 4.8), 400, (0.12, 0.20, 0.29), 2.0)
light("Left rim", (-5.8, -1.2, 3.4), 140, (0.06, 0.11, 0.18), 1.8)
light("Right rim", (5.8, -1.2, 3.4), 140, (0.06, 0.11, 0.18), 1.8)

bpy.ops.object.camera_add(location=(0, -8.7, 3.8))
camera = bpy.context.object
camera.name, camera.data.lens = "StartScreenCamera", 30
aim(camera, (0, 4.7, 5.55))

scene = bpy.context.scene
scene.camera = camera
scene.render.engine = "BLENDER_EEVEE"
scene.render.resolution_x, scene.render.resolution_y, scene.render.resolution_percentage = 1920, 1080, 50
scene.render.image_settings.file_format = "PNG"
scene.render.filepath = os.path.join(OUT, "VaultStartPreview.png")
scene.world.color = (0.0005, 0.0008, 0.0012)
scene.frame_start, scene.frame_end = 1, 72
# The emissive strips are deliberately bright. This also avoids relying on
# compositor APIs that changed in Blender 5 while keeping the scene portable.

# Smooth-shade curved parts while keeping hard edges crisp (no faceted rings).
for o in bpy.context.scene.objects:
    if o.type == "MESH":
        activate(o)
        bpy.ops.object.shade_smooth_by_angle(angle=math.radians(35))

bpy.ops.wm.save_as_mainfile(filepath=os.path.join(OUT, "VaultStartScene.blend"))
bpy.ops.export_scene.gltf(filepath=os.path.join(OUT, "SM_VaultStartScene.glb"), export_format="GLB", export_animations=False, export_apply=True)
bpy.ops.render.render(write_still=True)
print("Created updated vault start scene in " + OUT)
