"""Make the car meshes' real vertex colours the ones Unreal imports.

Blender wrote two colour sets into every ArtSource/Vehicles/Meshes/*.glb: COLOR_0 all white and COLOR_1
the atlas colours (tyres, seats, trim). Unreal's importer only reads COLOR_0, so all those parts came in
white. This moves COLOR_1 into COLOR_0 in place (BuildVehicles.py now exports only "Col"), then re-run
Tools/Vehicles/ImportVehicles.py to reimport.   python3 Tools/Vehicles/FixGlbColours.py
"""
import glob, json, os, struct, sys

root = os.path.join(os.path.dirname(os.path.abspath(__file__)), "..", "..", "ArtSource", "Vehicles", "Meshes")
fixed = 0
for path in sorted(glob.glob(os.path.join(root, "*.glb"))):
    data = open(path, "rb").read()
    magic, ver, total = struct.unpack_from("<III", data, 0)
    jlen, jtype = struct.unpack_from("<II", data, 12)
    gl = json.loads(data[20:20 + jlen])
    rest = data[20 + jlen:]
    changed = False
    for m in gl.get("meshes", []):
        for p in m["primitives"]:
            a = p["attributes"]
            if "COLOR_1" in a:
                a["COLOR_0"] = a.pop("COLOR_1")
                changed = True
    if not changed:
        continue
    js = json.dumps(gl, separators=(",", ":")).encode()
    js += b" " * ((4 - len(js) % 4) % 4)
    out = struct.pack("<III", magic, ver, 12 + 8 + len(js) + len(rest)) + struct.pack("<II", len(js), jtype) + js + rest
    open(path, "wb").write(out)
    fixed += 1
print("fixed %d glb files" % fixed)
