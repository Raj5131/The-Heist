"""Export the UE5 mannequin (SKM_Manny_Simple) as FBX so Blender can rebuild the people on its exact skeleton.

UnrealEditor-Cmd Heist.uproject -run=pythonscript -script="$PWD/Tools/Characters/ExportMannyFBX.py"
Writes ArtSource/Characters/Mannequin/SKM_Manny_Simple.fbx (bone frames exactly as Unreal stores them).
"""
import os
import unreal

ROOT = unreal.Paths.convert_relative_path_to_full(unreal.Paths.project_dir())
out = os.path.join(ROOT, "ArtSource", "Characters", "Mannequin", "SKM_Manny_Simple.fbx")
mesh = unreal.load_asset("/Game/Characters/Mannequins/Meshes/SKM_Manny_Simple")
task = unreal.AssetExportTask()
task.object = mesh
task.filename = out
task.automated = True
task.replace_identical = True
task.prompt = False
opts = unreal.FbxExportOption()
opts.set_editor_property("ascii", False)
opts.set_editor_property("export_morph_targets", False)
opts.set_editor_property("level_of_detail", False)
task.options = opts
ok = unreal.Exporter.run_asset_export_task(task)
unreal.log_warning("HEIST_PEOPLE export manny ok=%s -> %s" % (ok, out))
