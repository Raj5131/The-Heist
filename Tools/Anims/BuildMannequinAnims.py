"""Author the crouch and swim animations for the UE5 mannequin, directly as AnimSequence assets.

UnrealEditor-Cmd Heist.uproject -run=pythonscript -script="$PWD/Tools/Anims/BuildMannequinAnims.py" -EnablePlugins=PythonScriptPlugin -unattended

The free mannequin pack has no crouch or swim animations. These are posed procedurally on the
real skeleton (reference pose read from the asset): legs by two-bone IK toward planted or cycling
ankle targets, spine / neck / arms / feet aimed at target directions, every frame keyed at 30 fps.
Writes /Game/Characters/Mannequins/Anims/Heist/A_Heist_{CrouchIdle,CrouchWalk,SwimTread,SwimForward}.

Component space of the mannequin: +Y forward, +X the character's left, +Z up, centimetres.
"""
import math

import unreal

FPS = 30
DEST = "/Game/Characters/Mannequins/Anims/Heist"


def log(msg):
    unreal.log_warning("HEIST_ANIM " + msg)


# --------------------------------------------------------------------------- small vector / quat math
def add(a, b): return (a[0] + b[0], a[1] + b[1], a[2] + b[2])
def sub(a, b): return (a[0] - b[0], a[1] - b[1], a[2] - b[2])
def mul(a, s): return (a[0] * s, a[1] * s, a[2] * s)
def dot(a, b): return a[0] * b[0] + a[1] * b[1] + a[2] * b[2]
def cross(a, b): return (a[1] * b[2] - a[2] * b[1], a[2] * b[0] - a[0] * b[2], a[0] * b[1] - a[1] * b[0])
def length(a): return math.sqrt(dot(a, a))


def norm(a):
    l = length(a)
    return (a[0] / l, a[1] / l, a[2] / l) if l > 1e-9 else (0.0, 0.0, 1.0)


def qmul(a, b):
    ax, ay, az, aw = a
    bx, by, bz, bw = b
    return (aw * bx + ax * bw + ay * bz - az * by,
            aw * by - ax * bz + ay * bw + az * bx,
            aw * bz + ax * by - ay * bx + az * bw,
            aw * bw - ax * bx - ay * by - az * bz)


def qinv(q): return (-q[0], -q[1], -q[2], q[3])


def qrot(q, v):
    u = (q[0], q[1], q[2])
    t = mul(cross(u, v), 2.0)
    return add(add(v, mul(t, q[3])), cross(u, t))


def qaxis(axis, ang):
    axis = norm(axis)
    s = math.sin(ang / 2)
    return (axis[0] * s, axis[1] * s, axis[2] * s, math.cos(ang / 2))


def qbetween(a, b):
    a, b = norm(a), norm(b)
    d = max(-1.0, min(1.0, dot(a, b)))
    if d > 0.999999:
        return (0.0, 0.0, 0.0, 1.0)
    if d < -0.999999:
        perp = cross(a, (1, 0, 0)) if abs(a[0]) < 0.9 else cross(a, (0, 1, 0))
        return qaxis(perp, math.pi)
    return qaxis(cross(a, b), math.acos(d))


def qnorm(q):
    l = math.sqrt(sum(c * c for c in q))
    return tuple(c / l for c in q)


# --------------------------------------------------------------------------- skeleton
mesh = unreal.load_asset("/Game/Characters/Mannequins/Meshes/SKM_Manny_Simple")
skel = mesh.get_editor_property("skeleton")
ref = unreal.AnimPoseExtensions.get_reference_pose(skel)
NAMES = [str(n) for n in unreal.AnimPoseExtensions.get_bone_names(ref)]


def tr(t):
    q = t.rotation
    return (t.translation.x, t.translation.y, t.translation.z), (q.x, q.y, q.z, q.w)


LOCAL = {n: tr(unreal.AnimPoseExtensions.get_ref_bone_pose(ref, n, unreal.AnimPoseSpaces.LOCAL)) for n in NAMES}
WORLD = {n: tr(unreal.AnimPoseExtensions.get_ref_bone_pose(ref, n, unreal.AnimPoseSpaces.WORLD)) for n in NAMES}

# Parents: the bone whose world transform composes with this bone's local transform to its world.
PARENT = {}
for i, n in enumerate(NAMES):
    if i == 0:
        PARENT[n] = None
        continue
    lp, lr = LOCAL[n]
    wp, wr = WORLD[n]
    best, err = None, 1e9
    for m in NAMES[:i]:
        mp, mr = WORLD[m]
        p = add(mp, qrot(mr, lp))
        e = length(sub(p, wp))
        if e < err:
            best, err = m, e
    PARENT[n] = best
