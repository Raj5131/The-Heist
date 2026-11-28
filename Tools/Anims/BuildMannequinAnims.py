"""Author the crouch and swim animations for the UE5 mannequin, directly as AnimSequence assets.

UnrealEditor-Cmd Heist.uproject -run=pythonscript -script="$PWD/Tools/Anims/BuildMannequinAnims.py" -EnablePlugins=PythonScriptPlugin -unattended

The free mannequin pack has no crouch or swim animations. These are posed procedurally on the
real skeleton (reference pose read from the asset): legs by two-bone IK toward planted or cycling
ankle targets, spine / neck / arms / feet aimed at target directions, every frame keyed at 30 fps.
Writes /Game/Characters/Mannequins/Anims/Heist/A_Heist_* (crouch, swim, car seats, getting in and out, door reach).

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
UPPER, LOWER = seg_len("upperarm_l", "lowerarm_l"), seg_len("lowerarm_l", "hand_l")


def two_bone_knee(hip, target, pole, a_len=None, b_len=None):
    """Middle joint for a two-bone chain (leg by default) reaching from root toward target, bending toward pole."""
    A = THIGH if a_len is None else a_len
    B = SHIN if b_len is None else b_len
    d_vec = sub(target, hip)
    d = max(abs(A - B) + 0.5, min(length(d_vec), A + B - 0.5))
    u = norm(d_vec)
    v = sub(pole, mul(u, dot(pole, u)))
    v = norm(v)
    cos_a = (A * A + d * d - B * B) / (2 * A * d)
    sin_a = math.sqrt(max(0.0, 1 - cos_a * cos_a))
    return add(hip, add(mul(u, A * cos_a), mul(v, A * sin_a)))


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
        if n.startswith("upperarm_") and side and side in pose.get("arm", {}):
            target, pole = pose["arm"][side]
            elbow = two_bone_knee(x, target, pole, UPPER, LOWER)
            aim = ("lowerarm_" + side, sub(elbow, x))
        if n.startswith("lowerarm_") and side and side in pose.get("arm", {}):
            aim = ("hand_" + side, sub(pose["arm"][side][0], x))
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
    # The animation blueprint's leg / hand IK reaches for the ik_* bones: key them onto the real feet
    # and hands, or the IK drags the limbs back to where they are in the standing reference pose
    # (that is what kept the swimmer's legs hanging straight down).
    for ik, real in (("ik_foot_l", "foot_l"), ("ik_foot_r", "foot_r"), ("ik_hand_l", "hand_l"), ("ik_hand_r", "hand_r")):
        par = PARENT.get(ik)
        if par is None or ik not in pos or real not in pos:
            continue
        # keep the reference offset between the ik bone and the real one, expressed in the real bone's frame
        rp, rr = WORLD[real]
        ip, ir = WORLD[ik]
        off_p = qrot(qinv(rr), sub(ip, rp))
        off_r = qmul(qinv(rr), ir)
        want_p = add(pos[real], qrot(rot[real], off_p))
        want_r = qmul(rot[real], off_r)
        local_p = qrot(qinv(rot[par]), sub(want_p, pos[par]))
        local_r = qnorm(qmul(qinv(rot[par]), want_r))
        lp, lr = LOCAL[ik]
        if max(abs(a - b) for a, b in zip(local_r, lr)) > 1e-5 or max(abs(a - b) for a, b in zip(local_p, lp)) > 1e-3:
            out[ik] = (local_p, local_r)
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


def ss(a, b, t):
    u = max(0.0, min(1.0, (t - a) / (b - a)))
    return u * u * (3 - 2 * u)


def spline(keys, t, cyclic=False):
    """Catmull-Rom through [(time, vec)], times 0..1; cyclic keys wrap (the last key must not repeat the first)."""
    n = len(keys)
    if cyclic:
        t = t % 1.0
        i = max(k for k in range(n) if keys[k][0] <= t)
        t0, p1 = keys[i]
        t1, p2 = keys[(i + 1) % n]
        if i + 1 >= n:
            t1 += 1.0
        p0 = keys[(i - 1) % n][1]
        p3 = keys[(i + 2) % n][1]
    else:
        t = max(keys[0][0], min(keys[-1][0], t))
        i = max(k for k in range(n - 1) if keys[k][0] <= t) if t < keys[-1][0] else n - 2
        t0, p1 = keys[i]
        t1, p2 = keys[i + 1]
        p0 = keys[max(i - 1, 0)][1]
        p3 = keys[min(i + 2, n - 1)][1]
    u = (t - t0) / max(t1 - t0, 1e-6)
    u2, u3 = u * u, u * u * u
    return tuple(0.5 * ((2 * b) + (-a + c) * u + (2 * a - 5 * b + 4 * c - d) * u2 + (-a + 3 * b - 3 * c + d) * u3)
                 for a, b, c, d in zip(p0, p1, p2, p3))


def swim_tread(t):
    """Treading water: upright with a slight forward lean, eggbeater kick (the lower legs circle
    alternately, knees wide and forward), hands sculling flat figure-eights at chest depth."""
    ph = 2 * math.pi * t
    pose = dict(pelvis_offset=(0.0, -4.0, -2.0 + 1.6 * math.sin(2 * ph)),
                rot={"spine_01": lean(8.0), "spine_03": lean(3.0 + 1.0 * math.sin(2 * ph)), "neck_01": lean(-9.0), "head": lean(-3.0)},
                leg={}, aim={}, arm={})
    pel = add(REF_POS["pelvis"], pose["pelvis_offset"])
    for s_, sx, off in (("l", 1, 0.0), ("r", -1, math.pi)):
        hip = add(REF_POS["thigh_" + s_], pose["pelvis_offset"])
        # thighs forward and out (like sitting on a low stool), the ankle circling under the knee
        c = (hip[0] + sx * 24.0, hip[1] + 26.0, hip[2] - 52.0)
        a = (c[0] + sx * 13.0 * math.cos(ph + off), c[1] + 13.0 * math.sin(ph + off), c[2] + 5.0 * math.sin(ph + off + 1.0))
        pose["leg"][s_] = (a, norm((sx * 0.75, 1.0, 0.1)))
        pose["aim"]["foot_" + s_] = ("ball_" + s_, norm((sx * (0.55 + 0.3 * math.cos(ph + off)), 0.6, -0.35)))
        # sculling: the hands sweep out and in, palms tilting, just in front of the chest
        sh = REF_POS["upperarm_" + s_]
        sc = math.sin(ph * 1.0 + (0.0 if s_ == "l" else 0.0))
        hand = (sh[0] + sx * (16.0 + 15.0 * sc), sh[1] + 30.0 + 4.0 * math.cos(2 * ph), sh[2] - 34.0 + 2.5 * math.sin(2 * ph))
        pose["arm"][s_] = (hand, norm((sx * 1.0, -0.35, -0.55)))
        pose["aim"]["hand_" + s_] = ("middle_01_" + s_, norm((sx * (0.25 + 0.45 * sc), 0.95, -0.12 * math.cos(ph))))
    return pose


SWIM_DIR = norm((0.0, 1.0, 0.07))          # head first, hips a touch lower than the shoulders
_B0 = qbetween(UP, SWIM_DIR)
# Which roll about the swimming axis drops the left shoulder? (measured on the skeleton)
_sh = sub(REF_POS["upperarm_l"], REF_POS["pelvis"])
ROLL_LEFT_DOWN = 1.0 if qrot(qmul(qaxis(SWIM_DIR, 0.5), _B0), _sh)[2] < qrot(_B0, _sh)[2] else -1.0
# Hand path of one arm through a front-crawl stroke, relative to its shoulder, in the standing frame
# (x the swimmer's left for the left arm, y their front = down in the water, z toward the head).
CRAWL = [(0.00, (4.0, 10.0, 50.0)),       # entry: reaching ahead, fingertips in first
         (0.14, (6.0, 26.0, 43.0)),       # catch: wrist flexes, elbow stays high
         (0.30, (-3.0, 41.0, 14.0)),      # pull under the chest (towards the midline)
         (0.44, (5.0, 31.0, -22.0)),      # push past the hip
         (0.54, (11.0, 12.0, -44.0)),     # exit at the thigh
         (0.62, (15.0, -4.0, -40.0)),     # release, the elbow lifts out first
         (0.76, (24.0, -7.0, -8.0)),      # recovery: high elbow, the hand relaxed and low beside the body
         (0.89, (16.0, -5.0, 30.0))]     # the hand passes the head and spears forward


def swim_forward(t):
    """Front crawl: body flat and face down, rolling ~30 degrees toward each pulling arm, high-elbow
    recovery, a breath to the right every cycle (head turns with the roll), six-beat flutter kick."""
    ph = 2 * math.pi * t
    roll = 30.0 * math.cos(2 * math.pi * (t - 0.35))                      # + : left shoulder down
    R = qaxis(SWIM_DIR, math.radians(roll) * ROLL_LEFT_DOWN)
    B = qmul(R, _B0)
    offset = (0.0, -20.0, 52.0)      # the back just breaks the surface (the water is opaque)
    pel = add(REF_POS["pelvis"], offset)
    breath = ss(0.10, 0.26, t) * (1.0 - ss(0.40, 0.56, t))
    turn = qaxis(SWIM_DIR, math.radians(48.0) * ROLL_LEFT_DOWN * breath)
    pose = dict(pelvis_offset=offset, pelvis_rot=B,
                rot={"neck_01": qmul(turn, lean(-14.0 + 6.0 * breath)), "head": lean(-6.0),
                     "spine_01": lean(3.0 * math.sin(6 * ph))},          # the hips pulse with the kick
                leg={}, aim={}, arm={})

    def body(v):
        return qrot(B, v)
    for s_, sx, off in (("l", 1, 0.0), ("r", -1, 0.5)):
        u = (t + off) % 1.0
        sh = add(pel, body(sub(REF_POS["upperarm_" + s_], REF_POS["pelvis"])))
        rel = spline(CRAWL, u, cyclic=True)
        rel = (rel[0] * sx, rel[1], rel[2])
        pull = 0.12 <= u <= 0.56
        pole = (sx * 0.8, -1.0, 0.25 if pull else -0.1)                   # the elbow stays toward the surface
        pose["arm"][s_] = (add(sh, body(rel)), body(norm(pole)))
        pose["aim"]["hand_" + s_] = hand_follow(s_)
        # flutter kick from the hip, three beats per arm cycle per leg: the thigh swings ~15 degrees, the
        # knee bends and lags behind it (the shin trails on the up-beat), then snaps straight on the
        # down-beat with the toes pointed, so the legs whip rather than hang straight from the hips.
        hip = add(pel, body(sub(REF_POS["thigh_" + s_], REF_POS["pelvis"])))
        a = 3 * ph + (0.0 if s_ == "l" else math.pi)
        th = math.radians(15.0 * math.sin(a))                              # + : thigh toward the bottom
        knee_bend = math.radians(14.0 + 26.0 * max(0.0, math.sin(a - 1.9)) ** 1.5)
        d1 = (0.0, math.sin(th), -math.cos(th))
        d2 = (0.0, math.sin(th - knee_bend), -math.cos(th - knee_bend))   # the heel lifts toward the surface
        knee = add(hip, body(mul(d1, THIGH)))
        ank = add(knee, body(add(mul(d2, SHIN), (sx * 2.5, 0.0, 0.0))))
        pose["leg"][s_] = (ank, body((0.0, 1.0, 0.0)))
        pose["aim"]["foot_" + s_] = ("ball_" + s_, body(norm((sx * 0.08, 0.10 + 0.25 * math.sin(a - 0.6), -1.0))))   # toes pointed, ankles loose
    return pose


# --------------------------------------------------------------------------- cars
# Seated: the hip point drops ~50 cm and moves back, the torso reclines, heels on the floor ahead,
# hands at ten and two on the wheel. The low variant (sports cars) reclines more with straighter legs.
SIT = dict(drive=dict(drop=-50.0, back=-6.0, recline=16.0, heel_fwd=58.0, heel_down=-28.0, hand_fwd=44.0, hand_up=30.0),
           low=dict(drop=-56.0, back=-8.0, recline=28.0, heel_fwd=70.0, heel_down=-18.0, hand_fwd=46.0, hand_up=24.0))


def sit_pose(kind, breath=0.0, body=(0.0, 0.0, 0.0), yaw=0.0, rise=0.0, hands=None, lean_fwd=0.0, feet=None):
    """A seated pose in a body frame placed at `body` and turned by `yaw` (deg; on this skeleton a positive yaw turns to the right).
    rise 0..1 blends the hip from seated toward standing; hands/feet override the targets (component space)."""
    k = SIT[kind]
    Y = qaxis(UP, math.radians(yaw))
    pel_ref = REF_POS["pelvis"]
    local_off = (0.0, k["back"] * (1 - rise), k["drop"] * (1 - rise) + breath)
    pelvis_pos = add(body, qrot(Y, add(pel_ref, local_off)))
    tilt = lean(-k["recline"] * (1 - rise) + lean_fwd)
    pose = dict(pelvis_offset=sub(pelvis_pos, pel_ref), pelvis_rot=Y,
                rot={"spine_01": tilt, "spine_03": lean(-2.0 * (1 - rise)), "neck_01": lean(6.0 * (1 - rise)), "head": lean(2.0)},
                leg={}, aim={}, arm={})

    def C(v):              # body frame -> component space
        return add(body, qrot(Y, v))
    for s_, sx in (("l", 1), ("r", -1)):
        if feet and s_ in feet:
            heel = feet[s_]
        else:
            heel = C((sx * 15.0, pel_ref[1] + k["back"] + k["heel_fwd"], pel_ref[2] + k["drop"] + k["heel_down"]))
        pose["leg"][s_] = (heel, qrot(Y, norm((sx * 0.15, 0.6, 1.0))))
        pose["aim"]["foot_" + s_] = ("ball_" + s_, qrot(Y, norm((sx * 0.05, 0.9, -0.25))))
        if hands and s_ in hands:
            target = hands[s_]
        else:
            target = C((sx * 19.0, pel_ref[1] + k["back"] + k["hand_fwd"], pel_ref[2] + k["drop"] + k["hand_up"]))
        pose["arm"][s_] = (target, qrot(Y, norm((sx * 1.0, -0.3, -0.6))))
        pose["aim"]["hand_" + s_] = hand_follow(s_)
    return pose


def sit_drive(t):
    return sit_pose("drive", 0.5 * math.sin(2 * math.pi * t))


def sit_low(t):
    return sit_pose("low", 0.5 * math.sin(2 * math.pi * t))


def smoothstep(a, b, t):
    u = max(0.0, min(1.0, (t - a) / (b - a)))
    return u * u * (3 - 2 * u)


def lerpv(a, b, t):
    return tuple(x + (y - x) * t for x, y in zip(a, b))


# Where the get-out clip puts the feet (component space, from the seated mesh origin): out to the
# left, and down to the road (the seat's floor is above the road). HeistVehicles::ExitClipEnd.
EXIT_END = dict(drive=(104.0, 2.0, -51.0), low=(111.0, 2.0, -40.0))


def lean_about(deg, Y):
    return qaxis(qrot(Y, LEFT), math.radians(deg) * LEAN_SIGN)


# Getting in, the way people actually do it: standing in the gap between the open door and the car,
# facing along the car, the left hand takes the door frame and the inner (right) leg swings in over the
# sill with the right arm reaching for the wheel; the hips follow onto the seat edge with the head ducked
# under the roof, the body turns square to the wheel, and last the outer (left) leg is lifted in.
# The hips stay about seat height throughout (a car seat is at standing hip height): no crouching.
# Getting out is the same movement backwards (outer leg out first, body out, inner leg last).
ENTER_TURN = -10.0          # facing at the door (EXIT_TURN for the get-out clip); HeistVehicles::ExitClipTurn
REACH_REPORT = {}


def car_enter_pose(kind, t):
    k = SIT[kind]
    end = EXIT_END[kind]
    pel = REF_POS["pelvis"]
    seat_pel = (0.0, pel[1] + k["back"], pel[2] + k["drop"])
    Y0 = qaxis(UP, math.radians(ENTER_TURN))
    stand_pel = add(end, qrot(Y0, (0.0, pel[1] - 2.0, pel[2])))
    ground = end[2] + REF_POS["foot_l"][2]               # ankle height above the road
    heel_z = pel[2] + k["drop"] + k["heel_down"]
    heel_y = pel[1] + k["back"] + k["heel_fwd"]
    sill_z = heel_z + 20.0
    # facing: along the car, a little toward the cabin while ducking in, then square to the wheel
    yaw = spline([(0.0, (ENTER_TURN,)), (0.20, (ENTER_TURN,)), (0.48, (14.0,)), (0.66, (10.0,)), (0.86, (0.0,)), (1.0, (0.0,))], t)[0]
    Y = qaxis(UP, math.radians(yaw))
    # hips: weight onto the left leg, toward the opening, over the seat edge, onto the seat
    hips = spline([(0.00, stand_pel), (0.12, add(stand_pel, (3.0, 0.0, -1.0))),
                   (0.36, (stand_pel[0] - 26.0, stand_pel[1] + 2.0, stand_pel[2] - 3.0)),
                   (0.56, (40.0, seat_pel[1] + 4.0, seat_pel[2] + 3.0)),
                   (0.74, (10.0, seat_pel[1] + 1.0, seat_pel[2] + 1.0)), (1.00, seat_pel)], t)
    # torso: upright -> ducked forward under the roof line -> back into the seat
    torso = spline([(0.0, (0.0,)), (0.18, (5.0,)), (0.42, (24.0,)), (0.60, (22.0,)), (0.80, (6.0,)), (1.0, (-k["recline"],))], t)[0]
    duck = math.sin(math.pi * ss(0.25, 0.80, t))
    pose = dict(pelvis_offset=sub(hips, pel), pelvis_rot=Y,
                rot={"spine_01": lean_about(torso * 0.55, Y), "spine_03": lean_about(torso * 0.45, Y),
                     "neck_01": lean_about(14.0 * duck + 4.0 * (1 - ss(0.0, 0.3, t)) * 0.0, Y),
                     "head": lean_about(4.0 * duck + 2.0 * ss(0.8, 1.0, t), Y)},
                leg={}, aim={}, arm={})

    def stance(side):
        f = REF_POS["foot_" + side]
        return add((end[0], end[1], 0.0), qrot(Y0, (f[0], f[1], ground)))
    rs, ls = stance("r"), stance("l")
    # right (inner) leg: knee up, swung over the sill into the footwell, then to the pedals
    feet = {
        "r": spline([(0.00, rs), (0.10, rs), (0.20, (rs[0] - 6.0, rs[1] + 12.0, ground + 24.0)),
                     (0.30, (66.0, heel_y - 8.0, sill_z + 8.0)), (0.42, (26.0, heel_y - 6.0, heel_z + 2.0)),
                     (0.50, (22.0, heel_y - 6.0, heel_z)), (0.80, (14.0, heel_y - 4.0, heel_z)), (1.00, (-15.0, heel_y, heel_z))], t),
        # left (outer) leg: stays planted while the body goes in, a small step toward the car, then lifted in last
        "l": spline([(0.00, ls), (0.28, ls), (0.38, (ls[0] - 26.0, ls[1] + 4.0, ground)), (0.46, (ls[0] - 26.0, ls[1] + 4.0, ground)),
                     (0.56, (ls[0] - 34.0, heel_y - 16.0, ground + 34.0)), (0.68, (58.0, heel_y - 8.0, sill_z + 10.0)),
                     (0.84, (20.0, heel_y - 2.0, heel_z + 4.0)), (1.00, (15.0, heel_y, heel_z))], t),
    }
    lift = {"r": math.sin(math.pi * ss(0.10, 0.50, t)), "l": math.sin(math.pi * ss(0.46, 0.92, t))}
    for s_, sx in (("l", 1), ("r", -1)):
        pose["leg"][s_] = (feet[s_], qrot(Y, norm((sx * 0.25, 1.0, 0.3 + 1.2 * lift[s_]))))     # knee up and forward when lifting
        pose["aim"]["foot_" + s_] = ("ball_" + s_, qrot(Y, norm((sx * 0.05, 0.95, -0.25 - 0.5 * lift[s_]))))
        hip = add(hips, qrot(Y, sub(REF_POS["thigh_" + s_], pel)))
        r = length(sub(feet[s_], hip)) / (THIGH + SHIN)
        REACH_REPORT[(kind, s_)] = max(REACH_REPORT.get((kind, s_), (0.0, 0.0)), (r, t))
    # hands: left to the door frame and holds it while ducking in, then to the wheel;
    # right swings in with the right leg (to the wheel rim) and stays there
    wheel_l = (19.0, pel[1] + k["back"] + k["hand_fwd"], pel[2] + k["drop"] + k["hand_up"])
    wheel_r = (-19.0, pel[1] + k["back"] + k["hand_fwd"], pel[2] + k["drop"] + k["hand_up"])
    frame = (74.0, pel[1] + 30.0, seat_pel[2] + 56.0)
    hang_l = add(stand_pel, qrot(Y0, (22.0, 4.0, -14.0)))
    hang_r = add(stand_pel, qrot(Y0, (-22.0, 4.0, -14.0)))
    hl = lerpv(lerpv(hang_l, frame, ss(0.02, 0.20, t)), wheel_l, ss(0.70, 0.92, t))
    hr = lerpv(hang_r, wheel_r, ss(0.14, 0.44, t))
    pose["arm"]["l"] = (hl, qrot(Y, norm((1.0, -0.5, -0.45))))
    pose["arm"]["r"] = (hr, qrot(Y, norm((-1.0, -0.4, -0.5))))
    pose["aim"]["hand_l"] = hand_follow("l")
    pose["aim"]["hand_r"] = hand_follow("r")
    return pose


def car_exit(t):
    return car_enter_pose("drive", 1.0 - t)


def car_exit_low(t):
    return car_enter_pose("low", 1.0 - t)


def car_enter(t):
    return car_enter_pose("drive", t)


def car_enter_low(t):
    return car_enter_pose("low", t)


def reach_door(t):
    """Standing: the left hand reaches for a door handle at hip height and pulls it open (0.6 s)."""
    pel = REF_POS["pelvis"]
    out = math.sin(math.pi * min(1.0, t / 0.55))
    pull = smoothstep(0.35, 0.9, t)
    target = (12.0 - 25.0 * pull, pel[1] + 42.0 * out + 10.0, pel[2] - 2.0)
    pose = dict(rot={"spine_01": lean(6.0 * out), "spine_03": lean(4.0 * out)}, arm={}, aim={})
    pose["arm"]["l"] = (target, norm((1.0, -0.3, -0.5)))
    pose["aim"]["hand_l"] = hand_follow("l")
    pose["arm"]["r"] = ((-24.0, pel[1] + 6.0, pel[2] - 12.0), norm((-1.0, -0.4, -0.3)))     # relaxed at the side
    pose["aim"]["hand_r"] = hand_follow("r")
    return pose


CLIPS = [("A_Heist_CrouchIdle", crouch_idle, 60), ("A_Heist_CrouchWalk", crouch_walk, 36),
         ("A_Heist_SwimTread", swim_tread, 54), ("A_Heist_SwimForward", swim_forward, 48),
         ("A_Heist_SitDrive", sit_drive, 90), ("A_Heist_SitLow", sit_low, 90),
         ("A_Heist_CarExit", car_exit, 66), ("A_Heist_CarEnter", car_enter, 66),
         ("A_Heist_CarExitLow", car_exit_low, 66), ("A_Heist_CarEnterLow", car_enter_low, 66), ("A_Heist_ReachDoor", reach_door, 20)]
ONE_SHOT = {"A_Heist_CarExit", "A_Heist_CarEnter", "A_Heist_CarExitLow", "A_Heist_CarEnterLow", "A_Heist_ReachDoor"}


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
    if name in ONE_SHOT:   # one-shot clips run 0..1 inclusive
        per_frame = [solve(fn(k / frames))[0] for k in range(frames + 1)]
    else:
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
# Where the pelvis ends up when seated (component space): the game puts it on the seat's hip point.
for kind in ("drive", "low"):
    _o, _pp = solve(car_exit(1.0) if kind == "drive" else car_exit_low(1.0))
    log("EXIT %s end pelvis %.1f %.1f %.1f feet l %s r %s" % (kind, _pp["pelvis"][0], _pp["pelvis"][1], _pp["pelvis"][2],
        tuple(round(c, 1) for c in _pp["foot_l"]), tuple(round(c, 1) for c in _pp["foot_r"])))
    _o, _pp = solve(sit_pose(kind))
    log("SIT %s pelvis %.1f %.1f %.1f" % (kind, _pp["pelvis"][0], _pp["pelvis"][1], _pp["pelvis"][2]))
for _k, (_r, _t) in sorted(REACH_REPORT.items()):
    log("REACH %s leg %s: max hip-ankle %.2f of leg length at t=%.2f (get-in)" % (_k[0], _k[1], _r, _t))
log("ANIMS_DONE")
# Sanity check of the swim poses (component space: +Y forward, +Z up).
for _t in (0.0, 0.25, 0.5, 0.75):
    _o, _pp = solve(swim_forward(_t))
    log("SWIM t=%.2f " % _t + " ".join("%s(%.0f,%.0f,%.0f)" % ((b,) + tuple(_pp[b])) for b in ("pelvis", "head", "foot_l", "foot_r", "hand_l", "hand_r", "calf_l")))
