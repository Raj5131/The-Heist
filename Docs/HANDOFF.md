# Handoff (2026-11-28, overnight session)

Read this first, then `DEVELOPMENT_PROGRESS.md` only for detail. Delete this file once it has been acted on.

## Where things are
- Branch **`chapters-4-5`** (cut from `people-overhaul`), pushed. Chain:
  `main` ← … ← `cleanup-audit` ← `people-overhaul` ← `chapters-4-5`. **Nothing of this is on `main`**;
  merge only with the owner's yes.
- Engine UE 5.8.4. Rebuild: `"/Users/Shared/Epic Games/UE_5.8/Engine/Build/BatchFiles/Mac/Build.sh" HeistEditor Mac Development -Project="$PWD/Heist.uproject"`
- Checks: `Tools/Test/quickshots.sh <sections> [-HeistNoTraffic -HeistNoParked]`. Sections: admin, vehicles,
  driving, interstate, traffic, city, people, chapters, **finale** (new). A comma list now really runs every
  section (it used to stop at the first comma). `people -HeistSwimOnly` = just swimming, water hidden.
- `Docs/OVERNIGHT.md` is the overnight log (what ran when); can be deleted after reading.

## Final additions (branch `final-heist`, merged into `main` with the owner's go-ahead)
- **The vault level** (`Tools/City/vault_kit.py`): built underground 40 m below the Pavilion forecourt. A
  service-stair head-house on the forecourt (fade) puts Eli at the top of 25 real steps; corridor, the
  antechamber (guard post, the round vault door), the vault (gold racks, deposit boxes, the Delphine Crown
  on its plinth, Varga's ledger in the archive), then the old service tunnel south to the storm-drain stairs,
  which come up on the promenade (fade). Lamps, the door, bars, crown and ledger are placed by
  `AHeistStoryStage::RefreshVaultLevel`; the door swings when the dial is cracked, the bars lift after the loot.
- **The Meridian Job** steps 8-10 now: get down and crack the vault (90 s, dial mini-game: press E as the
  needle crosses the notch, three tumblers), take the crown or the ledger (the choice), out through the
  tunnel (120 s); then the car run as before. The old vault cut-away is no longer used.
- **Hair** no longer trails at speed: MetaHuman grooms have strand simulation off and update after physics.
- **Shoes** on every MetaHuman (sneaker mesh on the foot bones, sized from each body's own feet).
- Checks: `quickshots.sh finale` (walks the stairs, cracks, takes the loot, the tunnel, both endings),
  `quickshots.sh garage` (includes a hair close-up at ~100 km/h).

## Play-test fixes (branch `playtest-fixes`, cut from `chapters-4-5`)
- **Highway ramps**: the ramp surface faced down, so physics only met the seams between pieces (walls),
  and ramps reached the deck 0.5 m low into its edge barrier. Now one continuous upward-facing strip,
  ~7% climb (9% max), level before it slides onto the deck through a gap in the barrier; turn-ins from the
  cross streets (kerb cut, sloped apron, arrows), Calusa Blvd's median opened at both ramps, street lights
  moved off the ramps (`Interstate.py`, `interstate_kit.py`, `BuildCity.py`). Check: `quickshots.sh ramps`
  drives a real car up all four ramps (all pass, with and without traffic).
- **Admin garage**: B (dev builds) opens every car by class; pick one and it's parked in front of you (lands
  you by its door if flying). Check: `quickshots.sh garage`.
- **Delete save**: DELETE SAVE on the slots page (or Del) asks first, then deletes. Check:
  `Tools/Test/quicktitle.sh` (title only; `-HeistDeleteSlotB` deletes Slot B and the script puts it back).
- Title page centred. Owner's Slot A save never touched (backup in `Saved/SaveGames/Backup_2026-11-28_playtest`).

## Done this session
- **Swimming fixed.** The body lay flat but the legs hung straight down ("sitting, face down"): the
  animation blueprint's leg IK pulls the feet to the `ik_foot_*` bones, which our procedural clips never
  moved. `Tools/Anims/BuildMannequinAnims.py` now keys `ik_foot_*`/`ik_hand_*` onto the real feet/hands in
  every clip (crawl, tread water, crouch, car seats). Checked: flat crawl with trailing kick, treading with
  leg circles; car get-in/out unchanged.
- **Chapter 4, The Meridian Job**: *Landfall* (gala or gate approach; Kenji, Dominic, Alex) and *The Meridian
  Job* (gala night in the storm: car, keypad or Mara at the gala, cameras, breaker, 90 seconds to the
  stairs, the vault cut-away with the **crown or ledger** choice, the timed run, Alex's boat).
- **Chapter 5, Open Water**: *Undertow* (Rosa's confession: forgive or cut her off; Det. Bell in Parque
  Delphine; June) and *Open Water* (crown: the buyer, the marina, the boat; ledger: Varga led out of the
  Meridian Tower, Bell).
- **Two endings**, full-screen card after the last mission, then free roam: **Open Water** (crown) and
  **Daylight** (ledger). Each paragraph follows the player's crew and choices.
- Code: `HeistStoryFinale.cpp`, `HeistStoryStage.*` (new people/objects placed at runtime, no city rebuild),
  `HeistFinaleShots.cpp`, step branches `OnlyIfDecision`, `StartConversationWith`, vault cut-away in the
  controller, ending card in `SHeistHUD`. Story bible updated (`Docs/STORY.md`).

## Verified
- `quickshots.sh finale`: both roads to both endings, every step, with screenshots (`HeistCh4_*`, `HeistCh5_*`).
- `quickshots.sh chapters`: all checks pass (the old flaky marina check now waits on the dock, not its edge).
- Full regression across all 9 sections: 74 checks ok; the finale's second road then failed only because
  the test car's door was blocked at the gate (fixed in the test; finale re-run 40/40 with traffic on).
- Pre-existing, not from this work: in the full run some cars can't be exited where the test parks them
  (`people exit started=0`, traffic "still in traffic after the pull-out=0"); worth a look in play.

## Not checked / open (owner's eyes)
- **Play it with the keyboard**: Chapters 4-5 were driven by the automated check (it walks the stairs, the
  rest is teleports and no real driving of the escape run). The dial's speed and notch size are untuned.
- The vault level is lit by red emergency lamps and gold vault lights; tune brightness in play if needed.
- Shoes are one rigid sneaker (they don't bend at the toes); MetaHuman wardrobe is still one garment. Timers: 60 s back to a car, 90 s to the I-9, 60 s to Exit 2, 150 s to the marina.
- The vault cut-away reuses the start-screen vault (door opening, then the choice). It is bright and gold
  once the door opens; there is no walkable vault interior.
- New people (Bell, Varga, Calloway) are Rocketbox bodies, no MetaHumans. Varga wears the party outfit.
- No rain effect on gala night: the storm is a darker sun and a cold colour grade.
- Parked from the expansion brief: the island (stage 16), performance pass (17), polish/test (18-19).

## Next
Owner play-test of Chapters 4-5 and the swim; then merging the chain into `main` (owner's yes), or the
parked island/performance stages.