log("bones %d, parent(calf_l)=%s parent(hand_l)=%s" % (len(NAMES), PARENT.get("calf_l"), PARENT.get("hand_l")))
REF_POS = {n: WORLD[n][0] for n in NAMES}
UP, FWD, LEFT = (0.0, 0.0, 1.0), (0.0, 1.0, 0.0), (1.0, 0.0, 0.0)


def seg_len(a, b):
    return length(sub(REF_POS[b], REF_POS[a]))


THIGH, SHIN = seg_len("thigh_l", "calf_l"), seg_len("calf_l", "foot_l")


def two_bone_knee(hip, target, pole):
    """Knee position for a leg of THIGH/SHIN lengths reaching from hip toward target, bending toward pole."""
    d_vec = sub(target, hip)
    d = max(abs(THIGH - SHIN) + 0.5, min(length(d_vec), THIGH + SHIN - 0.5))
    u = norm(d_vec)
    v = sub(pole, mul(u, dot(pole, u)))
    v = norm(v)
    cos_a = (THIGH * THIGH + d * d - SHIN * SHIN) / (2 * THIGH * d)
    sin_a = math.sqrt(max(0.0, 1 - cos_a * cos_a))
    return add(hip, add(mul(u, THIGH * cos_a), mul(v, THIGH * sin_a)))


# --------------------------------------------------------------------------- posing
def solve(pose):
    """pose: dict with optional keys
         pelvis_offset (vec), pelvis_rot (quat, component space)
         rot[bone] = extra rotation (quat, component space) applied at the bone
         aim[bone] = (child bone, desired direction or callable(positions) -> direction)
         leg[side] = (ankle target, pole direction)
       Returns {bone: (local position, local rotation)} for every bone that differs from the reference."""
    pos, rot = {}, {}
    out = {}
    for n in NAMES:
        p = PARENT[n]
        lp, lr = LOCAL[n]
        if p is None:
            pos[n], rot[n] = WORLD[n]
            continue
        r = qmul(rot[p], lr)
        x = add(pos[p], qrot(rot[p], lp))
        moved = False
        if n == "pelvis":
            if "pelvis_offset" in pose:
                x = add(x, pose["pelvis_offset"])
                moved = True
            if "pelvis_rot" in pose:
                r = qmul(pose["pelvis_rot"], r)
        if n in pose.get("rot", {}):
            r = qmul(pose["rot"][n], r)
        aim = pose.get("aim", {}).get(n)
        side = n[-1] if n.endswith(("_l", "_r")) else None
        if n.startswith("thigh_") and side and side in pose.get("leg", {}):
            target, pole = pose["leg"][side]
            knee = two_bone_knee(x, target, pole)
            aim = ("calf_" + side, sub(knee, x))
        if n.startswith("calf_") and side and side in pose.get("leg", {}):
            aim = ("foot_" + side, sub(pose["leg"][side][0], x))
        if aim:
            child, want = aim
            if callable(want):
                want = want(pos, rot, x, r)
            cur = qrot(r, LOCAL[child][0])
            r = qmul(qbetween(cur, want), r)
        r = qnorm(r)
        pos[n], rot[n] = x, r
        local_r = qmul(qinv(rot[p]), r)
        local_p = qrot(qinv(rot[p]), sub(x, pos[p]))
        if moved or max(abs(a - b) for a, b in zip(local_r, lr)) > 1e-5 or max(abs(a - b) for a, b in zip(local_p, lp)) > 1e-3:
            out[n] = (local_p, local_r)
    return out, pos


def lean(deg):
    """Rotation that tips the torso forward by deg (sign checked against the head below)."""
    return qaxis(LEFT, math.radians(deg) * LEAN_SIGN)


# Which way does a positive rotation about +X tip the torso? Measure it once on the real skeleton.
LEAN_SIGN = 1.0
_, _p = solve(dict(rot={"spine_01": qaxis(LEFT, math.radians(20))}))
if _p["head"][1] < REF_POS["head"][1]:
    LEAN_SIGN = -1.0
log("lean sign %+.0f" % LEAN_SIGN)


def keep_dir(bone, child):
    """Aim that keeps a bone's reference world direction (feet flat, hands neutral)."""
    d = sub(REF_POS[child], REF_POS[bone])
    return (child, d)


def foot_flat(side):
    return keep_dir("foot_" + side, "ball_" + side)


def hand_follow(side):
    return ("middle_01_" + side, lambda pos, rot, x, r: sub(x, pos["lowerarm_" + side]))


def ankle(side):
    return REF_POS["foot_" + side]


