"""Export the UE5 mannequin (mesh + skeleton) to FBX so Blender can author animations on it.

UnrealEditor-Cmd Heist.uproject -run=pythonscript -script="$PWD/Tools/Anims/ExportMannequin.py" -EnablePlugins=PythonScriptPlugin -unattended
"""
import os
import unreal

ROOT = unreal.Paths.convert_relative_path_to_full(unreal.Paths.project_dir())
out = os.path.join(ROOT, "ArtSource", "Anims", "SKM_Manny_Simple.fbx")
mesh = unreal.load_asset("/Game/Characters/Mannequins/Meshes/SKM_Manny_Simple")
task = unreal.AssetExportTask()
task.object = mesh
task.filename = out
task.automated = True
task.replace_identical = True
task.prompt = False
task.exporter = unreal.SkeletalMeshExporterFBX()
opts = unreal.FbxExportOption()
opts.set_editor_property("ascii", False)
opts.set_editor_property("export_morph_targets", False)
task.options = opts
ok = unreal.Exporter.run_asset_export_task(task)
skel = mesh.get_editor_property("skeleton")
unreal.log_warning("HEIST_ANIM export %s -> %s skeleton=%s" % (ok, out, skel.get_path_name() if skel else None))

unreal.SystemLibrary.quit_editor()
