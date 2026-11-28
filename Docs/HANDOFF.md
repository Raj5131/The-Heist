# Handoff (2026-11-28)

Read this first, then `DEVELOPMENT_PROGRESS.md` only for detail. Delete this file once it has been acted on.

## Where things are
- Branch **`people-overhaul`**, last commit `8bf653720`, pushed, working tree clean. Chain:
  `main` ← … ← `chapter-2-phase-two` ← `cleanup-audit` ← `people-overhaul`. **Nothing of this is on `main`**;
  merge only with the owner's yes.
- Engine is **UE 5.8.4** (the Launcher updated it with the MetaHuman content). Rebuild:
  `"/Users/Shared/Epic Games/UE_5.8/Engine/Build/BatchFiles/Mac/Build.sh" HeistEditor Mac Development -Project="$PWD/Heist.uproject"`
- In-game checks: `Tools/Test/quickshots.sh <sections> [-HeistNoTraffic -HeistNoParked]` (sections: people,
  driving, interstate, chapters, traffic, vehicles, admin, city). Screenshots in `Saved/Screenshots/MacEditor`,
  log in `Saved/Logs/Quick.txt`. The script snapshots and restores the save slots.

## Done in the last session
- **People**: 30 Rocketbox bodies on the mannequin skeleton, sidewalk crowd (`HeistPeople.cpp`, `HeistCrowd.cpp`).
- **MetaHumans** for Eli, June, Kenji, Dominic, Mara, Alex, Harlan (`Tools/Characters/CreateMetaHumans.py`,
  built into `/Game/Characters/MetaHumans/Built`). In game they copy the Rocketbox pose
  (`HeistPeople::AttachMetaHuman`, `UHeistFollowAnimInstance`); Rocketbox takes over beyond 35 m.
  Steps and engine pitfalls: `Tools/Characters/README.md`.
- **Car get-in/out** rewritten (`Tools/Anims/BuildMannequinAnims.py` → `car_enter_pose`): stand in the door
  gap facing along the car, right leg + right arm swing in, hips onto the seat ducking, left leg last.
  Exit = reverse. Door-stand yaw is now -10° (`HeistVehicles::ExitClipTurn` = `ENTER_TURN`);
  use `AHeistVehicle::GetDoorOutward()` for "away from the car".
- **Swimming**: whip flutter kick (`swim_forward`).
- **Handling** (`AHeistVehicle::UpdateDriving`): speed-limited steering lock, tyre curve with peak + fall-off,
  load sensitivity, rear grip bias, yaw stability assist (eases off on handbrake), counter-steer lock.
  Measured (interstate, no traffic): 124 km/h full-lock flick 3.9° slip; handbrake turn 24° slip, keeps 64 km/h.
- **Black tyres / grey interiors**: every car's glb had a white COLOR_0; fixed (`Tools/Vehicles/FixGlbColours.py`,
  `BuildVehicles.py` exports only "Col"), all 216 meshes reimported.

## Not checked / open
- **Look over (owner)**: get-in/out and swimming were only checked in the fixed-camera shots
  (`HeistPeople_12/14/17*`), and drifting feel only by numbers. Needs a real play with keyboard.
- The swim kick was not looked at after the rebuild (the water is opaque from the side camera).
- MetaHumans all wear the one wardrobe garment (white tee and shorts); no facial animation;
  crowd is still Rocketbox (MetaHuman Crowd plugin untried).
- `chapters` check is timing-flaky (different single failures per run).
- **Story**: Chapters 1–3 done; **Chapter 4 (the heist) and 5 not started.** Ask the owner before starting
  one (they build one chapter at a time). Story: `Docs/STORY.md`. Island (Stage 16) parked; stages 17–19 paused.

## Owner's plan
Finish the game after these quick fixes. Likely next: Chapter 4 (the heist), then 5; play-test feedback on
cars, swimming and get-in/out first.