# --------------------------------------------------------------------------- the four animations
def crouch_idle(t):
    br = math.sin(2 * math.pi * t)
    pose = dict(pelvis_offset=(0.0, -8.0, -40.0 + 0.6 * br),
                rot={"spine_01": lean(11), "spine_03": lean(8 + 0.8 * br), "spine_05": lean(6), "neck_01": lean(-15), "head": lean(-6)},
                leg={}, aim={})
    for s, sx in (("l", 1), ("r", -1)):
        a = ankle(s)
        pose["leg"][s] = ((a[0] + sx * 3.0, a[1] + 6.0, a[2]), norm((sx * 0.35, 1.0, 0.0)))
        pose["aim"]["foot_" + s] = foot_flat(s)
        pose["aim"]["upperarm_" + s] = ("lowerarm_" + s, norm((sx * 0.30, 0.55, -0.78)))
        pose["aim"]["lowerarm_" + s] = ("hand_" + s, norm((-sx * 0.10, 0.88, -0.30)))
        pose["aim"]["hand_" + s] = hand_follow(s)
    return pose


def crouch_walk(t):
    pose = dict(rot={}, leg={}, aim={})
    stride = 30.0
    bob = 0.0
    for s, sx, off in (("l", 1, 0.0), ("r", -1, 0.5)):
        u = (t + off) % 1.0
        a = ankle(s)
        if u < 0.5:                              # stance: the foot slides back under the body
            y = stride - (u / 0.5) * 2 * stride
            z = a[2]
        else:                                    # swing: lift and carry it forward
            w = (u - 0.5) / 0.5
            y = -stride + w * 2 * stride
            z = a[2] + 11.0 * math.sin(math.pi * w)
            bob += 1.2 * math.sin(math.pi * w)
        pose["leg"][s] = ((a[0] + sx * 3.0, a[1] + 8.0 + y, z), norm((sx * 0.3, 1.0, 0.0)))
        pose["aim"]["foot_" + s] = foot_flat(s)
        swing = math.sin(2 * math.pi * (t + off))       # arms counter the legs
        pose["aim"]["upperarm_" + s] = ("lowerarm_" + s, norm((sx * 0.28, 0.35 - 0.35 * swing, -0.85)))
        pose["aim"]["lowerarm_" + s] = ("hand_" + s, norm((-sx * 0.08, 0.85 - 0.2 * swing, -0.35)))
        pose["aim"]["hand_" + s] = hand_follow(s)
    sway = 1.8 * math.sin(2 * math.pi * t)
    pose["pelvis_offset"] = (sway, -6.0, -38.0 + bob)
    pose["rot"] = {"spine_01": lean(12), "spine_03": lean(9), "spine_05": lean(6), "neck_01": lean(-16), "head": lean(-6),
                   "pelvis": qaxis(UP, math.radians(5.0 * math.sin(2 * math.pi * t)))}
    return pose


def swim_tread(t):
    ph = 2 * math.pi * t
    pose = dict(pelvis_offset=(0.0, 0.0, -2.0 + 2.0 * math.sin(2 * ph)), rot={"spine_03": lean(4), "neck_01": lean(-4)}, leg={}, aim={})
    for s, sx, off in (("l", 1, 0.0), ("r", -1, math.pi)):
        hip = REF_POS["thigh_" + s]
        c = (hip[0] + sx * 8.0, hip[1] + 12.0, hip[2] - 58.0)          # eggbeater: ankles circle under the hips
        a = (c[0] + 12.0 * math.cos(ph + off) * sx, c[1] + 12.0 * math.sin(ph + off), c[2] + 4.0 * math.sin(ph + off))
        pose["leg"][s] = (a, norm((sx * 0.6, 1.0, 0.0)))
        pose["aim"]["foot_" + s] = ("ball_" + s, norm((sx * 0.2, 0.55, -0.8)))
        sc = math.sin(ph + (0 if s == "l" else 0.4))                     # hands scull in and out at chest height
        pose["aim"]["upperarm_" + s] = ("lowerarm_" + s, norm((sx * 0.85, 0.40, -0.30)))
        pose["aim"]["lowerarm_" + s] = ("hand_" + s, norm((sx * (0.25 + 0.45 * sc), 0.95, -0.12)))
        pose["aim"]["hand_" + s] = ("middle_01_" + s, norm((sx * (0.1 + 0.6 * sc), 0.9, -0.25)))
    return pose


