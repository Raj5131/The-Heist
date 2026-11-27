"""Write the UE5 mannequin's bone hierarchy and reference pose to ArtSource/Anims/MannequinSkeleton.json.

Blender rebuilds the armature from it (Tools/Anims/BuildMannequinAnims.py); no FBX round trip needed.
"""
import json
import os
import unreal

ROOT = unreal.Paths.convert_relative_path_to_full(unreal.Paths.project_dir())
mesh = unreal.load_asset("/Game/Characters/Mannequins/Meshes/SKM_Manny_Simple")
skel = mesh.get_editor_property("skeleton")
pose = unreal.AnimPoseExtensions.get_reference_pose(skel)
names = [str(n) for n in unreal.AnimPoseExtensions.get_bone_names(pose)]
bones = []
for n in names:
    local = unreal.AnimPoseExtensions.get_ref_bone_pose(pose, n, unreal.AnimPoseSpaces.LOCAL)
    world = unreal.AnimPoseExtensions.get_ref_bone_pose(pose, n, unreal.AnimPoseSpaces.WORLD)
    parent = None
    try:
        parent = str(unreal.AnimPoseExtensions.get_parent_bone_name(pose, n))
    except Exception:  # noqa: BLE001
        pass
    def tr(t):
        q = t.rotation
        return dict(loc=[t.translation.x, t.translation.y, t.translation.z], rot=[q.x, q.y, q.z, q.w], scale=[t.scale3d.x, t.scale3d.y, t.scale3d.z])
    bones.append(dict(name=n, parent=parent, local=tr(local), world=tr(world)))
out = os.path.join(ROOT, "ArtSource", "Anims", "MannequinSkeleton.json")
json.dump(dict(skeleton=skel.get_path_name(), bones=bones), open(out, "w"), indent=1)
unreal.log_warning("HEIST_ANIM bones=%d skeleton=%s parent_api=%s" % (len(bones), skel.get_path_name(), bones[1]["parent"] if len(bones) > 1 else None))
