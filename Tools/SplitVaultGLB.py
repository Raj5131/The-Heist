"""Split SM_VaultStartScene.glb into animatable parts for Unreal.

Each part becomes its own .glb holding ONE merged mesh (one section per material),
with node transforms baked in and the part's pivot moved to the origin. Unreal then
imports exactly one static mesh per part, and the pivot is where it rotates.

Run:  python3 Tools/SplitVaultGLB.py
"""
import json
import os
import struct

import numpy as np

HERE = os.path.dirname(os.path.abspath(__file__))
ART = os.path.join(HERE, "..", "Content", "Art", "VaultStartScreen")
SRC = os.path.join(ART, "SM_VaultStartScene.glb")
OUT = os.path.join(ART, "Parts")

# Pivots are in glTF space (Y up, -Z toward the back wall, metres).
# Blender (x, y, z) -> glTF (x, z, -y). Object-name prefixes come from
# Tools/CreateVaultStartScene.py; anything unclaimed becomes part of the room.
PARTS = {
    "SM_VaultLightBars": {"prefixes": ["Flickering ceiling bar"], "pivot": (0.0, 0.0, 0.0)},
    # Swings about the hinge axis on its left edge.
    "SM_VaultDoor": {"prefixes": ["Door "], "pivot": (-3.6, 3.8, -5.5)},
    # Spoked handle wheel, spins about its centre.
    "SM_VaultWheel": {"prefixes": ["Handle "], "pivot": (0.0, 3.4, -5.25)},
    # Combination dial knob, spins about its centre.
    "SM_VaultDial": {"prefixes": ["Dial knob"], "pivot": (1.85, 4.75, -5.56)},
    # Locking bolts, pivot at the door centre so a radial scale retracts them.
    "SM_VaultBolts": {"prefixes": ["Locking bolt"], "pivot": (0.0, 3.8, -5.92)},
    "SM_VaultRoom": {"prefixes": None, "pivot": (0.0, 0.0, 0.0)},
}
CLAIMED = [p for part in PARTS.values() if part["prefixes"] for p in part["prefixes"]]

NP_TYPES = {5126: np.float32, 5123: np.uint16, 5125: np.uint32}
WIDTH = {"SCALAR": 1, "VEC2": 2, "VEC3": 3}


def read_glb(path):
    data = open(path, "rb").read()
    json_len = struct.unpack("<I", data[12:16])[0]
    doc = json.loads(data[20:20 + json_len])
    bin_start = 20 + json_len
    bin_len = struct.unpack("<I", data[bin_start:bin_start + 4])[0]
    return doc, data[bin_start + 8:bin_start + 8 + bin_len]


def accessor(doc, binary, index):
    a = doc["accessors"][index]
    view = doc["bufferViews"][a["bufferView"]]
    start = view.get("byteOffset", 0) + a.get("byteOffset", 0)
    arr = np.frombuffer(binary, NP_TYPES[a["componentType"]], a["count"] * WIDTH[a["type"]], start)
    return arr.reshape(a["count"], WIDTH[a["type"]]) if WIDTH[a["type"]] > 1 else arr


def quat_matrix(q):
    x, y, z, w = q
    return np.array([
        [1 - 2 * (y * y + z * z), 2 * (x * y - z * w), 2 * (x * z + y * w)],
        [2 * (x * y + z * w), 1 - 2 * (x * x + z * z), 2 * (y * z - x * w)],
        [2 * (x * z - y * w), 2 * (y * z + x * w), 1 - 2 * (x * x + y * y)],
    ], dtype=np.float64)


def write_glb(path, doc, binary):
    js = json.dumps(doc, separators=(",", ":")).encode("utf-8")
    js += b" " * ((4 - len(js) % 4) % 4)
    binary += b"\0" * ((4 - len(binary) % 4) % 4)
    total = 12 + 8 + len(js) + 8 + len(binary)
    with open(path, "wb") as f:
        f.write(struct.pack("<III", 0x46546C67, 2, total))
        f.write(struct.pack("<II", len(js), 0x4E4F534A) + js)
        f.write(struct.pack("<II", len(binary), 0x004E4942) + binary)


def build_part(doc, binary, name, part):
    pivot = np.array(part["pivot"])
    by_material = {}
    for node in doc["nodes"]:
        if "mesh" not in node:
            continue
        name_ = node.get("name", "")
        if part["prefixes"] is None:
            if any(name_.startswith(p) for p in CLAIMED):
                continue
        elif not any(name_.startswith(p) for p in part["prefixes"]):
            continue
        rot = quat_matrix(node.get("rotation", [0, 0, 0, 1])) @ np.diag(node.get("scale", [1, 1, 1]))
        move = np.array(node.get("translation", [0, 0, 0])) - pivot
        for prim in doc["meshes"][node["mesh"]]["primitives"]:
            at = prim["attributes"]
            bucket = by_material.setdefault(prim.get("material", 0), {"p": [], "n": [], "t": [], "i": [], "count": 0})
            pos = accessor(doc, binary, at["POSITION"]).astype(np.float64) @ rot.T + move
            nrm = accessor(doc, binary, at["NORMAL"]).astype(np.float64) @ np.linalg.inv(rot)
            nrm /= np.linalg.norm(nrm, axis=1, keepdims=True) + 1e-12
            bucket["p"].append(pos)
            bucket["n"].append(nrm)
            bucket["t"].append(accessor(doc, binary, at["TEXCOORD_0"]))
            bucket["i"].append(accessor(doc, binary, prim["indices"]).astype(np.uint32) + bucket["count"])
            bucket["count"] += len(pos)

    blob = bytearray()
    views, accessors, prims = [], [], []

    def add(arr, kind, target, with_bounds=False):
        arr = np.ascontiguousarray(arr)
        while len(blob) % 4:
            blob.append(0)
        views.append({"buffer": 0, "byteOffset": len(blob), "byteLength": arr.nbytes, "target": target})
        blob.extend(arr.tobytes())
        acc = {"bufferView": len(views) - 1, "componentType": 5125 if arr.dtype == np.uint32 else 5126,
               "count": len(arr), "type": kind}
        if with_bounds:
            acc["min"], acc["max"] = arr.min(0).tolist(), arr.max(0).tolist()
        accessors.append(acc)
        return len(accessors) - 1

    for material, b in sorted(by_material.items()):
        prims.append({
            "attributes": {
                "POSITION": add(np.concatenate(b["p"]).astype(np.float32), "VEC3", 34962, True),
                "NORMAL": add(np.concatenate(b["n"]).astype(np.float32), "VEC3", 34962),
                "TEXCOORD_0": add(np.concatenate(b["t"]).astype(np.float32), "VEC2", 34962),
            },
            "indices": add(np.concatenate(b["i"]), "SCALAR", 34963),
            "material": material,
        })

    out = {
        "asset": doc["asset"],
        "extensionsUsed": doc.get("extensionsUsed", []),
        "scene": 0,
        "scenes": [{"name": name, "nodes": [0]}],
        "nodes": [{"name": name, "mesh": 0}],
        "meshes": [{"name": name, "primitives": prims}],
        "materials": doc["materials"],
        "accessors": accessors,
        "bufferViews": views,
        "buffers": [{"byteLength": len(blob)}],
    }
    write_glb(os.path.join(OUT, name + ".glb"), out, bytes(blob))
    print("%-18s %d materials" % (name, len(prims)))


def main():
    doc, binary = read_glb(SRC)
    os.makedirs(OUT, exist_ok=True)
    for name, part in PARTS.items():
        build_part(doc, binary, name, part)


if __name__ == "__main__":
    main()
