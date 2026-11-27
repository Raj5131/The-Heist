# Handoff (2026-11-27, end of session)

Start here. Details are in `DEVELOPMENT_PROGRESS.md` (by stage) and `Docs/STORY.md` (the story and its choices).

## Where things stand

| What | State |
|---|---|
| `main` | The 9-stage overhaul (merged 2026-11-27 with the owner's yes). Nothing after that. |
| `stage-10-admin-mode` ... `stage-15-interstate` | Expansion 2, stages 10-15, all done and pushed. Each branch is cut from the one before. |
| `chapter-2-phase-two` | Cut from `stage-15-interstate`. **Contains everything**: stages 10-15 plus Chapters 2 and 3. Pushed. |
| Merge into `main` | **Not done.** Waiting for the owner's yes. Merging `chapter-2-phase-two` alone brings in all of the above. |
| Chapter 4 (*The Meridian Job*, the heist) | **Not started.** The owner asked to stop before it and be asked. |
| Stage 16 (second island) | Parked by the owner. Code is committed but not hooked in: `Tools/City/Island.py`, `island_kit.py`. |
| Stages 17-19 (performance, UI polish, final QA) | Paused by the owner (chapters first). |
| Overnight work | The hourly `heist-overnight-resume` scheduled task was **deleted** on 2026-11-27 at the owner's request. No schedules exist. Overnight runs only when the owner asks that day. |

## What was done this session

- **Stage 10, admin mode**: N to fly, no collision, land anywhere (development builds only).
- **Stage 11, vehicles**: 31 original cars from 13 fictional makers, built in Blender.
- **Stage 12, driving**: doors, stealing cars (from parking or from drivers), driving. No police.
- **Stage 13, traffic**: traffic and traffic lights; the collection everywhere.
- **Stage 14, city polish**: yards, streetscape, downtown.
- **Stage 15, the I-9**: an elevated interstate with two interchanges and traffic.
- **Chapters 2 and 3**: playable up to the heist (see `DEVELOPMENT_PROGRESS.md` → "Chapters 2 and 3"):
  - *Gala Season*, *Open House*, *Sentinel*, *Saltgrass*, *Fault Lines*, *Dry Run*.
  - New cast: Mara, Wade Harlan, Alex, a Sentinel guard.
  - New mission types: tailing someone, timed runs, getting a (fast) car.
  - June stands in for givers who walk away; steps with crew who have left drop out.
  - Tested by `Tools/Test/quickshots.sh chapters` (42 checks) and by the full `rebuild.sh` run. Everything passes at
    ~60 fps; the only three timeouts are old, harmless waits in the push-box and traffic checks.

## How to check it yourself

```
Tools/Test/quickshots.sh chapters        # Chapters 2-3 played through (~6 min), results printed
Tools/Test/rebuild.sh shotsonly          # everything (~15 min); screenshots in Saved/Screenshots/MacEditor
```
Both snapshot and restore the save slots. In the game, a new game starts at Chapter 1. To try Chapters 2-3
quickly, play Chapter 1 or ask for a dev shortcut (`UHeistStorySubsystem::DevJumpToChapter`, not bound to a key yet).

## Code audit (2026-11-27): what exists but isn't used

Most of the ~100k+ lines added in the last day are generated data, not code: city layout JSON (~240k lines)
and Unreal asset pointer files (~174k). Hand-written code is ~13k lines of Python and ~15k of C++. All of it
is hooked in except the items below. **Nothing was deleted; each needs the owner's OK.**

1. **The heist planning model has no screen** (most important; it's what Chapter 4 should use).
   - `UHeistCampaignSubsystem` still computes crew trust, rapport and secrets, the six planning decisions, plan
     quality, `ComputeSuccessChance`, `AdvanceDay` and `ResolveHeist`.
   - The game only uses it to recruit crew from the story.
   - `SHeistMainPanel` (328 lines, from the original prototype) is the only screen that showed it, and nothing
     opens it.
   - The Chapter 2-3 decisions (split, ledger, buyer, guard, Alex, Mara) are recorded in the story, not fed into
     this model yet.
2. **`AHeistMuseumSceneActor`** (140 lines, from the original prototype): never placed in any map.
3. **About 20 small unused functions**: wrappers and getters such as `SaveCampaign`/`LoadCampaign`/`HasSave`
   (slot-0 shortcuts from before slot saves), `GetSaveSlotSummary`, `IsMissionGiver`, `IsObjectiveTarget`,
   `HeistTraffic::SetCarCap`/`DevSpawnAt`, `AHeistVehicle::SetModel`, `SHeistHUD::ObjectiveHeader`,
   `SHeistMapView::DevToggleWaypoint`. Harmless; can be removed in one cleanup.
4. **Stale city meshes** (still imported on every rebuild, never placed):
   - `SM_City_FarLand`, `SM_City_Water` and seven `SM_City_Mass_*` sizes: old exports the current
     `BuildCity.py` no longer makes.
   - The five placeholder cars `SM_Car_Sedan/SUV/Compact/Pickup/Taxi`: still built as stand-ins, but every one is
     swapped for a car from the collection.
   - `SM_Bollard`: built but never placed.
   - `SM_Pool_6x3`: only used for small yards; none at the moment.
5. **Scripts outside the pipelines**:
   - `Tools/Anims/ExportMannequin.py` was replaced by `DumpSkeleton.py` and can go.
   - `Tools/BuildVaultMaterials.py`, `Tools/City/MakeCityMap.py` and `Tools/Anims/DumpSkeleton.py` are one-off
     generators (run by hand, outputs in use). Fine to keep.
6. **Leftovers from the old overnight setup**: `Saved/Agent/` (heartbeat file, copies of the test scripts). The
   test scripts still write the heartbeat file. Harmless; can go in the cleanup.

## Plan for the next session

**First, the owner's call:**
1. Merge `chapter-2-phase-two` into `main`? (Never without a yes.)
2. Go ahead with Chapter 4?
3. Do the cleanup from the audit (items 2-6)?

**Chapter 4, *The Meridian Job*** (branch `chapter-4-meridian-job`, from `chapter-2-phase-two`), if approved:
- **Hook up the planning model** (audit item 1):
  - Feed the Chapter 2-3 decisions and crew into plan quality and success chance.
  - Give the planning a screen in the current UI style (black, white, turquoise, deep red), replacing
    `SHeistMainPanel`.
- **Gala night**:
  - Tropical Storm Ines: night, rain, wind.
  - The power cut at 9:40, which starts the vault door's 90-second reboot that Dominic described.
- **The Pavilion interior.** Today only the forecourt is walkable. Needed: lobby, service corridor and vault level.
  The entry depends on the choices made:
  - the gala (Mara's invitations);
  - the north service gate (the keypad and the guard's shift times);
  - Kenji's camera loop (four minutes), if he's still in.
- **Inside the vault**: the Crown on its plinth, and Kenji's ledger copy if that was agreed.
- **Getaway**:
  - by boat from the marina with Alex, if he's in;
  - otherwise the Dry Run route by road on the I-9.
  - Harlan as the physical threat. If Alex was promised a shot at him, that comes due here.
- **Testing**: a `chapter4` section in the automated check, like `chapters`.

**Chapter 5, *Open Water*** (the endings in `Docs/STORY.md`) comes after Chapter 4, one chapter at a time.

**Paused, waiting for the owner:**
- Stage 16, the island.
- Stage 17, performance. Downtown street-level views run ~30 fps on HIGH (GPU-bound).
- Stage 18, UI polish.
- Stage 19, final QA and summary.
