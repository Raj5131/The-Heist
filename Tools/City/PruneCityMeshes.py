"""Remove city meshes nothing uses any more (run by hand after a city rebuild, not part of the pipeline).

A mesh under /Game/Art/City/Meshes is deleted only when BOTH hold:
  - no layout lists it (CityLayout, LasPalmasLayout, PawnShopLayout), and
  - the asset registry finds nothing that references it (maps, HLODs, other assets).
Its source .glb in ArtSource/City/Meshes goes too. Everything is in git, so a deletion can be undone.

UnrealEditor-Cmd Heist.uproject -run=pythonscript -script="$PWD/Tools/City/PruneCityMeshes.py" -EnablePlugins=PythonScriptPlugin -unattended
Add -HeistDryRun to only list what would go.
"""
import json
import os

import unreal

ROOT = os.path.abspath(os.path.join(os.path.dirname(__file__), "..", ".."))
SRC = os.path.join(ROOT, "ArtSource", "City")
DST = "/Game/Art/City/Meshes"
DRY = "-HeistDryRun" in unreal.SystemLibrary.get_command_line()


def log(msg):
    unreal.log_warning("HEIST_PRUNE " + msg)


wanted = set()
for f in ("CityLayout.json", "LasPalmasLayout.json", "PawnShopLayout.json"):
    p = os.path.join(SRC, f)
    if os.path.exists(p):
        wanted |= set(json.load(open(p))["meshes"].keys())
log("meshes listed by the layouts: %d" % len(wanted))

eal = unreal.EditorAssetLibrary
reg = unreal.AssetRegistryHelpers.get_asset_registry()
opts = unreal.AssetRegistryDependencyOptions(include_soft_package_references=True, include_hard_package_references=True,
                                             include_searchable_names=False, include_soft_management_references=True,
                                             include_hard_management_references=True)
removed, kept_referenced = [], []
for path in eal.list_assets(DST, recursive=True, include_folder=False):
    pkg = path.split(".")[0]
    name = pkg.split("/")[-1]
    if not name.startswith("SM_") or name in wanted:
        continue
    refs = [str(r) for r in (reg.get_referencers(pkg, opts) or []) if not str(r).startswith(DST + "/" + name)]
    if refs:
        kept_referenced.append("%s <- %s" % (name, refs[0]))
        continue
    removed.append(name)
    if not DRY:
        eal.delete_asset(pkg)
for name in removed:
    glb = os.path.join(SRC, "Meshes", name + ".glb")
    if os.path.exists(glb) and not DRY:
        os.remove(glb)
# GLBs no layout lists and that never made it into Unreal.
stray = [f[:-4] for f in os.listdir(os.path.join(SRC, "Meshes")) if f.endswith(".glb") and f[:-4] not in wanted and f[:-4] not in removed]
for name in stray:
    if not DRY:
        os.remove(os.path.join(SRC, "Meshes", name + ".glb"))
if not DRY:
    for d in eal.list_assets(DST, recursive=False, include_folder=True):
        if d.endswith("/") and not eal.list_assets(d, recursive=True, include_folder=False):
            eal.delete_directory(d)
log("%s %d unused meshes: %s" % ("would remove" if DRY else "removed", len(removed), ", ".join(sorted(removed))))
log("stray .glb files %s: %s" % ("found" if DRY else "removed", ", ".join(sorted(stray)) or "none"))
log("not in a layout but still referenced (kept): %d %s" % (len(kept_referenced), "; ".join(kept_referenced[:10])))
log("PRUNE_DONE")
