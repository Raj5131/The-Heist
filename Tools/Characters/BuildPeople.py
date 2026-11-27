"""Rebuild Microsoft Rocketbox people (MIT licence) on the game's UE5 mannequin skeleton, in Blender.

  Blender -b --factory-startup -P Tools/Characters/BuildPeople.py -- people [Name ...]
  Blender -b --factory-startup -P Tools/Characters/BuildPeople.py -- anims

Why: every system in the game (ABP_Unarmed, the crouch/swim/car clips, vehicle seating, the crowd
animation) runs on /Game/Characters/Mannequins SK_Mannequin. Instead of a second skeleton and a
retarget step at runtime, each person's own skin is re-bound to the mannequin's bone hierarchy:

* joints are moved to where that person's joints are (their proportions are kept);
* each bone keeps the mannequin's axis convention, turned by the small rotation D that takes the
  mannequin's limb onto the person's limb, so a mannequin animation poses the person the same way;
* the person's skin weights are renamed onto the mannequin bones (face bones fold into the head).

The skeleton comes from the mannequin itself (exported by ExportMannyFBX.py), so the FBX that goes
back to Unreal uses exactly the frames Unreal wrote.

`anims` converts Rocketbox motion-capture clips (walks, runs, idles, turns) into mannequin bone
tracks: ArtSource/Characters/Anims/<clip>.json, written into AnimSequences by ImportPeople.py.

Input:  ArtSource/Characters/Rocketbox/_raw/{avatars/<Name>/, anims/}   (downloaded, not in git)
Output: ArtSource/Characters/People/<Name>/{<Name>.fbx, *_D.png, *_N.png}
"""
import json
import math
import os
import sys

import bpy
from mathutils import Matrix, Quaternion, Vector

HERE = os.path.dirname(os.path.abspath(__file__))
ROOT = os.path.dirname(os.path.dirname(HERE))
RAW = os.path.join(ROOT, "ArtSource", "Characters", "Rocketbox", "_raw")
OUT = os.path.join(ROOT, "ArtSource", "Characters", "People")
ANIM_OUT = os.path.join(ROOT, "ArtSource", "Characters", "Anims")
MANNY = os.path.join(ROOT, "ArtSource", "Characters", "Mannequin", "SKM_Manny_Simple.fbx")
SKEL_JSON = os.path.join(ROOT, "ArtSource", "Anims", "MannequinSkeleton.json")

# Story cast get sharper faces; everyone else is a background pedestrian.
CAST = {"Male_Adult_08", "Male_Adult_09", "Male_Adult_10", "Male_Adult_04", "Male_Adult_16", "Business_Male_01",
        "Business_Male_04", "Security_Male_01", "Female_Adult_05", "Female_Adult_11", "Business_Female_01", "Business_Female_02"}


def log(*a):
    print("HEIST_PEOPLE", *a, flush=True)


# --------------------------------------------------------------------------- bone mapping
MAP = {"pelvis": "Bip01 Pelvis", "spine_01": "Bip01 Spine", "spine_03": "Bip01 Spine1", "spine_05": "Bip01 Spine2",
       "neck_01": "Bip01 Neck", "head": "Bip01 Head"}
FINGERS = (("thumb", "0"), ("index", "1"), ("middle", "2"), ("ring", "3"), ("pinky", "4"))
for s, S in (("l", "L"), ("r", "R")):
    MAP.update({"clavicle_" + s: "Bip01 %s Clavicle" % S, "upperarm_" + s: "Bip01 %s UpperArm" % S,
                "lowerarm_" + s: "Bip01 %s Forearm" % S, "hand_" + s: "Bip01 %s Hand" % S,
                "thigh_" + s: "Bip01 %s Thigh" % S, "calf_" + s: "Bip01 %s Calf" % S,
                "foot_" + s: "Bip01 %s Foot" % S, "ball_" + s: "Bip01 %s Toe0" % S})
    for f, k in FINGERS:
        MAP["%s_01_%s" % (f, s)] = "Bip01 %s Finger%s" % (S, k)
        MAP["%s_02_%s" % (f, s)] = "Bip01 %s Finger%s1" % (S, k)
        MAP["%s_03_%s" % (f, s)] = "Bip01 %s Finger%s2" % (S, k)
RB_TO_UE = {v: k for k, v in MAP.items()}

