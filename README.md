# THE HEIST (Unreal Engine 5.8, C++)

An open-world crime game set in Port Alamar, a fictional Gulf Coast city in Florida, building toward
one major heist. Story, characters and setting are original: see `Docs/STORY.md`.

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

## Build on PC instructions

IN THE READ.ME WORD DOC I SENT YA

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
`Tools/Test/rebuild.sh [noimport|noshots|shotsonly]` chains import (incremental), map build, HLOD build and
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

