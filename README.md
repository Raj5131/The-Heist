# THE HEIST (Unreal Engine 5.8, C++, macOS)

An open-world crime game set in Port Alamar, a fictional Gulf Coast city in Florida, building toward
one major heist. Story, characters and setting are original: see `Docs/STORY.md`.
Progress, known bugs and next steps live in `DEVELOPMENT_PROGRESS.md`.

## Current playable build

1. **Title** (MainMenu map): animated 3D vault, the "THE HEIST" logo, PLAY and QUIT. Pressing Play in the
   editor always starts here (the editor opens MainMenu; the city redirects here if no slot was chosen).
2. **Save slots**: two cards (Slot A / Slot B) with chapter and mission, crew size, cash, play time, story
   progress and last-saved date. CONFIRM stays greyed out until a slot is selected.
3. **Loading**: the vault opens, then a loading card whose bar is finished by World Partition streaming.
4. **Port Alamar** (PortAlamar map): downtown Bayfront, Las Palmas and the bay around them. Chapter 1,
   *Underwater*, starts at Quintero Pawn & Loan with Rosa.

Controls: WASD move, mouse look, Shift run, Space jump (or vault a railing), C crouch, E talk / use,
1-5 reply, **M map**, J journal, **F5 quick save**, H controls panel, Esc pause.
Cars: **E/F** at a door (open, pull the driver out, get in), **W/S** throttle / brake-reverse, **A/D** steer,
**Space** handbrake, **E/F** to get out (gamepad: triggers and left stick).
Development builds only: **N admin mode** (fly anywhere: wheel or +/- speed, Shift x4, Space/E up, Ctrl/Q down, N lands).

Empty slot = new game (written to the slot at once). Used slot = continue where you saved. Every save
(pause menu, F5, autosave at each mission and chapter end) goes to the slot you picked.

## Build on your Mac

1. Copy this `Heist` folder somewhere permanent, e.g. `~/Documents/UnrealProjects/Heist`.
2. Generate the Xcode project (Terminal):

   "/Users/Shared/Epic Games/UE_5.8/Engine/Build/BatchFiles/Mac/GenerateProjectFiles.sh" -project="$HOME/Documents/UnrealProjects/Heist/Heist.uproject" -game -engine

   (You can also right-click Heist.uproject and choose Services > Generate Xcode Project.)
3. Compile the editor target from Terminal:

   "/Users/Shared/Epic Games/UE_5.8/Engine/Build/BatchFiles/Mac/Build.sh" HeistEditor Mac Development -project="$HOME/Documents/UnrealProjects/Heist/Heist.uproject"

   (Or open the generated .xcworkspace in Xcode, pick the "HeistEditor - Mac" scheme, and press Cmd+B.)
4. Double-click Heist.uproject to open the editor.
5. The maps are generated (see "City pipeline" below). Game Default Map is /Game/Maps/MainMenu and the
   editor opens /Game/Maps/PortAlamar. Play from MainMenu for the full flow.

## City pipeline (Port Alamar)

All scripted and repeatable; details in `Docs/TECHNICAL_DESIGN.md`. Close the editor before steps 3-4.

1. `python3 Tools/City/MakeCityTextures.py` (procedural PBR sets and signage -> `ArtSource/City/Textures`)
2. `/Applications/Blender.app/Contents/MacOS/Blender -b --python Tools/City/BuildPawnShop.py`
   (meshes -> `ArtSource/City/Meshes`, layout -> `ArtSource/City/PawnShopLayout.json`, editable `PawnShop.blend`)
   then `... --python Tools/City/BuildLasPalmas.py` (Avenida Flores: 19 buildings generated from
   `Tools/City/LasPalmasData.py`, streets, markings, furniture -> `LasPalmasLayout.json`, `LasPalmas.blend`)
   then `... --python Tools/City/BuildCity.py` (the rest of the city from `Tools/City/CityPlan.py`: street grid,
   downtown Bayfront towers and landmarks, Las Palmas houses and shops, the waterfront, props, parked cars and
   the playable edge -> `CityLayout.json`, `CityPlan.json`, `City.blend`)