# Direction each mapped bone points (towards this mapped child); None = keep a fixed world direction.
AIM = {"pelvis": "spine_01", "spine_01": "spine_03", "spine_03": "spine_05", "spine_05": "neck_01", "neck_01": "head", "head": None}
for s in "lr":
    AIM.update({"clavicle_" + s: "upperarm_" + s, "upperarm_" + s: "lowerarm_" + s, "lowerarm_" + s: "hand_" + s,
                "hand_" + s: "middle_01_" + s, "thigh_" + s: "calf_" + s, "calf_" + s: "foot_" + s,
                "foot_" + s: "ball_" + s, "ball_" + s: None})
    for f, _ in FINGERS:
        AIM["%s_01_%s" % (f, s)] = "%s_02_%s" % (f, s)
        AIM["%s_02_%s" % (f, s)] = "%s_03_%s" % (f, s)
        AIM["%s_03_%s" % (f, s)] = None
# Unmapped mannequin bones: placed between two mapped joints, turned like `like`.
BETWEEN = {"spine_02": ("spine_01", "spine_03"), "spine_04": ("spine_03", "spine_05"), "neck_02": ("neck_01", "head")}
for s in "lr":
    BETWEEN.update({"upperarm_twist_01_" + s: ("upperarm_" + s, "lowerarm_" + s), "upperarm_twist_02_" + s: ("upperarm_" + s, "lowerarm_" + s),
                    "lowerarm_twist_01_" + s: ("lowerarm_" + s, "hand_" + s), "lowerarm_twist_02_" + s: ("lowerarm_" + s, "hand_" + s),
                    "thigh_twist_01_" + s: ("thigh_" + s, "calf_" + s), "thigh_twist_02_" + s: ("thigh_" + s, "calf_" + s),
                    "calf_twist_01_" + s: ("calf_" + s, "foot_" + s), "calf_twist_02_" + s: ("calf_" + s, "foot_" + s)})
    for f in ("index", "middle", "ring", "pinky"):
        BETWEEN["%s_metacarpal_%s" % (f, s)] = ("hand_" + s, "%s_01_%s" % (f, s))
FOLLOW = {"ik_foot_l": "foot_l", "ik_foot_r": "foot_r", "ik_hand_l": "hand_l", "ik_hand_r": "hand_r", "ik_hand_gun": "hand_r"}


def secondary(bone, P):
    """A second reference direction for a bone's frame (P: joint positions of that skeleton)."""
    s = bone[-1] if bone.endswith(("_l", "_r")) else None
    if s and (bone.startswith(("hand_", "thumb_", "index_", "middle_", "ring_", "pinky_"))):
        return P["pinky_01_" + s] - P["index_01_" + s]
    if s and bone.startswith(("clavicle_", "upperarm_", "lowerarm_")):
        return Vector((0.0, -1.0, 0.0))          # forward (characters face -Y in Blender)
    if s and bone.startswith(("foot_", "ball_")):
        return Vector((1.0, 0.0, 0.0))
    return Vector((1.0, 0.0, 0.0))               # the character's left


def frame(p, s):
    p = p.normalized()
    s = (s - p * s.dot(p))
    if s.length < 1e-6:
        s = Vector((0.0, 0.0, 1.0)) - p * p.z
    s.normalize()
    t = p.cross(s)
    return Matrix((p, s, t)).transposed()


def direction(bone, P):
    c = AIM.get(bone)
    if c:
        return P[c] - P[bone]
    if bone == "head":
        return Vector((0.0, 0.0, 1.0))
    if bone.startswith("ball_"):
        return P[bone] - P["foot_" + bone[-1]]
    # last finger joint: continue the previous segment
    prev = bone.replace("_03_", "_02_")
    return P[bone] - P[prev]


def conform_deltas(PM, PR):
    """D[bone]: rotation (Blender world) taking the mannequin bone's frame onto the person's limb."""
    D = {}
    for b in MAP:
        Fm = frame(direction(b, PM), secondary(b, PM))
        Fr = frame(direction(b, PR), secondary(b, PR))
        D[b] = (Fr @ Fm.transposed()).to_quaternion()
    return D


# --------------------------------------------------------------------------- scene helpers
def reset():
    bpy.ops.wm.read_factory_settings(use_empty=True)
    bpy.context.scene.render.fps = 30


def import_fbx(path):
    before = set(bpy.data.objects)
    bpy.ops.import_scene.fbx(filepath=path, use_anim=True, ignore_leaf_bones=False, automatic_bone_orientation=False)
    return [o for o in bpy.data.objects if o not in before]


def joints(arm):
    return {b.name: arm.matrix_world @ b.head_local for b in arm.data.bones}


