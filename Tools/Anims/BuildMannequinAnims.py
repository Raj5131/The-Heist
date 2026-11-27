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
                rot={"neck_01": qmul(turn, lean(-14.0 + 6.0 * breath)), "head": lean(-6.0)}, leg={}, aim={}, arm={})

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
        # flutter kick from the hip: three beats per arm cycle, knee bending a little on the down-beat
        hip = add(pel, body(sub(REF_POS["thigh_" + s_], REF_POS["pelvis"])))
        k = math.sin(3 * ph + (0.0 if s_ == "l" else math.pi))
        reach = (THIGH + SHIN) * (0.985 - 0.05 * max(0.0, k))
        ank = add(hip, body((sx * 3.0, 15.0 * k + 4.0, -reach)))
        pose["leg"][s_] = (ank, body((0.0, 1.0, 0.0)))
        pose["aim"]["foot_" + s_] = ("ball_" + s_, body(norm((sx * 0.08, 0.30 + 0.15 * k, -1.0))))   # toes pointed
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


# Getting out through the driver's door (on the left). The mesh origin stays where it is when seated;
# the clip carries the whole movement: hands to the door frame and seat, the hips swivel toward the
# door as the left leg goes out over the sill and down to the ground, the right leg follows, the body
# slides off the seat with the head ducked under the roof line, lands on both feet and straightens up,
# turned to face away from the car. EXIT_END is where the feet end up (component space, from the
# seated origin): out to the left, and down to the road (the seat's floor is above the road).
EXIT_END = dict(drive=(104.0, 2.0, -51.0), low=(111.0, 2.0, -40.0))
EXIT_TURN = -82.0


def lean_about(deg, Y):
    return qaxis(qrot(Y, LEFT), math.radians(deg) * LEAN_SIGN)


