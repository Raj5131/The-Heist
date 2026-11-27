"""Import the start-screen art into /Game. Run inside Unreal (Python), e.g. headless:

  UnrealEditor-Cmd Heist.uproject -run=pythonscript -script="Tools/ImportStartScreenAssets.py"

Re-running is safe: existing assets are replaced.
Prereq: python3 Tools/SplitVaultGLB.py and python3 Tools/MakeTitleArt.py
"""
import os

import unreal

ROOT = unreal.Paths.convert_relative_path_to_full(unreal.Paths.project_dir())
PARTS = os.path.join(ROOT, "Content", "Art", "VaultStartScreen", "Parts")
TITLE = os.path.join(ROOT, "Content", "Art", "UI", "T_HeistTitle.png")


def task(src, dest):
    t = unreal.AssetImportTask()
    t.filename = src
    t.destination_path = dest
    t.automated = True
    t.replace_existing = True
    t.save = True
    return t


tasks = [task(os.path.join(PARTS, n + ".glb"), "/Game/Art/VaultStartScreen/Meshes")
         for n in ("SM_VaultRoom", "SM_VaultDoor", "SM_VaultWheel", "SM_VaultDial", "SM_VaultBolts", "SM_VaultLightBars")]
tasks.append(task(TITLE, "/Game/Art/UI"))
unreal.AssetToolsHelpers.get_asset_tools().import_asset_tasks(tasks)

for t in tasks:
    for path in t.imported_object_paths:
        asset = unreal.load_asset(path)
        unreal.log("HEIST_IMPORT %s (%s)" % (path, asset.get_class().get_name() if asset else "None"))
        if isinstance(asset, unreal.StaticMesh):
            b = asset.get_bounding_box()
            unreal.log("HEIST_BOUNDS %s min=%s max=%s" % (path, b.min, b.max))
            for i, m in enumerate(asset.static_materials):
                unreal.log("HEIST_SLOT %s %d %s -> %s" % (path, i, m.material_slot_name,
                           m.material_interface.get_path_name() if m.material_interface else None))
        if isinstance(asset, unreal.Texture2D):
            asset.set_editor_property("compression_settings", unreal.TextureCompressionSettings.TC_EDITOR_ICON)
            asset.set_editor_property("lod_group", unreal.TextureGroup.TEXTUREGROUP_UI)
            asset.set_editor_property("mip_gen_settings", unreal.TextureMipGenSettings.TMGS_NO_MIPMAPS)
            asset.set_editor_property("srgb", True)
            unreal.EditorAssetLibrary.save_loaded_asset(asset)
        if isinstance(asset, unreal.MaterialInstanceConstant):
            names = [p.parameter_info.name for p in asset.scalar_parameter_values] + \
                    [p.parameter_info.name for p in asset.vector_parameter_values]
            unreal.log("HEIST_MAT %s parent=%s params=%s" % (path, asset.parent.get_path_name() if asset.parent else None, names))