def manny():
    objs = import_fbx(MANNY)
    arm = next(o for o in objs if o.type == "ARMATURE")
    mesh = next(o for o in objs if o.type == "MESH")
    return objs, arm, mesh


def rocket(path):
    objs = import_fbx(path)
    arm = next(o for o in objs if o.type == "ARMATURE")
    meshes = [o for o in objs if o.type == "MESH"]
    return objs, arm, meshes


def person_joints(PM, PR_rb):
    """Mannequin-named joint positions for the person (mapped joints from Rocketbox, the rest placed)."""
    PR = {ue: PR_rb[rb] for ue, rb in MAP.items()}
    for b, (a, c) in BETWEEN.items():
        if b not in PM:
            continue
        seg = PM[c] - PM[a]
        f = max(0.0, min(1.0, (PM[b] - PM[a]).dot(seg) / max(seg.length_squared, 1e-9)))
        PR[b] = PR[a].lerp(PR[c], f)
    return PR


# --------------------------------------------------------------------------- people
def build_person(name):
    src_dir = os.path.join(RAW, "avatars", name)
    reset()
    m_objs, arm, m_mesh = manny()
    PM = joints(arm)
    r_objs, r_arm, r_meshes = rocket(os.path.join(src_dir, name + ".fbx"))
    PR = person_joints(PM, joints(r_arm))
    D = conform_deltas(PM, PR)

    # -- move the mannequin's joints and turn its frames
    bpy.context.view_layer.objects.active = arm
    for o in bpy.context.view_layer.objects:
        o.select_set(o == arm)
    bpy.ops.object.mode_set(mode="EDIT")
    W = arm.matrix_world
    Winv = W.inverted()
    eb = arm.data.edit_bones
    for b in eb:
        b.use_connect = False
    world_rot = W.to_3x3().normalized()
    new = {}
    for b in eb:
        n = b.name
        rot_world = world_rot @ b.matrix.to_3x3()
        pos = W @ b.head
        if n in MAP:
            q = D[n]
            pos = PR[n]
        elif n in BETWEEN:
            q = D[BETWEEN[n][0]]
            pos = PR[n]
        elif n in FOLLOW:
            q = Quaternion()
            pos = PR[FOLLOW[n]]
        else:
            q = Quaternion()
        r = q.to_matrix() @ rot_world
        new[n] = (Winv @ pos, world_rot.inverted() @ r)
    for b in eb:
        p, r = new[b.name]
        length = b.length
        mat = r.to_4x4()
        mat.translation = p
        b.matrix = mat
        b.length = length
    bpy.ops.object.mode_set(mode="OBJECT")

    # -- swap the skin: the person's mesh, weights renamed onto the mannequin bones
    bpy.data.objects.remove(m_mesh, do_unlink=True)
    keep = max(r_meshes, key=lambda o: len(o.data.polygons))
    for o in r_meshes:
        if o is not keep:
            bpy.data.objects.remove(o, do_unlink=True)
    mesh = keep
    mw = mesh.matrix_world.copy()
    mesh.parent = None
    mesh.data.transform(Winv @ mw)
    mesh.matrix_world = Matrix.Identity(4)
    for md in list(mesh.modifiers):
        mesh.modifiers.remove(md)
    names = [g.name for g in mesh.vertex_groups]

    def target(rb):
        if rb in RB_TO_UE:
            return RB_TO_UE[rb]
        if rb.startswith("Bip01 ") and not any(k in rb for k in (" L ", " R ", "Pelvis", "Spine")):
            return "head"                      # eyes, jaw, lips, brows
        return None
    acc = {}
    for v in mesh.data.vertices:
        w = {}
        for g in v.groups:
            t = target(names[g.group])
            if t and g.weight > 0.0:
                w[t] = w.get(t, 0.0) + g.weight
        acc[v.index] = w
    mesh.vertex_groups.clear()
    groups = {}
    unweighted = 0
    for vi, w in acc.items():
        if not w:
            w = {"pelvis": 1.0}
            unweighted += 1
        tot = sum(w.values())
        for t, x in w.items():
            if t not in groups:
                groups[t] = mesh.vertex_groups.new(name=t)
            groups[t].add([vi], x / tot, "REPLACE")
    mesh.parent = arm
    mesh.matrix_parent_inverse = Matrix.Identity(4)
    mod = mesh.modifiers.new("Armature", "ARMATURE")
    mod.object = arm
    mesh.name = "SKM_" + name

    # -- materials: Body / Head / Hair slots, textures resized and saved beside the FBX
    out_dir = os.path.join(OUT, name)
    os.makedirs(out_dir, exist_ok=True)
    size = 2048 if name in CAST else 1024
    for slot in mesh.material_slots:
        m = slot.material
        low = m.name.lower()
        kind = "Hair" if "opacity" in low else ("Head" if "head" in low else ("Gear" if "equipment" in low else "Body"))
        m.name = kind
        prefix = m.name
        tex = {}
        for f in os.listdir(src_dir):
            fl = f.lower()
            if not fl.endswith(".tga"):
                continue
            part = {"Hair": "opacity", "Gear": "equipment"}.get(kind, kind.lower())
            if ("_%s_" % part) in fl or (kind == "Hair" and "opacity" in fl):
                if "color" in fl:
                    tex["D"] = f
                elif "normal" in fl:
                    tex["N"] = f
        for k, f in tex.items():
            img = bpy.data.images.load(os.path.join(src_dir, f))
            s = size if kind != "Hair" else min(size, 1024)
            if img.size[0] > s:
                img.scale(s, s)
            img.filepath_raw = os.path.join(out_dir, "T_%s_%s_%s.png" % (name, prefix, k))
            img.file_format = "PNG"
            img.save()
    for o in r_objs:
        if o.name in bpy.data.objects and o is not mesh:
            bpy.data.objects.remove(o, do_unlink=True)

    # -- export (only the armature and the skin; the importer's scale empty is left out)
    for o in bpy.data.objects:
        o.select_set(o in (arm, mesh))
    bpy.context.view_layer.objects.active = arm
    fbx = os.path.join(out_dir, name + ".fbx")
    bpy.ops.export_scene.fbx(filepath=fbx, use_selection=True, object_types={"ARMATURE", "MESH"}, add_leaf_bones=False,
                             bake_anim=False, use_armature_deform_only=False, mesh_smooth_type="FACE", use_tspace=False,
                             apply_scale_options="FBX_SCALE_NONE", apply_unit_scale=True)
    height = max((W @ Vector(v.co)).z for v in mesh.data.vertices)
    log("built", name, "height %.3f m" % height, "tris", sum(len(p.vertices) - 2 for p in mesh.data.polygons),
        "unweighted", unweighted, "slots", [s.material.name for s in mesh.material_slots])
    return D