def car_exit_pose(kind, t):
    k = SIT[kind]
    end = EXIT_END[kind]
    pel = REF_POS["pelvis"]
    seat_pel = (0.0, pel[1] + k["back"], pel[2] + k["drop"])
    yaw = -74.0 * ss(0.06, 0.46, t) + (EXIT_TURN + 74.0) * ss(0.78, 1.0, t)
    Y = qaxis(UP, math.radians(yaw))
    Yend = qaxis(UP, math.radians(EXIT_TURN))
    stand_pel = add(end, qrot(Yend, (0.0, pel[1] - 2.0, pel[2])))
    # the hips: swivel on the seat, slide to its edge, out over the feet (knees soak up the drop), stand
    hips = spline([(0.00, seat_pel), (0.10, seat_pel), (0.46, (18.0, seat_pel[1] + 4.0, seat_pel[2] + 1.5)),
                   (0.66, (52.0, 3.0, stand_pel[2] - 9.0)), (0.82, (end[0] - 8.0, 2.0, stand_pel[2] - 6.0)), (1.00, stand_pel)], t)
    # torso: seat recline -> upright -> ducked forward under the roof -> upright
    torso = spline([(0.0, (-k["recline"],)), (0.12, (-k["recline"],)), (0.45, (6.0,)), (0.62, (24.0,)), (0.76, (20.0,)), (0.92, (4.0,)), (1.0, (0.0,))], t)[0]
    pose = dict(pelvis_offset=sub(hips, pel), pelvis_rot=Y,
                rot={"spine_01": lean_about(torso * 0.55, Y), "spine_03": lean_about(torso * 0.45, Y),
                     "neck_01": lean_about(8.0 * math.sin(math.pi * ss(0.45, 0.88, t)) - 2.0 * (1 - ss(0.0, 0.3, t)), Y),
                     "head": lean_about(2.0, Y)},
                leg={}, aim={}, arm={})
    ground = end[2] + REF_POS["foot_l"][2]               # ankle height above the road
    heel_z = pel[2] + k["drop"] + k["heel_down"]
    heel_y = pel[1] + k["back"] + k["heel_fwd"]

    def stance(side):
        f = REF_POS["foot_" + side]
        return add((end[0], end[1], 0.0), qrot(Yend, (f[0], f[1], ground)))
    feet = {}
    # left foot: lifted over the sill, planted outside, one settling step at the end
    lf_seat = (15.0, heel_y, heel_z)
    lf_out = (end[0] - 26.0, end[1] + 22.0, ground)
    feet["l"] = spline([(0.0, lf_seat), (0.08, lf_seat), (0.22, (40.0, heel_y - 6.0, heel_z + 16.0)),
                        (0.34, (lf_out[0] - 6.0, lf_out[1] + 4.0, ground + 12.0)), (0.42, lf_out), (0.80, lf_out)], t)
    if t > 0.80:
        u = ss(0.80, 0.94, t)
        feet["l"] = add(lerpv(lf_out, stance("l"), u), (0.0, 0.0, 7.0 * math.sin(math.pi * u)))
    # right foot: follows once the hips have turned, then steps in beside the left
    rf_seat = (-15.0, heel_y, heel_z)
    rf_out = (end[0] - 34.0, end[1] - 14.0, ground)
    feet["r"] = spline([(0.0, rf_seat), (0.30, rf_seat), (0.42, (20.0, heel_y - 10.0, heel_z + 14.0)),
                        (0.54, (rf_out[0] - 10.0, rf_out[1], ground + 14.0)), (0.62, rf_out), (0.86, rf_out)], t)
    if t > 0.86:
        u = ss(0.86, 1.0, t)
        feet["r"] = add(lerpv(rf_out, stance("r"), u), (0.0, 0.0, 6.0 * math.sin(math.pi * u)))
    for s_, sx in (("l", 1), ("r", -1)):
        pose["leg"][s_] = (feet[s_], qrot(Y, norm((sx * 0.2, 1.0, 0.3))))
        pose["aim"]["foot_" + s_] = ("ball_" + s_, qrot(Y, norm((sx * 0.05, 0.95, -0.25 * (1 - ss(0.3, 0.6, t))))))
    # hands: left from the wheel to the door frame (pull), right from the wheel to the seat (push), then free
    wheel_l = (19.0, pel[1] + k["back"] + k["hand_fwd"], pel[2] + k["drop"] + k["hand_up"])
    wheel_r = (-19.0, pel[1] + k["back"] + k["hand_fwd"], pel[2] + k["drop"] + k["hand_up"])
    frame = (70.0, pel[1] + 26.0, seat_pel[2] + 52.0)
    bolster = (8.0, pel[1] - 10.0, seat_pel[2] + 6.0)
    hang_l = add(hips, qrot(Y, (22.0, 6.0, -14.0)))
    hang_r = add(hips, qrot(Y, (-22.0, 6.0, -14.0)))
    hl = lerpv(lerpv(wheel_l, frame, ss(0.04, 0.24, t)), hang_l, ss(0.70, 0.92, t))
    hr = lerpv(lerpv(wheel_r, bolster, ss(0.12, 0.34, t)), hang_r, ss(0.58, 0.82, t))
    pose["arm"]["l"] = (hl, qrot(Y, norm((1.0, -0.5, -0.45))))
    pose["arm"]["r"] = (hr, qrot(Y, norm((-1.0, -0.6, -0.3))))
    pose["aim"]["hand_l"] = hand_follow("l")
    pose["aim"]["hand_r"] = hand_follow("r")
    return pose


def car_exit(t):
    return car_exit_pose("drive", t)


def car_exit_low(t):
    return car_exit_pose("low", t)


def car_enter(t):
    return car_exit_pose("drive", 1.0 - t)


def car_enter_low(t):
    return car_exit_pose("low", 1.0 - t)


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
    _o, _pp = solve(car_exit_pose(kind, 1.0))
    log("EXIT %s end pelvis %.1f %.1f %.1f feet l %s r %s" % (kind, _pp["pelvis"][0], _pp["pelvis"][1], _pp["pelvis"][2],
        tuple(round(c, 1) for c in _pp["foot_l"]), tuple(round(c, 1) for c in _pp["foot_r"])))
    _o, _pp = solve(sit_pose(kind))
    log("SIT %s pelvis %.1f %.1f %.1f" % (kind, _pp["pelvis"][0], _pp["pelvis"][1], _pp["pelvis"][2]))
log("ANIMS_DONE")
# Sanity check of the swim poses (component space: +Y forward, +Z up).
for _t in (0.0, 0.25, 0.5, 0.75):
    _o, _pp = solve(swim_forward(_t))
    log("SWIM t=%.2f " % _t + " ".join("%s(%.0f,%.0f,%.0f)" % ((b,) + tuple(_pp[b])) for b in ("pelvis", "head", "foot_l", "foot_r", "hand_l", "hand_r", "calf_l")))