def swim_forward(t):
    """Front crawl: body horizontal and face down, alternating arm strokes, flutter kick, a little roll."""
    ph = 2 * math.pi * t
    body_dir = norm((0.0, 1.0, 0.10))
    B = qbetween(UP, body_dir)
    roll = qaxis(body_dir, math.radians(12.0 * math.sin(ph)))
    B = qmul(roll, B)
    pelvis_ref = REF_POS["pelvis"]
    offset = (0.0, -20.0, 45.0)      # back and head at the surface (the water is opaque)
    pose = dict(pelvis_offset=offset, pelvis_rot=B, rot={"neck_01": lean(-10)}, leg={}, aim={})

    def body(v):           # a direction in the standing frame -> component space
        return qrot(B, v)

    for s, sx, off in (("l", 1, 0.0), ("r", -1, math.pi)):
        hip_ref = REF_POS["thigh_" + s]
        kick = math.sin(2 * ph + off)
        a_stand = (hip_ref[0] + sx * 1.0, hip_ref[1] + 10.0 * kick, hip_ref[2] - 84.0)
        a = add(add(pelvis_ref, offset), body(sub(a_stand, pelvis_ref)))
        pose["leg"][s] = (a, body(norm((0.0, 1.0, 0.0))))
        pose["aim"]["foot_" + s] = ("ball_" + s, body(norm((sx * 0.1, -0.15, -1.0))))   # toes pointed
        th = (ph + off) % (2 * math.pi)
        if th < math.pi:                       # pull: from overhead, under the body, to the hip
            up = (sx * 0.12, math.sin(th), math.cos(th))
            low = add(up, (0.0, 0.25, 0.0))
        else:                                  # recovery over the back with the elbow high
            up = (sx * 0.45, -0.55 * abs(math.sin(th)), math.cos(th))
            low = add(mul(up, 0.35), (sx * 0.1, 0.1, 0.65))
        pose["aim"]["upperarm_" + s] = ("lowerarm_" + s, body(norm(up)))
        pose["aim"]["lowerarm_" + s] = ("hand_" + s, body(norm(low)))
        pose["aim"]["hand_" + s] = hand_follow(s)
    return pose


CLIPS = [("A_Heist_CrouchIdle", crouch_idle, 60), ("A_Heist_CrouchWalk", crouch_walk, 36),
         ("A_Heist_SwimTread", swim_tread, 60), ("A_Heist_SwimForward", swim_forward, 48)]


# --------------------------------------------------------------------------- write the assets
eal = unreal.EditorAssetLibrary
tools = unreal.AssetToolsHelpers.get_asset_tools()


def get_controller(seq):
    for getter in (lambda: seq.get_editor_property("controller"), lambda: seq.controller, lambda: unreal.AnimationLibrary.get_animation_data_controller(seq)):
        try:
            c = getter()
            if c:
                return c
        except Exception:  # noqa: BLE001
            continue
    raise RuntimeError("no animation data controller")


for name, fn, frames in CLIPS:
    path = "%s/%s" % (DEST, name)
    if eal.does_asset_exist(path):
        eal.delete_asset(path)
    factory = unreal.AnimSequenceFactory()
    factory.set_editor_property("target_skeleton", skel)
    seq = tools.create_asset(name, DEST, unreal.AnimSequence, factory)
    ctrl = get_controller(seq)
    ctrl.open_bracket(unreal.Text("Heist procedural animation"), False)
    try:
        ctrl.initialize_model()
    except Exception:  # noqa: BLE001
        pass
    ctrl.set_frame_rate(unreal.FrameRate(FPS, 1), False)
    ctrl.set_number_of_frames(unreal.FrameNumber(frames), False)
    # Pose every frame; the last key repeats the first so the loop is seamless.
    per_frame = [solve(fn((k % frames) / frames))[0] for k in range(frames + 1)]
    bones = sorted({b for f in per_frame for b in f}, key=NAMES.index)
    for b in bones:
        lp, lr = LOCAL[b]
        positions, rotations, scales = [], [], []
        for f in per_frame:
            p, r = f.get(b, (lp, lr))
            positions.append(unreal.Vector(*p))
            rotations.append(unreal.Quat(*r))
            scales.append(unreal.Vector(1.0, 1.0, 1.0))
        try:
            ctrl.add_bone_curve(b, False)
        except Exception:  # noqa: BLE001
            try:
                ctrl.add_bone_track(b, False)
            except Exception:  # noqa: BLE001
                pass
        ctrl.set_bone_track_keys(b, positions, rotations, scales, False)
    ctrl.close_bracket(False)
    seq.set_editor_property("enable_root_motion", False)
    eal.save_loaded_asset(seq)
    log("%s: %d frames, %d bone tracks" % (name, frames, len(bones)))
log("ANIMS_DONE")