3. `"/Users/Shared/Epic Games/UE_5.8/Engine/Binaries/Mac/UnrealEditor-Cmd" "$PWD/Heist.uproject" -run=pythonscript -script="$PWD/Tools/City/ImportCityAssets.py" -EnablePlugins=PythonScriptPlugin -unattended`
4. Same command with `Tools/City/BuildPortAlamar.py` (rebuilds the World Partition PortAlamar map; MainMenu is
   created only if it is missing).
5. Build the HLODs (distant stand-ins for buildings outside the streaming range):
   `"/Users/Shared/Epic Games/UE_5.8/Engine/Binaries/Mac/UnrealEditor-Cmd" "$PWD/Heist.uproject" /Game/Maps/PortAlamar -run=WorldPartitionBuilderCommandlet -Builder=WorldPartitionHLODsBuilder -AllowCommandletRendering -unattended`

`python3 Tools/City/MakeGameMap.py` redraws the in-game map image (`ArtSource/UI/T_HeistMap.png`; run the
import afterwards). Crouch and swim animations are authored in Unreal by
`UnrealEditor-Cmd ... -script="$PWD/Tools/Anims/BuildMannequinAnims.py"` (same command style as step 3).
`Saved/Agent/rebuild.sh [noimport|noshots|shotsonly]` chains import (incremental), map build, HLOD build and
the automated `-HeistShots` check, and restores your saves afterwards.

`python3 Tools/City/MakeCityMap.py` redraws the planning map in `Docs/`; `python3 Tools/City/CityPlan.py` prints every block and what stands on it.

## Vehicle pipeline

`python3 Tools/Vehicles/MakeVehicleTextures.py` (badges, nameplates, plate, grilles, carbon), then
`/Applications/Blender.app/Contents/MacOS/Blender -b --python Tools/Vehicles/BuildVehicles.py [-- --only Id,Id --preview]`
(31 cars from `Tools/Vehicles/VehicleCatalog.py` -> `ArtSource/Vehicles/Meshes`, `VehicleLayout.json` and the
generated `Source/Heist/HeistVehicleCatalog.inl`; previews in `Saved/VehiclePreviews`), then
`UnrealEditor-Cmd ... -script="$PWD/Tools/Vehicles/ImportVehicles.py"` (same style as the city import; run after it).
Quick in-game checks: `Tools/Test/quickshots.sh admin,vehicles` (no save slot is touched).

## Planning model (used by the crew missions and the heist)

- Money: $6,000 to spend on recruits, scouting, investigations and some choices.
- Recruit Kenji, Dominic, Mara and Alex. You need at least 3 crew (including June) to launch.
- Scout locations to raise Plan quality (and Heat). Some scouting exposes a crew member's secret motive.
- Investigate a member ($250) to see their real motive AND whether they have turned on you.
- Six decisions, one day each. Every choice changes trust, rapport between members, heat and plan.
- Each day, members with low trust, high temptation, high heat and poor relationships may betray you in secret.
- Launch the heist: success depends on plan, skill, heat, trust and traitors. Four main endings.

The strategy prototype below is kept: its crew, trust, heat, decisions and endings become the
planning board of Act II (mission *Fault Lines*). Its old Slate panel (`SHeistMainPanel`) is no
longer reachable from the menu.

## Files

