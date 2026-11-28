# People: how the characters are made

Everyone in Port Alamar (Eli, the story cast, drivers, the pavement crowd) is one of 30 **Microsoft
Rocketbox** people (MIT licence, see `ArtSource/Characters/Rocketbox/LICENSE.md`), rebuilt on the game's
own UE5 mannequin skeleton. The mannequin meshes are only a fallback now.

## Why the mannequin skeleton

Every system already runs on `SK_Mannequin`: `ABP_Unarmed` (walk/run/jump), the crouch, swim,
car-seat and door clips, vehicle seating, the NPC routes. `BuildPeople.py` re-binds each person's skin
to the mannequin's bones instead of adding a second skeleton and a runtime retarget:

* joints move to where that person's joints are (they keep their own proportions);
* each bone keeps the mannequin's axes, turned by the small rotation that takes the mannequin's limb
  onto the person's limb, so a mannequin clip poses them the same way;
* skin weights are renamed onto mannequin bones (face bones fold into `head`).

`UHeistEditorTools::SetProportionalRetargeting` sets the skeleton's translation retargeting (bone
lengths from each body, pelvis height scaled) so a 1.72 m woman and a 1.87 m man share every clip.

## Rebuilding

```
Tools/Characters/FetchRocketbox.sh        # ~2.5 GB of sources into ArtSource/Characters/Rocketbox/_raw (not in git)
Tools/Test/rebuild_people.sh              # Blender conversion, Unreal import, procedural clips
Tools/Test/rebuild_people.sh importonly   # only the Unreal side (uses ArtSource/Characters/People)
Tools/Test/quickshots.sh people           # in-game check: bodies, crowd, car doors, swimming
```

* `ExportMannyFBX.py` (Unreal): writes the mannequin as FBX, the skeleton Blender builds on.
* `BuildPeople.py` (Blender): `people` -> `ArtSource/Characters/People/<Name>/` (FBX + textures:
  1024 px for the crowd, 2048 px faces for the cast); `anims` -> `ArtSource/Characters/Anims/*.json`
  (mocap walks, runs, idles, look-arounds, turns as mannequin bone tracks; walk/run travel and turn
  rotation taken out of the root, the measured walk speeds go into `FHeistGait`).
* `ImportPeople.py` (Unreal): textures, `M_Person` / `M_PersonHair` and one instance per slot, the mesh
  on `SK_Mannequin` with `PA_Mannequin`, 4 LODs (100/50/25/10 % triangles, screen sizes 1/0.35/0.16/0.06,
  no shadow on the last), and the `A_Ped_*` clips.

## Who is who (`HeistPeople.cpp`)

| Story character | Body |
|---|---|
| Eli | Male_Adult_08 |
| June Lindquist | Female_Adult_05 |
| Rosa Quintero | Female_Adult_11 |
| Kenji Mori | Male_Adult_09 |
| Dominic Reyes | Male_Adult_10 |
| Benny Salas | Male_Adult_04 |
| Mara Okafor | Business_Female_01 |
| Alex Kessler | Male_Adult_16 |
| Wade Harlan | Business_Male_04 |
| Mrs. Ortega | Business_Female_02 |
| Brent (sales rep) | Business_Male_01 |
| Sentinel guard | Security_Male_01 |

The other 18 (10 men, 8 women; young, adult and older; casual, business, street, work, party clothes)
are the crowd and the drivers. Cast bodies never appear in the crowd.

## MetaHumans for the main cast

Eli, June, Kenji, Dominic, Mara, Alex and Harlan also have a MetaHuman (`CreateMetaHumans.py`):
`/Game/Characters/MetaHumans/MHC_<Name>` is the editable MetaHuman Character, and
`/Game/Characters/MetaHumans/Built/<Name>/BP_<Name>` the OPTIMIZED (High) build the game uses
(`Built/Common` holds the shared rigs and anim blueprints).

| Character | Preset base + face blend | Hair |
|---|---|---|
| Eli | Victor + Lorenzo | WI_Hair_S_Casual, stubble |
| June | Vivian + Jelena | WI_Hair_M_BobStraight |
| Kenji | Kelvin + Aoi | WI_Hair_M_Layered |
| Dominic | Mateo + Jorge | WI_Hair_S_CurlyFade, stubble |
| Mara | Zuri + Etta | WI_Hair_L_Straight |
| Alex | Orlando + Bruce | WI_Hair_S_Messy |
| Harlan | Walter + Victor | WI_Hair_S_BaldingStubble |

Body (height, masculine/feminine, fat, muscularity) and skin tone are set to match the Rocketbox body.
The wardrobe has one garment (`WI_DefaultGarment`, T-shirt and shorts); everyone wears it until there
are real clothes.

**In the game** (`HeistPeople::AttachMetaHuman`): the MetaHuman actor is attached to the character's
Rocketbox mesh. Its body runs `UHeistFollowAnimInstance`, which copies the Rocketbox pose bone by bone
(rotations, by mannequin bone name; the MetaHuman keeps its own bone lengths, the pelvis height is
scaled), so every existing clip and the car/swim code drive it unchanged. The face, outfit and grooms
follow the body as Epic's blueprint sets them up. The Rocketbox body stays (hidden, still animating) and
is drawn instead beyond 35 m, when the MetaHuman is missing, or with `-HeistNoMetaHumans`.

**Remaking them** (needs the Epic sign-in for the cloud steps, and the MetaHuman Creator Core Data
option of UE 5.8 in the Launcher):

```
# 1. shape + auto-rig + textures, headless (a browser opens for Epic's device sign-in the first time)
HEIST_MH_STAGE=cloud UnrealEditor-Cmd "$PWD/Heist.uproject" -run=pythonscript \
    -script="$PWD/Tools/Characters/CreateMetaHumans.py" -EnablePlugins=PythonScriptPlugin -AllowCommandletRendering -unattended
# 2. hair/shirt colours + build: GUI editor only (the build opens editor tabs and crashes a commandlet)
HEIST_MH_STAGE=build UnrealEditor "$PWD/Heist.uproject" -EnablePlugins=PythonScriptPlugin \
    -ExecutePythonScript="$PWD/Tools/Characters/CreateMetaHumans.py"
```

`HEIST_MH_ONLY=Eli,June` limits it to some characters. `HEIST_MH_STAGE=hair` (headless) only rewrites
hair colour and shading in the built groom materials: the MetaHuman hair colour parameters are not
reachable from Python, so the script sets `hairMelanin` (0.25 blond .. 1 black) and a duller, rougher
strand (Epic's default shine turns dark hair and thin brows grey-white under the game's bright sky)
directly on `Built/<Name>/Grooms/MI_WI_*`. A rebuild overwrites them, so the build stage reapplies it.
Known engine limits (5.8.4):
`set_face_model_coefficients` hits an ensure and crashes, so faces are blended with landmarks; the
first build into an empty `Built/Common` can fail on a Control Rig link, so build again.

Not used: Epic's **City Sample Crowds** on Fab supports UE 5.0-5.3 only. The experimental MetaHuman
Crowd plugin (`Engine/Plugins/MetaHuman/MetaHumanCrowd`) has not been tried yet; the crowd stays Rocketbox.
