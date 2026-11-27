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

## MetaHumans for the main cast (needs you)

MetaHuman Creator and Fab downloads need your Epic account, so they could not be done unattended.
The bodies above already work everywhere; MetaHumans would be an upgrade for the close-up cast
(Eli, June, Kenji, Dominic, Mara, Alex, Harlan). To make one:

1. Open the project in the editor, **Edit > Plugins**, enable **MetaHuman Creator** (and **MetaHuman
   Core Tech** if asked), restart.
2. **Content Browser > right-click > MetaHuman > MetaHuman Character**, name it e.g. `MHC_Eli` in
   `/Game/Characters/MetaHumans/`. Open it, pick a preset, shape the face, choose hair and clothes.
3. Sign in when the editor asks (Auto-Rig and texture download use Epic's service). Click
   **Assemble**, choose the **UE Optimized** pipeline at the **Cinematic or High** quality you want.
4. Tell me which characters you made. MetaHuman bodies use the same bone names as the mannequin,
   so I can drive them from the existing animation with a leader pose (no retargeting), keep
   the Rocketbox body as the low-LOD stand-in, and check it in the game.

Optional, also needs your sign-in: Epic's free **City Sample Crowds** on Fab (Add to My Library, then
Add to Project) has more crowd variety on the MetaHuman skeleton.