# --------------------------------------------------------------------------- animation (mocap -> mannequin tracks)
def S_quat(q):
    """A world rotation in Blender (right-handed, faces -Y) as the same rotation in Unreal component space."""
    return (-q.x, q.y, -q.z, q.w)


def qmul(a, b):
    ax, ay, az, aw = a
    bx, by, bz, bw = b
    return (aw * bx + ax * bw + ay * bz - az * by, aw * by - ax * bz + ay * bw + az * bx,
            aw * bz + ax * by - ay * bx + az * bw, aw * bw - ax * bx - ay * by - az * bz)


def qinv(q):
    return (-q[0], -q[1], -q[2], q[3])


def convert_anims(reference):
    """reference: {'m': avatar name, 'f': avatar name} whose rest pose defines the mapping for that gender."""
    skel = json.load(open(SKEL_JSON))
    bones = [b["name"] for b in skel["bones"]]
    parent = {b["name"]: b["parent"] for b in skel["bones"]}
    ref_world = {b["name"]: tuple(b["world"]["rot"]) for b in skel["bones"]}
    ref_local = {b["name"]: tuple(b["local"]["rot"]) for b in skel["bones"]}
    pelvis_ue = skel["bones"][bones.index("pelvis")]["world"]["loc"]
    os.makedirs(ANIM_OUT, exist_ok=True)
    rest = {}
    for g, avatar in reference.items():
        reset()
        _m, arm, _mm = manny()
        PM = joints(arm)
        _r, r_arm, _rm = rocket(os.path.join(RAW, "avatars", avatar, avatar + ".fbx"))
        PRb = joints(r_arm)
        PR = person_joints(PM, PRb)
        D = conform_deltas(PM, PR)
        # The skeleton dump has no parent links: take the hierarchy from the mannequin itself.
        for b in arm.data.bones:
            parent[b.name] = b.parent.name if b.parent else "root"
        parent["root"] = None
        rest_rot = {b.name: (r_arm.matrix_world @ b.matrix_local).to_3x3().normalized().to_quaternion() for b in r_arm.data.bones}
        rest[g] = (D, rest_rot, PRb["Bip01 Pelvis"].z, pelvis_ue[2])
    for f in sorted(os.listdir(os.path.join(RAW, "anims"))):
        if not f.endswith(".fbx"):
            continue
        clip = f[:-4]
        g = "f" if clip.startswith("f_") else "m"
        D, rest_rot, rb_pelvis_h, ue_pelvis_h = rest[g]
        reset()
        objs = import_fbx(os.path.join(RAW, "anims", f))
        arm = next(o for o in objs if o.type == "ARMATURE")
        act = arm.animation_data.action if arm.animation_data else None
        if not act:
            log("no action in", f)
            continue
        f0, f1 = int(act.frame_range[0]), int(act.frame_range[1])
        scale = ue_pelvis_h / (rb_pelvis_h * 100.0)
        sc = bpy.context.scene
        # The Rocketbox root (the armature object) is the pelvis and carries the travel and the turn.
        # Walks and runs become in-place cycles (the straight-line travel is taken out and becomes the
        # clip's speed); turns keep facing forward (a smoothstep heading curve is taken out, and the
        # game turns the person along the same curve).
        sc.frame_set(f0)
        p_first = (arm.matrix_world @ arm.pose.bones["Bip01 Pelvis"].head).copy()
        yaw_first = arm.matrix_world.to_euler().z
        sc.frame_set(f1)
        p_last = (arm.matrix_world @ arm.pose.bones["Bip01 Pelvis"].head).copy()
        yaw_last = arm.matrix_world.to_euler().z
        travel = (p_last - p_first)
        travel.z = 0.0
        turning = "turn" in clip
        turn = math.atan2(math.sin(yaw_last - yaw_first), math.cos(yaw_last - yaw_first)) if turning else 0.0
        if turning:                      # +180 and -180 look the same: the clip's name says which way
            turn = abs(turn) if "left" in clip else -abs(turn)
        dur = (f1 - f0) / sc.render.fps
        speed = 0.0 if turning or "idle" in clip else travel.length * 100.0 * scale / dur
        frames = []
        for fr in range(f0, f1 + 1):
            sc.frame_set(fr)
            u = (fr - f0) / max(1, f1 - f0)
            undo = Quaternion((0.0, 0.0, 1.0), -turn * (u * u * (3 - 2 * u)))
            world = {}
            for b in bones:
                rb = MAP.get(b)
                if rb and rb in arm.pose.bones:
                    pb = arm.pose.bones[rb]
                    now = undo @ (arm.matrix_world @ pb.matrix).to_3x3().normalized().to_quaternion()
                    delta = now @ rest_rot[rb].inverted()               # how this bone turned from the rest pose (Blender world)
                    q = (delta @ D[b]).normalized()                     # ... applied to the conformed mannequin frame
                    world[b] = qmul(S_quat(q), ref_world[b])
                elif parent[b] and parent[b] in world:
                    world[b] = qmul(world[parent[b]], ref_local[b])
                else:
                    world[b] = ref_world[b]
            local = {}
            for b in bones:
                p = parent[b]
                local[b] = world[b] if not p else qmul(qinv(world[p]), world[b])
            pel = arm.matrix_world @ arm.pose.bones["Bip01 Pelvis"].head
            pel = p_first + undo @ (pel - p_first) - (travel * u if not turning else Vector())
            pel_ue = (pel.x * 100.0 * scale, -pel.y * 100.0 * scale, pel.z * 100.0 * scale)
            frames.append(dict(pelvis=pel_ue, rot={b: [round(c, 6) for c in local[b]] for b in bones if MAP.get(b) or b in BETWEEN}))
        json.dump(dict(clip=clip, fps=sc.render.fps, speed=speed, turn=math.degrees(turn), frames=frames), open(os.path.join(ANIM_OUT, clip + ".json"), "w"))
        log("anim", clip, "frames", len(frames), "speed %.0f cm/s" % speed, "turn %.0f" % math.degrees(turn), "len %.2f s" % dur)


# --------------------------------------------------------------------------- main
argv = sys.argv[sys.argv.index("--") + 1:] if "--" in sys.argv else []
mode = argv[0] if argv else "people"
if mode == "people":
    names = argv[1:] or sorted(os.listdir(os.path.join(RAW, "avatars")))
    for n in names:
        try:
            build_person(n)
        except Exception as e:  # noqa: BLE001
            import traceback
            traceback.print_exc()
            log("FAILED", n, e)
elif mode == "anims":
    convert_anims({"m": "Male_Adult_08", "f": "Female_Adult_08"})
log("DONE", mode)