- HeistGameMode: front end (vault, title, slots, first half of loading)
- HeistWorldGameMode, HeistPlayerController, HeistPlayerCharacter: the open world
- HeistStorySubsystem: missions, modes, flags, conversations; HeistWorldTypes.h: its data
- HeistCampaignSubsystem: save slots and the crew planning model; HeistSaveGame: versioned save data
- HeistWorldActors: NPCs, doors, usable objects, area triggers
- SHeistStartScreen, SHeistLoadingScreen, SHeistHUD, SHeistPauseMenu, SHeistJournal, HeistStyle.h: UI
- HeistSettings: player settings; HeistDevShots.h: the `-HeistShots` automated check
- Content/Data/HeistRoster.csv: optional, import as a DataTable (row type HeistMemberRow) and pass it to LoadRosterFromTable

## Tuning for low memory

Config/DefaultEngine.ini turns off Lumen, virtual shadow maps, Nanite and static lighting. Mesh distance
fields are on, only for sky occlusion indoors. See `Docs/TECHNICAL_DESIGN.md` for the full list.

## Vault start-screen art

The editable vault backdrop is in `Content/Art/VaultStartScreen/VaultStartScene.blend`.
It uses simple geometry and procedural materials only (no texture downloads), and the
two recessed ceiling bars have a subtle 72-frame flicker animation in Blender.

- Use `SM_VaultStartScene.glb` when importing the geometry to Unreal.
- Keep the final flicker in Unreal with a small emissive-material and light-intensity
  animation; that is more efficient than importing Blender's material animation.
- `Tools/CreateVaultStartScene.py` rebuilds the asset and preview if the Blender scene
  needs a clean reset. Open the file in Blender's Scripting workspace and press Run.

### Start screen pipeline

The 3D start screen uses the Blender vault directly, split into animatable parts:

0. `/Applications/Blender.app/Contents/MacOS/Blender -b --python Tools/CreateVaultStartScene.py`
   rebuilds the detailed vault (frame, hinges, dial, spoked wheel, locking bolts, keypad) and exports the GLB.
   Object-name prefixes decide what moves: `Door `, `Handle `, `Dial knob`, `Locking bolt`.
1. `python3 Tools/SplitVaultGLB.py`: splits `SM_VaultStartScene.glb` into room, door, wheel, dial,
   bolts and light-bar meshes in `Content/Art/VaultStartScreen/Parts/`, each with its own pivot.
2. `python3 Tools/MakeTitleArt.py`: renders the grunge "THE HEIST" logo to `Content/Art/UI/T_HeistTitle.png` (2048x512).
3. Import both into `/Game` (close the editor first):

   "/Users/Shared/Epic Games/UE_5.8/Engine/Binaries/Mac/UnrealEditor-Cmd" "$PWD/Heist.uproject" -run=pythonscript -script="$PWD/Tools/ImportStartScreenAssets.py" -EnablePlugins=PythonScriptPlugin -unattended

4. Realistic surfaces: `python3 Tools/MakeVaultTextures.py` (procedural brushed/machined steel,
   powder-coat, painted plate and concrete maps), then run `Tools/BuildVaultMaterials.py` the same way
   as step 3. It builds `M_VaultSurface` (object-space triplanar PBR with floor grime) plus one
   instance per surface, assigns them to the meshes and turns Nanite off (its fallback mesh makes
   the round parts polygonal on this Mac). Re-run it after any mesh reimport.

`AHeistVaultBackdropActor` animates it: the wheel rocks, the strips replay Blender's flicker keys,
and after a slot is picked the dial turns, the wheel spins, the bolts retract and the door swings open. To capture test screenshots,
launch with `-game -HeistShots` (add `-HeistSlot=B` for Slot B). The check is driven by state, not timers:
it hovers and clicks PLAY, checks CONFIRM is greyed out, selects the slot, confirms, captures the vault and
loading screens, then in the world: spawn, Rosa's prompt, the conversation, the next objective, the pause
menu (and saves), the Journal, and every review camera tagged `HeistShot_*`. Screenshots go to
`Saved/Screenshots/MacEditor/`; results are `HeistShots:` lines in `~/Library/Logs/Heist/Heist.log`.
Note: the check plays Mission 1 and saves, so it changes the slot it uses.
