# Development Progress

Last updated: 2026-11-28 (overnight session: swim fix, Chapters 4-5, two endings). Keep this file current: completed features, work in progress, known bugs, next steps.

**Start with `Docs/HANDOFF.md`**: where everything stands, the code audit (what exists but isn't used) and
the plan for the next session.

## Roadmap status

| Stage | Description | Status |
|---|---|---|
| 1 | Campaign (title) screen polish | **Done** |
| 2 | Two-slot save selection, CONFIRM gating, loading screen, real save system | **Done** |
| 3 | City design: map layout, districts, roads, landmarks, architecture | **Done** (design); see `Docs/CITY_DESIGN.md` |
| 3b | Story bible: plot, cast, antagonist, conflict, missions, heist, endings | **Done**; see `Docs/STORY.md` |
| 4 | City assets in Blender | **Done**: all of Port Alamar (later expanded in the overhaul and Expansion 2) |
| 5 | Starting building: Quintero Pawn & Loan (exterior, interior, furniture, lighting) | **Done (first pass)** |
| 6 | Import to Unreal, streaming and optimisation | **Done for the first block** (World Partition map, LODs, culling) |
| 7 | Initial playable experience (spawn, objective box, controls, Rosa, interactions, pause menu) | **Done** |
| 8 | Two gameplay modes + storyline | **Done**: Free Roam / Storyline; **all five chapters playable, two endings** |

## Final additions (2026-11-28): the walkable vault, hair, shoes; ramps, garage, delete save

- Highway ramps rebuilt (continuous up-facing surface, climb then merge level through a barrier gap,
  turn-ins and median openings); admin garage (B); delete save on the title screen; title centred.
- The Pavilion's vault level underground (stairs, antechamber, dial-cracked vault, crown or ledger, the old
  tunnel out to the storm drain); MetaHuman hair no longer trails while driving; sneakers on the cast.
- Everything merged into `main`. Details: `Docs/HANDOFF.md`.

## The finale: Chapters 4 and 5, two endings (2026-11-28, branch `chapters-4-5`)

- **Swimming fixed**: the leg IK in `ABP_Unarmed` reaches for the `ik_foot_*` bones; the procedural clips
  never moved them, so the legs were dragged to the standing feet (straight down under a flat torso, the
  "sitting face down" look). `BuildMannequinAnims.py` keys `ik_foot_*`/`ik_hand_*` onto the real feet and
  hands in every clip. Check: `quickshots.sh people -HeistSwimOnly` (hides the opaque water).
- **Chapter 4, The Meridian Job**: *Landfall* (choose gala or gate; Kenji, Dominic, Alex) and *The Meridian
  Job* (car, gate keypad or gala with Mara, cameras, breaker, 90 s to the stairs, vault cut-away and the
  crown/ledger choice, the timed run to the marina, Alex's boat). Gala night has a storm mood (darker sun,
  cold grade) from `AHeistStoryStage`.
- **Chapter 5, Open Water**: *Undertow* (Rosa's confession and your answer, Det. Bell in Parque Delphine,
  June) and *Open Water* (crown: the buyer, the marina, the boat; ledger: the Meridian Tower, Varga, Bell).
- **Two endings** on a full-screen card (`SHeistHUD::ShowEnding`): *Open Water* and *Daylight*; each
  paragraph follows the crew, the buyer, Alex, Kenji's ledger copy and Rosa. After the card, free roam.
- New code: `HeistStoryFinale.cpp` (missions, conversations, endings), `HeistStoryStage.*` (late-story
  people and objects placed at runtime, staging, vault, storm), step branches (`OnlyIfDecision`),
  speaker-less conversations (`StartConversationWith`), the vault cut-away in the controller.
- Check: `Tools/Test/quickshots.sh finale -HeistNoTraffic` plays both roads to both endings (~5 min).

## People, crowd, swimming and car doors (2026-11-27, branch `people-overhaul`)

**2026-11-28:** natural car get-in/out, crawl leg kick, tyre handling and stability assist, black tyres on
every car. Current state and next steps: `Docs/HANDOFF.md`.

Cut from `cleanup-audit`. Details and rebuild steps: `Tools/Characters/README.md`.

- **30 real people replace the mannequins** (Microsoft Rocketbox, MIT licence, from Microsoft's GitHub, no
  login): Eli, the 11 story characters (each their own body) and 18 crowd bodies (men and women; young,
  adult and older; casual, business, street, work clothes). They are rebuilt on the mannequin skeleton, so
  `ABP_Unarmed`, crouch, swim, car seats, doors and NPC routes all work unchanged.
- **Pedestrians** (`HeistCrowd.cpp`, new): walk the sidewalks of the traffic grid, keep right, round
  corners, wait at signalled corners and cross on green, stop to look around, turn back now and then,
  step out of Eli's way and run from a car coming at them. Mocap walks/runs/idles/look-arounds/turns
  (gendered), played by a native animation instance (no Blueprint). Cap 36 (LOW) / 56 (HIGH);
  `-HeistPeds=N`, `-HeistNoPeds`.
- **Drivers** are crowd people; a driver pulled out of a car keeps their body.
- **Performance**: 4 LODs per body (about 4-7k vertices down to 0.6-1k), no shadow on the last LOD,
  shadows only within 35 m, update-rate optimisation, no pose update off screen, far walkers updated
  every third frame, spawned out of sight 35-100 m away and recycled beyond 120 m, bodies loaded in
  the background. Measured: crowd tick ~0.07 ms; city views within noise of `-HeistNoPeds`.
- **Swimming** rewritten: a real front crawl (flat body, ~30 degree roll toward the pulling arm,
  high-elbow recovery, a breath to the right each cycle, six-beat flutter kick) and treading water
  (eggbeater kick, sculling hands).
- **Getting in and out of cars** rewritten: the body stays anchored to the seat and the clip does the whole
  movement (hands to the door frame and seat, hips swivel, left leg out and down to the road, right leg
  follows, slide out ducking under the roof, stand). Getting in backs into the seat and swings the legs in.
  Separate clips for low sports cars. The old clip bent sideways because its forward lean was applied
  about the wrong axis once the body had turned.
- Check: `Tools/Test/quickshots.sh people` (lineup, crowd, pulled-out driver, get in/out, swim).
- **MetaHumans for the main cast** (Eli, June, Kenji, Dominic, Mara, Alex, Harlan): made by
  `Tools/Characters/CreateMetaHumans.py` from Epic's preset MetaHumans (face blend, body, skin, hair),
  auto-rigged and textured in Epic's cloud (owner's sign-in), built with the OPTIMIZED pipeline into
  `/Game/Characters/MetaHumans/Built`. In the game they sit over the Rocketbox body and copy its pose
  (`HeistPeople::AttachMetaHuman`); the Rocketbox body takes over beyond 35 m. Engine is now 5.8.4 (the
  Launcher installed the hotfix together with the MetaHuman content). Details and the remake steps in
  `Tools/Characters/README.md`. Hair colour and a less shiny hair shading are written into the built
  groom materials (the default shine turned dark hair grey under the game's sky). Still to do: real clothes (the wardrobe only has the default T-shirt and
  shorts), facial animation (rigs are joints-only), MetaHuman Crowd for the pavement crowd.
- `chapters` check: 41/42 on the last run. The one failure, "Sentinel: tail Harlan", is the area
  trigger after a teleport and passes on other runs. The test now waits for Eli to be out of the car
  (the realistic get-out takes 2.5 s; the old fixed 1.5 s wait broke Saltgrass). Earlier steps can
  still fail at random: the teleports use fixed waits, and the camera can be left pointing straight down
  after the tail.
- Known: the car's suspension can kick when a frame takes ~1 s (seen during screenshot captures).

## Expansion 2 status and handoff

The owner's second brief is in `Docs/EXPANSION_BRIEF.md` (admin mode, ~30 original vehicles, car theft and
driving, city polish, an interstate, traffic with lights, a second island, performance, UI). The owner thought
the project was on "Stage 2"; it was past the whole 9-stage overhaul (merged into `main` on 2026-11-27), so
this brief continues the numbering as stages 10-19, one branch each, each cut from the previous one. `main`
only with the owner's yes.

Quick checks: `Tools/Test/quickshots.sh admin[,section...]` starts straight in the city (no save slot, so
saves are untouched), runs only those sections of the automated check (`AddExpansionShots` in
`Source/Heist/HeistExpansionShots.cpp`) and prints the results. The full `rebuild.sh` run includes them too.
`rebuild.sh` now snapshots the owner's saves before the run and restores exactly those (it used to restore an
old backup, which would have lost newer progress).

| Stage | Branch | Status |
|---|---|---|
| 10 Admin mode | `stage-10-admin-mode` | **Done** (see below) |
| 11 Vehicle collection (~30, Blender) | `stage-11-vehicles` | **Done** (31 cars; see below) |
| 12 Vehicle doors, theft, driving | `stage-12-driving` | **Done** (see below) |
| 13 Traffic, traffic lights | `stage-13-traffic` | **Done** (see below) |
| 14 City polish | `stage-14-city-polish` | **Done** (see below) |
| 15 Interstate | `stage-15-interstate` | **Done** (see below) |
| Chapters 2-3 | `chapter-2-phase-two` | **Done** (see below). Contains stages 10-15 too. Not merged into `main` |
| Code cleanup | `cleanup-audit` | **Done**: unused code, meshes and overnight leftovers removed (`Docs/HANDOFF.md`). Contains everything |
| 16 Second island | - | **Parked by the owner** (2026-11-27). Layout and Blender code written but not hooked in: `Tools/City/Island.py`, `island_kit.py` |
| 17 Streaming and performance | - | Paused (owner: chapters first). Known: street-level downtown views ~30 fps (GPU) |
| 18 UI polish | - | Paused |
| 19 Integration, QA, handoff summary | - | Paused |

**New priority (owner, 2026-11-27): finish the story chapters up to the heist** - Chapter 2 *Phase Two*,
then Chapter 3 *Storm Season*. Both are **done and playable** on `chapter-2-phase-two` (they share the new
mission mechanics, so Chapter 3 rode along on the same branch instead of `chapter-3-storm-season`).
Chapter 4 (the heist) is not started: waiting for the owner.

### Chapters 2 and 3 (2026-11-27)
- Story and choices: `Docs/STORY.md` (chapter table, crew conditions, "Chapter 2 and 3 mechanics").
- New mission mechanics in `UHeistStorySubsystem` (`Update`, called every frame by the player controller):
  - **Follow** steps: an NPC walks a route (`AHeistNPC::BeginRoute`, glancing back every 9-14 s); the tail
    starts when you're 9-40 m away, fails if you're within 6 m (or in front of him and near while he looks
    back) or past 50 m for 5 s. He then walks back to the start. At the end he goes through the gate
    (`Vanish`). Harlan is always loaded (`always: True` in `BuildCity.py`) so he can't stream out mid-walk.
  - **Timed** steps (`TimeLimit`, `RetryStep`): a clock in the objective box; running out goes back.
  - **GetVehicle** steps: "Any", or "Fast" (`FastCarKmh` = 260).
  - `bSkipIfLost` steps fall out when that crew member has walked away; `FallbackGiverId`/`FallbackPlace`
    let June give a mission whose giver walked away.
  - ReachArea also completes when you're already inside the area, or it streamed in around you
    (area volumes now generate overlaps during streaming too).
  - Story objects (`bObjectiveOnly` usables, no lid needed) only prompt during their step.
- City: Mara (Hotel Alcazar), Wade Harlan and Alex (marina), a Sentinel guard (Pavilion north gate); the
  caterer's cart, the floor-plan easel, the camera cabinet and the gate keypad (`city_kit.py`); areas
  PavilionForecourt, Marina, PavilionGate, I9Deck (on the deck), Exit2.
- Test: `Tools/Test/quickshots.sh chapters` (`HeistChapterShots.cpp`) plays both chapters start to finish,
  the tail (including being spotted), a run that times out, a slow car that doesn't count, and the other
  road (threaten Mara, June stands in; Kenji gone, his step drops out). 42/42 checks pass.
- Dev: `DevJumpToChapter(N)` finishes everything before chapter N with the usual choices.

### Stage 10: admin mode (2026-11-27)
- **N** toggles it (development builds only: the key, the HUD bar and the code paths are compiled out of
  shipping builds; `AHeistPlayerController::AdminModeAvailable()`).
- Flying: no collision (through walls, roofs and the swim limit), W/S fly where the camera looks, A/D strafe,
  Space or E up, Ctrl or Q down, mouse wheel or +/- change speed (5-300 m/s, starts at 25), Shift x4. The body
  is hidden and the camera sits close behind the view point; it starts and stops in about a fifth of a second.
- Landing (N again): straight down onto the first floor or roof below, nudged to the nearest spot where Eli
  fits; over the bay he lands in the water and swims. If nothing below has streamed in yet it says so and keeps
  flying. Crouch, vault, interaction prompts and area triggers are off while flying.
- Saving while flying (F5, pause menu, save and quit) stores the landing point, never a point in mid-air.
- HUD: a small bar at the bottom (red ADMIN tag, speed in m/s and km/h, the keys). Controls panel lists N.
- Checked in game (`quickshots.sh admin`): take off inside the pawn shop through the roof, climb to 61 m,
  cruise at 95 m/s over downtown, land on Avenida Flores (walking, collision back, body visible), land over the
  bay (in water, swimming), 60 fps.

### Stage 11: the vehicle collection (2026-11-27)
- **31 original cars from 13 invented makers** (`Tools/Vehicles/VehicleCatalog.py`): Corvan, Marlowe, Halden,
  Ridgeway (USA), Hoshiro (Japan), Altenberg, Kessner (Germany), Valerian, Ardent (UK), Sorrento (Italy), Bugar
  (France), Vellmar (Sweden), Voltaire (EVs). Everyday sedans, a hatchback, crossovers, a full-size SUV and a
  luxury SUV, two pickups, a boxy off-roader, three luxury/sport sedans, sports cars, a roadster, performance
  and grand-touring coupes, three muscle cars, two EVs, four supercars (one with scissor doors, one with dihedral
  doors) and four hypercars. Category inspiration only: no real names, logos or signature styling (a horseshoe
  grille, C-shaped side line, frog-eye headlamps and Y-shaped lamps were deliberately designed out).
- **Modelled in Blender by script** (`Tools/Vehicles/vehicle_kit.py`, `BuildVehicles.py`): each body is lofted
  from its own side profile, plan, belt line, tumblehome, wheel arches with flared lips and an undercut fascia;
  sculpted fenders rise above low hoods on the supercars. Glass, pillars, sills, cladding, roofs (paint, black,
  carbon, glass) are assigned by position. Lights, grilles, intakes, vents, badges, nameplates and the licence
  plate are projected onto the curved body (BVH ray casts). Doors are cut out of the shell with a 4 mm panel gap,
  given thickness and inner door cards, a mirror and a handle, and pivot on their real hinge (conventional,
  scissor, dihedral). Full cabins: seats in the model's trim colour, dash with a screen, console, rear bench,
  headliner; a separate steering wheel. Wheels are lathed tyres with tread blocks on 16 rim styles, brake discs
  and calipers. ~20-36k triangles per body, 4 LODs. `--preview` renders every car (Workbench) for review;
  `contact_sheet.py` montages them.
- **Branding** (`MakeVehicleTextures.py`): a chrome badge per maker, a chrome script/wordmark per model, the
  Calusa County plate, grille patterns (honeycomb, mesh, bars, egg-crate, vanes), carbon weave.
- **Unreal** (`Tools/Vehicles/ImportVehicles.py`, incremental): clear-coat car paint, two-sided tinted glass and
  lit light lenses as new masters (the rest reuses the city masters); 95 material instances; 185 meshes.
- **Game side** (`HeistVehicles.h/.cpp`): the specs are compiled in (`HeistVehicleCatalog.inl`, generated);
  `AHeistVehicle` assembles a car from a model id: collision box, body, doors on hinges (eased swing, any
  style), four wheels (mirrored on the right), steering wheel, one dynamic paint material per car (palette per
  model) and brake lights that can light up. Meshes load once per model and are shared. No tick unless something
  on the car moves.
- Checked in game (`quickshots.sh vehicles`): all 31 spawned on Bayshore Drive, photographed four at a time,
  doors opened on a sedan, the scissor and dihedral supercars, a pickup, the roadster and a hypercar; 58 fps with
  all 31 in view.

### Stage 15: I-9, the Port Alamar Spur (2026-11-27)
- **An elevated interstate** along the south side of the city (`Tools/City/Interstate.py` is the one layout
  for both the meshes and the traffic lanes, `interstate_kit.py` builds it): a 1.5 km viaduct, 9 m up, three
  lanes each way with shoulders, painted lanes and edge lines, jersey barriers on both edges and the median,
  concrete piers with cap beams every 32 m (clear of the streets below), median light poles, overhead sign
  gantries with the I-9 shield and green exit signs.
- **Two interchanges** (half diamonds, ramps on retained fill with barriers, ~4.5% grade): Exit 1 Calusa Blvd
  (downtown) and Exit 2 11th St (Las Palmas). The ramps come down to signalled terminal intersections on those
  two streets, which now continue south under the viaduct. Between the exits the spur is open; beyond them it
  is closed since Hurricane Delphine: the deck runs on to end walls with ROAD CLOSED signs over the bay in the
  west and past 12th St in the east (you can drive all of it).
- **The strip under it** joins the city: surface lots between the piers (lightly used), the playable edge moved
  south of the viaduct with a fence and an invisible wall; the other side streets stay closed at Pelican St.
- **Traffic uses it**: main-line lanes, exit and entry ramps, lane drops into the last exit, merges where ramp
  traffic yields to the outer lane, the terminal signals. Cars spawn on the main line too. Cars on the deck
  ignore people and cars underneath it (height check).
- Map image: I-9 drawn in amber (closed ends dimmer) with its ramps.
- Checked in game (`quickshots.sh interstate`): 5-7 of the 26 cars on I-9 at a time, 0 red-light runs, 0
  overlaps, 0.25 ms traffic tick; a Sorrento Fiamma driven up the deck to 123 km/h in 5 s, 9.7 m up, four
  wheels on the deck; views of Exit 1, the viaduct from Pelican St, the deck with its gantry, the closed end.

### Stage 14: city polish (2026-11-27)
- **Las Palmas lots feel lived in**: every house gets a mailbox at the curb; many get flowering bougainvillea,
  an AC condenser by the wall, and behind the house a fenced back yard (new wood privacy fences on the back and
  side lines) with a shade tree (two broadleaf trees and a sea grape), a pool with a paver deck (35% of the
  deep lots) or a shed. A new house type: Mediterranean revival (arched loggia, low barrel-tile roof, chimney).
- **Streets**: worn asphalt with a network of sealed cracks and square repair patches, manholes in the lanes,
  storm drains at the curbs, green street-name blades on every corner (a sign texture per street), parking
  meters on the downtown streets with parking.
- **District identity**: Bayfront sidewalks are now brick pavers with planters and bike racks at mid-block
  (Las Palmas keeps concrete walks, lawns and chain-link); see also the house variety above.
- **Atmosphere**: the haze glows warm toward the sun (directional inscattering) and a thin second fog layer
  hugs the water.
- 6,880 placements now (was 3,916). Checked: all 38 review views of the regression tour still hold 60 fps
  (with traffic and 821 parked cars), Chapter 1, saves, side job, doors and swimming unchanged. A street-level
  view down a downtown street is GPU-bound at 18-23 ms (30 fps with vsync) - left for Stage 17.

### Stage 13: traffic, traffic lights, the new cars everywhere (2026-11-27)
- **Road network** (`UHeistTrafficSubsystem`, built at start from `HeistTrafficNet.inl`, which
  `Tools/City/MakeTrafficNet.py` writes from the city plan): 18 roads, 72 intersections, 988 lanes and paths.
  Right-hand traffic, lanes exactly where the paint is (three each way on the median boulevards, one each way
  on local streets, clear of the parking lanes), stop lines before the crosswalks, turn paths through each
  intersection (right from the outer lane, left from the inner lane, straight on), curved quarter turns.
- **Signals**: every intersection on a signalled street cycles green 13 s, yellow 3 s, all-red 1.5 s per
  direction, offset along the grid (green waves). 116 working signal assemblies (new mast-arm mesh: one per
  approach on the far right corner, heads over the lanes, separate red/amber/green lamps switched by the
  game). Other intersections are all-way stops (stop, then go in arrival order when the box is clear).
- **Drivers** (Intelligent Driver Model): a safe gap and time headway behind the car ahead, slow for turns,
  stop at the line on red, stop on yellow if they can, wait at all-way stops, give way to oncoming traffic
  before turning left, never enter a box whose exit is backed up, stop for Eli or his car (or any stolen or
  wrecked car) in their lane. Brake lights come on when they brake. Turns are picked at random.
- **Cars**: 26 at a time (`-HeistCars=N`), spawned out of sight 90-220 m away (anywhere at the start),
  removed beyond 260 m when unseen. Every car is from the new collection with a seated driver in their own
  colours. A rotating working set of 10 models is loaded in the background; every 75 s one model is swapped
  for another, and a model is only unloaded once no car uses it (traffic changes over time, memory stays flat).
- **Stealing from traffic**: a stopped car (a red light, a queue) can be opened; the car then stays put (cars
  behind queue up); pulling the driver out takes it out of traffic for good. If you walk away the driver shuts
  the door and drives on. Hitting a traffic car with your car knocks it out of traffic into a physics car.
- **Parked cars**: all 833 old parked cars (streets, lots, driveways, garage decks) are now cars of the
  collection (weighted to everyday models, a rare supercar), placed as `AHeistParkedCar`: one merged mesh and
  its paint, a collision box, culled at 150 m. Within 25 m the full drivable car is swapped in (loaded in the
  background); walk away without touching it and it swaps back.
- **Performance**: no per-car tick or physics (one subsystem tick moves every car kinematically: 0.45-0.6 ms
  for 26 cars); cars past 120 m update every third frame; past 90 m a car is drawn as its merged mesh (8 draw
  calls instead of ~38); seated drivers, turning wheels and the steering wheel only within 60 m. The car
  materials were consolidated too: flat-coloured parts share two vertex-colour materials, all lamps one
  emissive vertex-colour material, badge, nameplate and plate one texture per car (body 8 sections, was ~20).
- Checked in game (`quickshots.sh traffic`): 26 cars over 30 s at Calusa Blvd x Coral Way, signals cycling,
  **0 red-light runs, 0 overlapping cars**, 0.5 ms traffic tick, 59.5 fps; a stopped car opened, its driver
  pulled out (it leaves traffic), the stolen car driven away at 46 km/h.
- Known: no lane changes or overtaking yet; traffic cars don't react to being honked at or chased (no police,
  as asked); cars you leave are not saved.

### Stage 12: doors, car theft, driving (2026-11-27)
- **On foot** every car is usable through the existing interaction system (E, now also F): the prompt follows
  the door nearest to you. Driver's door: *Open the door* (the driver shouts), then *Pull the driver out*, or
  *Get in the <model>* when the seat is empty. Other doors: *Open the door* / *Close the door*. Nothing works on
  a moving car. Eli turns and reaches for the handle (new reach clip) before the door swings.
- **The driver** (a seated mannequin in the car's own colours, drawn only within 70 m) climbs out with the new
  get-out clip along the car's own path (turn, left leg out, right leg, push up, stand), then runs away from Eli
  along the car (`AHeistCivilian`: steers around walls, calms down after 9 s, removes itself when far and
  unseen). No police or wanted level (as asked).
- **Getting in / out**: Eli steps to the door, the get-in clip carries him into the seat, the door shuts and the
  camera eases to the chase camera; seated he holds the driving pose (a reclined one in low cars). E or F gets
  out below 12 km/h if the door has room: the door opens, the get-out clip, back on foot beside the car.
- **Driving** (`AHeistVehicle::UpdateDriving`): raycast suspension on the car's simulated collision box (four
  springs sized to the car's mass, damping, bump stops), tyres with slip-angle grip and a friction circle
  (wheelspin, slides), power-limited drive on the right wheels (FWD/RWD/AWD per model), brakes, a handbrake that
  unsticks the rear (Space), reverse to 25 km/h, speed-sensitive steering, drag that gives each car its real top
  speed, a little downforce on supercars, self-righting after a roll. Wheels turn, steer and follow the
  suspension; the steering wheel turns; brake lights glow. W/S/A/D, or the gamepad triggers and stick.
- **Camera**: a chase camera sized to the car that swings back behind it when you leave the mouse alone.
- **HUD**: the car's maker and model when you get in (bottom right), speed in km/h while driving, the driver's
  lines as subtitles, new rows in the controls panel.
- **Performance**: a car only ticks and simulates while driven or settling; once left alone and still it stops
  simulating. Seated drivers hold one pose (no animation graph) and vanish beyond 70 m.
- Also: mission/area triggers now fire while driving; saving at the wheel puts Eli on the pavement by the car
  (cars themselves are not saved yet).
- Checked in game (`quickshots.sh driving`): prompts in order (open, pull out, get in), the driver out and
  running, seated with four wheels on the ground, 0-69 km/h in 5 s (Corvan Avera, 150 kW), a lane change, 55-0
  km/h in 11.7 m (about 1 g), reverse at 18 km/h, out on foot with collision back, a Bugar Noctis 0-100 in
  3.2 s and 154 km/h after 5 s; 60 fps.
- Known: no engine or tyre sounds (the project has no audio pipeline yet); a car you leave is not saved.

## Overhaul status and handoff

The owner's full request is in `Docs/OVERHAUL_BRIEF.md` (stages 1-9). Each stage has its own branch
(`stage-1-world`, `stage-2-graphics`, ...; each starts from the previous one). Nothing is merged to `main` without
the owner. (The hourly overnight-resume task used then was deleted on 2026-11-27.) `Tools/Test/rebuild.sh [noimport|noshots|shotsonly]` runs the incremental
import, map build, HLOD build and the `-HeistShots` check in one go.

| Stage | Status |
|---|---|
| 1 World expansion | **Done (first pass)**: downtown Bayfront + Las Palmas back streets, streaming, HLOD, lighting. See below. |
| 2 Graphics settings | **Done**: LOW / HIGH presets with a HIGH warning, applied and saved. See below. |
| 3 Water, boundaries, physics, crouch | **Done**: bay all around, waves and foam, swimming, vaulting, climb-out, push fix, real crouch. See below. |
| 4 Doors | **Done**: room doors swing into their rooms, entrances swing outward (data-driven). See below. |
| 5 UI redesign | **Done (first pass)**: new palette and components on every screen. See below. |
| 6 Chapter campaign | **Done (system + Chapter 1)**: chapters, givers, decisions, crew. See below. |
| 7 Save slots and start | **Done**: start screen on Play, slot-bound saves with chapter state, F5. See below. |
| 8 Map and navigation | **Done**: minimap, full map, waypoints with street routes, NPC markers, side jobs. See below. |
| 9 Integration and QA | **Done (first pass)**: everything tested together, fixes below. |

Owner's saves: backed up to `Saved/SaveGames/Backup_2026-11-27_before_stage1_test/` before the automated
checks (which play Mission 1 in Slot A). Restore them from there if needed.

### Stage 1: world expansion (2026-11-27)
- **Size**: playable area 1.18 x 0.58 km (was 0.32 x 0.09 km), inside a 1.37 x 0.98 km built backdrop and the bay.
  60 playable blocks, 20 streets, 91 intersections. Target 2.4 x 2 km when Route 19, Seabreeze, Harbor,
  Meridian Shores and Gulf Strand are built (their land is backdrop massing now).
- **Content**: 481 new meshes and ~4,200 placements from `CityPlan.py` + `city_kit.py` + `lowrise_kit.py` via
  `BuildCity.py`: 12 downtown landmarks (Calusa Trust Tower, Varga's Meridian Tower, One Bayshore, Hotel Alcazar,
  City Hall, The Sandpiper, deco row, Sunfresh Market, Meridian Pavilion, marina, promenade, Bayfront Park),
  generated towers / condos / offices / garages / low-rise shops, ~340 Las Palmas houses in six types, garden
  apartments, Coral Way shops, a school, Calusa Gas, Parque Delphine with the hurricane memorial; streetlights,
  palms (three species), signals, stop signs, ~830 parked cars, hydrants, bins, bus stops.
- **Streaming and performance**: World Partition (128 m cells, 256 m range), ground in 128 m tiles, an instanced
  HLOD layer for buildings and ground (100 HLOD actors), LODs on everything over 1,500 triangles, distance culling
  on props, cars and houses; Nanite stays off (see TECHNICAL_DESIGN). Measured in the automated run: ~60 fps
  (the cap) at every review view on LOW, 56 fps in the shop.
- **Lighting**: cascaded shadows to 120 m plus distance-field shadows to 600 m for the towers, Gulf haze, nine
  reflection captures, the curtain-wall material (per-pane reflections, blinds, mullions).
- **Edge**: seawall (invisible wall until swimming exists), closed streets with ROAD CLOSED barriers and fences,
  backdrop buildings and Meridian Shores cranes beyond; the bay is a first-pass water plane (Stage 3 replaces it).
- **Pipeline**: incremental import (geometry hashes; 14-mesh change imports in ~1 min instead of ~50), the map
  build keeps MainMenu (it used to fail trying to recreate it), the camera tour waits for streaming.

### Stage 2: graphics presets (2026-11-27)
- Settings > Graphics: **LOW** (Optimized, default) or **HIGH** (Enhanced). HIGH asks first: "Switch to High?"
  with what it costs and whether Lumen / ray tracing will be used on this machine. Applied immediately, saved in
  GameUserSettings.ini, re-applied at launch (title screen and world). Old 0-3 quality values migrate.
- LOW: High scalability with lighter effects/foliage/GI groups, CSM 2048 x 3 cascades to 120 m, DF shadows to
  600 m, SSR quality 2, screen-space GI off.
- HIGH: Epic scalability (Lumen GI at its standard tier), Lumen global illumination and reflections (software
  tracing through distance fields), CSM 4096 x 4 cascades to 200 m, DF shadows to 1 km, contact shadows, SSR 4,
  1.6x view distance, 16x anisotropic filtering. Hardware ray tracing is used only if the project is built with it
  and the GPU supports it (`IsRayTracingEnabled()`); it is not, so it stays off.
- Measured (frame cap off, 1600x900, M4): LOW 60 fps outdoors / 56 in the shop; HIGH 38-43 fps outdoors / 27 in
  the shop. The automated check captures `HeistLow_*` / `HeistHigh_*` pairs and the Settings and warning pages.
- Known: Lumen runs without mesh cards (`r.MeshCardRepresentation=0` keeps LOW lean), so its far-field bounce
  is approximate; turning cards on is an option if HIGH should look richer at a memory cost.

### Stage 3: water, boundary, swimming, physics, crouch (2026-11-27)
- **Water all around**: Port Alamar is now a peninsula in Calusa Bay (`CityPlan.LAND`). A 24 km bay plane runs
  to the horizon (no visible edge; the haze blends it into the sky), 85 wave tiles (200 m, 3,200 triangles)
  cover every shore. `M_HeistWater`: three travelling waves move the tile vertices, matching normals plus two
  panning ripple maps, a foam line wherever water meets a seawall, piling or hull (global distance field),
  deeper green-teal looking down and sky-blue at grazing angles. New coasts get seawalls and riprap, a shore
  strip of low houses and palms; Gulf Strand (a barrier island of beach hotels) and the causeway sit on the
  western horizon.
- **Boundary**: the seawall is open (you can vault the railing and swim); invisible walls 260 m offshore are the
  swim limit. On land the edge from Stage 1 stays (closed streets, fences).
- **Swimming** (`AHeistPlayerCharacter`, `AHeistWaterBody`): water is found from four always-loaded water boxes
  (no brush volumes); in deep water the character switches to swimming and is held with head and shoulders out
  (no sinking, no walking on the bottom), 2.6 m/s (3.8 sprinting), tread-water and front-crawl animations,
  the camera rises above the surface. Swimming into a seawall, dock or deck whose top is within 1.9 m of the
  water climbs out (lifting over a railing if there is one).
- **Vaulting**: Jump in front of a waist-high railing, fence or low wall hops over it (also how you get from
  the promenade into the bay).
- **Physics fix**: the engine push (force factor 60,000 "scaled to mass" = ~60 g on any prop) is off. Props are
  now pushed by a person's strength (350 N, never faster than Eli walks), at the prop's centre of mass so it
  slides rather than flips; project-wide `MaxDepenetrationVelocity=150` stops overlap pops. Measured: a 3 kg
  box tops out at 3.3 m/s, a 60 kg crate at 0.5 m/s.
- **Crouching**: the capsule really shrinks (1.8 m -> 1.2 m), crouch idle and crouch walk animations play
  (150 cm/s), the camera eases down instead of snapping, he cannot stand under a low ceiling and stands up on
  his own once clear (C again while blocked does nothing harmful).
- **Animations**: the free mannequin pack has no crouch or swim clips, so `Tools/Anims/BuildMannequinAnims.py`
  authors them on the real skeleton (two-bone IK legs, aimed spine/arms/feet, 30 fps) into
  `/Game/Characters/Mannequins/Anims/Heist/`. They play through the existing animation blueprint's DefaultSlot
  (no Blueprint changes). They read as stylised mocap stand-ins; replace with Mixamo/MetaHuman clips later.
- **Fixed on the way**: props and planes marked "no collision" in the layouts kept the BlockAll profile when the
  map loaded (you could walk on the water and on road markings); the map build now uses the NoCollision profile.
- Automated check: crouch idle/walk, the low-ceiling test, pushing a light and a heavy box (max speeds logged),
  vault -> swim -> tread -> climb out, all passing. 74 screenshots.

### Stage 4: doors (2026-11-27)
- Every door in the layouts names a point it opens into (`opens_into`): room doors their room, entrances and the
  back exit the street/alley. The map build turns that into `AHeistDoor::OpenTowardX`; the door swings only
  that way, whoever opens it, and still stops against a player standing in its path. Doors without data keep
  the old away-from-you swing.
- Pawn shop: front double doors and the back door swing outward; the back-room, office, storage and restroom
  doors swing into their rooms. Automated check opens every door and verifies the side: 7/7.

### Stage 5: UI redesign (2026-11-27)
- **Palette** (`HeistStyle.h`): black glass, white type, turquoise (#19C7B5) for anything selected, yours or in
  progress, deep red (#A3121F) for warnings. Square boxes, no outlines. Old colour names map onto it.
- **Selection**: menu rows (pause menu, Journal), buttons (title, slots, dialogs, steppers) and slot cards turn
  white with black type when selected (mouse or keyboard), a turquoise edge slides in, and they grow a little
  with a short eased overshoot (a "pop"), 0.16 s in / 0.12 s out.
- **HUD**: a compact objective box (turquoise mission name, one white line); quotes that used to sit in the box
  are subtitles at the bottom that fade; money top right with separators ($6,400); the area name shows bottom
  right when you enter it and fades; conversations are subtitles (speaker in turquoise) with reply rows above;
  key prompts are white keycaps; MISSION PASSED sits on a black band.
- **Journal**: the act / "storyline" lines above the mission title and between mission groups are gone; each
  mission is one row with its status; mode descriptions removed.
- **Text**: shorter, in-world lines ("Start the next job from your Journal.", "No job today. Go wherever you
  like.", "Walk around and see what's changed.").
- Still to do with Stage 6: the slot-card blurb and the Journal's mission panel change with the chapter system;
  the "opens in a future build" line goes away when chapters exist.

### Stage 6: chapter campaign (2026-11-27)
- **Story** (`Docs/STORY.md`, revised): Eli lost $38,000, his savings and his father's insurance, on a Meridian
  Shores condo deposit; the sales company folded after Delphine and the money went into Varga's foundation.
  He's broke, behind on rent and wants to leave the country for good. Once a year, on gala night, the
  foundation's money sits in one vault under the Pavilion. Revealed through mail, dialogue and choices.
- **Chapters**: 1 Underwater (playable), 2 Phase Two, 3 Storm Season, 4 The Meridian Job, 5 Open Water
  (outlined; their missions exist as unbuilt entries and the game says honestly that the chapter isn't out).
- **Mission givers**: every mission has a giver NPC; talking to the giver of the next mission starts it. Only
  that one giver offers a mission; talking to a later giver first just gets a line ("Shop's busy"). J no
  longer starts missions; the Journal says who to find and where.
- **Chapter 1**: Overdue (Rosa, the shop: the mail, the letter), Ventanita (June at Café Marisol; the sales
  rep at Varga's Meridian Tower; June's offer), Unlocked (Kenji at the Fix-It Cell; a coffee run to the
  bodega; Kenji's price), Old Debts (Dominic at Taller Ruiz; Benny Salas outside the bodega; back to Dominic).
  Five new NPCs placed in the city with their own colours.
- **Decisions and crew**: choices are recorded (`Decisions`), and change who joins: June (in / contact),
  Kenji (pay $150 / promise / refuse), Dominic and Benny (pay $300 toward Dominic's debt / give Dominic up to
  Benny for $200 / lie). Money choices only appear when you can afford them. Recruits also join the existing
  heist-planning model. The Journal lists the crew as IN / MAYBE / OUT with what each one wants.
- **Chapter completion**: a CHAPTER COMPLETE band after the last mission, an autosave, the next chapter opens.
- Automated check: plays Chapter 1 end to end, including trying a later giver first (nothing starts).

### Stage 7: start flow and save slots (2026-11-27)
- **Play goes through the start screen**: the editor opens on MainMenu, and the city map sends you to the start
  screen if no save slot has been chosen (press Play on PortAlamar and you still get title -> slot -> loading).
  `-HeistSkipFront` bypasses it for quick tests (saving is off then).
- **Slots**: the existing two-slot screen and loading flow are reused. Each slot now also stores the chapter,
  completed chapters, decisions and crew (save version 3; older saves load and get the chapter from the mission
  they reached). Slot cards show the chapter and mission ("Chapter 1 · Ventanita") and the crew size.
- **Saving**: pause menu Save Game, F5 quick save anywhere you're free to move, autosave at every mission and
  chapter end; always to the slot chosen at the start.
- Automated check: saves, wipes, reloads and compares chapter, missions, step, decisions, crew and cash
  (identical), and checks the other slot's file did not change.

### Stage 8: map, navigation, side jobs (2026-11-27)
- **Map image**: `Tools/City/MakeGameMap.py` draws Port Alamar from the city data (streets with brighter
  arterials, building footprints, parks, shore, bay, the island and causeway) into a 4096 px UI texture.
- **Map data**: `AHeistMapData` (always loaded, placed by the map build) holds every NPC, area and usable
  object position and the street grid, so markers and routes work for parts of the city that haven't streamed.
- **Minimap** (bottom left): centred on Eli, turns with the camera, player arrow, markers, the waypoint and its
  route; objective and waypoint markers stay pinned to the edge when off the minimap.
- **Full map** (M): a frosted-glass panel in the middle of the screen (the game shows around it), real cursor,
  drag to pan, wheel or IN/OUT to zoom around the cursor, right-click to set or remove a waypoint, hover for
  names (markers, else the nearest named place), FIND ME, a legend that jumps to each marker, M/Esc to close.
- **Waypoints**: a route along the street grid (Dijkstra over the intersections) drawn in deep red on both maps,
  cleared on arrival.
- **Markers**: the one available main-mission giver (turquoise), mission objectives (turquoise), givers with
  missions later (hollow grey "not yet"), side-job givers (white), the waypoint (deep red).
- **Side jobs**: a separate list that runs alongside the story (one at a time, any number of givers); the
  objective box shows a SIDE JOB line. First one: Mrs. Ortega's Letter (Parque Delphine -> the Iglesia -> back,
  $60). New side jobs are data plus a conversation, no map changes needed.
- Automated check: map data loaded (27 points, 20 streets), markers (1 available giver, 2 locked, 1 side job),
  a 634 m street route to City Hall, map/minimap screenshots, the side job end to end.

### Stage 9: integration and QA (2026-11-27)
One automated run (`-game -HeistShots`, 83 screenshots) now covers, in order: title, PLAY hover, CONFIRM gating,
slot select, vault and loading, world streaming, Mission 1 (talk, lockbox, briefing, avenue), the pause menu,
settings and the HIGH warning, the Journal, the review-camera tour (46 views with fps), LOW/HIGH preset pairs,
crouch (idle, walk, low ceiling, stand up), pushing a light and a heavy box, vault -> swim -> tread -> climb out,
all seven doors, Chapter 1 end to end (including a later giver first), the chapter banner, a save/load round
trip, the side job, the map (markers, waypoint route) and the minimap, free roam and a final save.
Also run: a **new game** in an empty slot (passes end to end, starting broke at $85) and **launching the city
map directly** (redirects to the start screen).

Fixed in this pass:
- HLOD stand-ins would have used the default material in a packaged game (master materials lacked the
  instanced-static-mesh usage flag; the editor was silently patching it every launch).
- HIGH turned on film grain with no grain texture (warning every frame batch).
- The always-loaded bay plane used the full wave/foam water material; it now has a cheap far-water material
  (the shore tiles keep the full one).
- Map markers didn't draw (circle brush radius larger than the markers); "Mrs." prompts; clipped buttons.
- Earlier in the night (see the stage notes): props marked no-collision kept collision; areas didn't fire when
  they streamed in around the player; NPCs placed inside palms, piers and benches.

Measured on this machine (MacBook Air M4, fanless, 16 GB, 1600x900) at the end of ~9 hours of continuous
builds: LOW mean 51 fps over 46 views (60 in most outdoor views, 36-42 inside the pawn shop and two LP views);
HIGH 27-30 outdoors, 18 in the shop. Earlier in the night the same views measured 56-60 on LOW and 38-43 on
HIGH, so part of the drop is likely thermal throttling; re-measure on a cool machine before optimising.

## What's next (for the owner)
See `Docs/HANDOFF.md` → "Plan for the next session". In short:
1. Your call: merge `cleanup-audit` (stages 10-15, Chapters 2-3, the cleanup) into `main`; start Chapter 4.
2. Chapter 4, *The Meridian Job*: give the heist planning model a screen and feed it the Chapter 2-3 decisions,
   gala night in the storm with the 9:40 power cut, the Pavilion interior and vault, getaway by boat or by road.
3. Paused: island (16), performance (17), UI polish (18), final QA (19).
4. Overnight work: no schedules exist (the resume task was deleted 2026-11-27); only on the owner's request.

## Completed

### Front end
- Title screen: grunge logo, PLAY directly below, QUIT under it, footer (build, key hints, location),
  vignette, Enter/Esc keyboard support, hover zoom (no colour change, no gold). The vault's brass plate is
  now dark nickel.
- Save slots: two 620 x 392 cards side by side. Each shows SLOT A/B, mission, mode, area, cash, play
  time, story %, a progress bar and the last-saved date; empty slots say so. Click or Left/Right to
  select (selected card gets a bone-white frame and SELECTED tag). CONFIRM is greyed out and does
  nothing until a slot is selected; the line under it says whether it will continue or start a new game.
- Loading: after CONFIRM the vault opens, then a loading card (PORT ALAMAR, slot line, bar with %, tips).
  The world map is prefetched during the animation; in the world the same card continues and finishes
  when World Partition has streamed the cells around the player and a floor is under them.

### Save system (functional, not just UI)
- `BeginSessionInSlot`: used slot -> load it; empty slot -> new game, written to the slot immediately.
- Saves: pause menu SAVE GAME, SAVE AND QUIT, autosave at every mission end. All go to the chosen slot.
- Saved data: crew planning state + open-world state (mode, mission/step, completed missions, discovered
  places, flags/items, player position and rotation, play time, area). Versioned (v2); older
  planning-only saves still load (story starts at Mission 1, their planning data is kept).
- Continuing a game spawns Eli where he saved, frozen until the world under him has streamed in.

### World and content
- Story bible, city design (with a planning map) and technical design docs in `Docs/`.
- Quintero Pawn & Loan: Mission-revival stucco facade (curved parapet with barrel-tile coping, pilasters,
  cornice, painted sign, gooseneck sign lamps, awning, storefront with roll-down shutter housing, window
  vinyl, neon OPEN sign, mural on the east wall, downspouts, meter, roof AC units, wall pack).
- Interior: showroom (glass jewelry counters with trays/rings/watches, wall cases, register, guitar wall
  with slatwall, amps, electronics wall with TVs/speakers/consoles/laptops, tool gondolas, outboard motor,
  dive tanks, vintage dive helmet, jukebox, potted palms, posters, security domes, exit signs, drop ceiling
  with troffers), back hall, office (desk, lockbox, safe, filing cabinets, CCTV monitor, cork board with
  Tomás's photos, lamp), storage room (racks, boxes, bins, water heater), restroom, break nook.
- Street: Avenida Flores (lanes, markings, crosswalk), sidewalks with tree grates and palms, streetlights,
  bus stop, hydrant, bin, street sign, side parking lot with planter island and wheel stops, side and rear
  alleys, dumpster, cleared lots with Varga's "Meridian Shores" billboard.
- 79 unique meshes, 232 placements (~190k triangles placed), 5 master materials, ~90 material instances,
  procedural textures (no downloads, no paid assets).

### Gameplay
- Third-person Eli (Epic's free UE5 mannequin as a stand-in), walk / run / sprint, crouch, jump,
  physics-based movement and mass-scaled pushing of physics props.
- Interaction system (E) with prompts; doors that swing away from you; the lockbox opens its lid.
- Rosa Quintero (NPC guide) with branching conversations: the world, controls, missions/NEXT MISSION,
  the premise; a second briefing that points to June Lindquist and Mission 2.
- Mission 1 *Fresh Air* (4 steps) with objective box, mission-passed banner and autosave.
- Journal (J): NEXT MISSION (only when no mission is active; greyed out with the reason otherwise),
  Storyline / Free Roam switch, mission list (future titles hidden), places discovered.
- Controls panel toggled with **H** (remembered between sessions); pause menu with working Settings
  (quality, frame cap, V-Sync, sensitivity, invert Y, FOV, controls panel, FPS counter) and Controls page.
- Location discovery toasts (the shop, Avenida Flores).

## In progress / next steps

1. Café Marisol walkable interior and June Lindquist (Mission 3), or the Route 19 strip and impound lot (Mission 2).
2. Route 19 strip and the county impound for Mission 2 (*Dad's Truck*), including a drivable vehicle
   (Chaos Vehicles).
3. Replace the mannequin stand-ins with MetaHumans (Eli, Rosa), plus talking/idle animations.
4. HLOD layers and interior data layers once more than one block exists.
5. Audio: shop ambience, street traffic bed, door and footstep sounds.
6. Version control (Git + LFS): the project still has none.

## Bug hunt, polish and optimisation (2026-11-26, fifth pass)

### Bugs found and fixed
| # | Bug | Fix |
|---|---|---|
| 1 | Rosa's colour never applied: the code set "Tint"/"BaseColor", Epic's mannequin material calls it "Paint Tint", so Rosa looked identical to Eli. | Correct parameter; Rosa is burgundy, Eli charcoal. |
| 2 | Title-screen vignette texture was never generated or imported (logged "Failed to find object" every launch). | Generated, imported as a UI texture. |
| 3 | Saved field of view was not applied when the game loaded, only after changing it in Settings. | Applied when the controller possesses Eli. |
| 4 | Applying graphics settings called ApplySettings, which also re-applied the saved resolution and window mode (could override -windowed or the player's display choice). | Uses ApplyNonResolutionSettings. |
| 5 | Gamepad look speed depended on frame rate (stick value added once per frame). | Separate pad action, scaled by frame time. |
| 6 | Doors swung straight through the player when they stood in the way. | The leaf stops against the player and keeps trying. |
| 7 | "Step outside onto Avenida Flores" only counted the 44 m in front of the shop; leaving by the back door and reaching the avenue elsewhere did not finish the mission. | The trigger covers the whole avenue. |
| 8 | Toast messages ("Dad's things", "New place") wrapped into a narrow column. | Fixed-width toast. |
| 9 | Dialogue hint glyph "▸" rendered as an empty box (missing in the font). | Removed. |
| 10 | Conversation topics stayed in the reply list after being asked. | Asked topics drop off; the leave option always stays. |
| 11 | Journal showed place ids spelled out ("Quintero Pawn") instead of their names. | Real names are saved with each discovery (older saves fall back). |
| 12 | Film grain was enabled without a grain texture (log warning every frame batch). | Removed. |
| 13 | Exterior review shots were overexposed and interiors too dark right after a door: eye adaptation from sun to shade took several seconds. | Faster adaptation; review shots wait for it. |
| 14 | A physics trash bin spawned on the curb edge, tipped and rolled into the road. | All bins moved clear of the curb. |
| 15 | Business signs on the new street tiled like wallpaper (UVs projected in metres). | Sign, mural, graffiti and fence slots keep their own UVs. |
| 16 | Several wall props faced the wall (cork board, posters, TVs, safe, ...); see the second pass. | Fixed; orientation rule documented. |

### Optimisation
- Interaction search scanned every actor in the world every frame (about 1,000 now); it now scans a
  registry of interactable actors only (`UHeistInteractionSubsystem`).
- Lumen mesh cards are no longer built or kept (`r.MeshCardRepresentation=0`); Lumen is off anyway.
- NPC movement components no longer tick while they stand still.
- Measured from a background shell: about 60 fps (the default 60 fps cap) in the shop, about 41-45 fps
  in the review camera tour of the street.

### Gameplay and text
- Removed the walk-slowly key (Ctrl) and its controls entry.
- Every player-facing line rewritten to stay in the world: objectives are short ("Say hello to Rosa."),
  the help line under them is what someone actually says ("Rosa: \"Hey, kid. Come on back and take a look
  at that lockbox. Office, end of the hall.\""), Rosa teaches the basics in her own words instead of
  "TIP" boxes, pickups read like the moment ("His dive watch, stopped at 4:12..."), loading tips are
  overheard radio and street talk, and Free Roam is "Off the clock".
- Automated test now plays Mission 1 end to end on a fresh slot (talk, lockbox, briefing, avenue),
  checks cash and items, NEXT MISSION gating, Free Roam, the Journal and a final save; a second run
  verifies continuing that slot puts Eli back where he was.

## Las Palmas detail pass (2026-11-26, fourth pass)

- Side walls that face a street or open lot now carry detail: four murals (three new: "Las Palmas no se
  vende" aimed at Varga's buyouts, a Calusa County sea turtle, "Delphine couldn't drown us"), graffiti
  tags, through-wall AC units, downspouts, electric meters and conduit.
- Back walls: steel service doors on concrete stoops, louvred vents; two-storey buildings get exterior
  concrete stairs with solid stucco side walls up to the flats (no thin railings).
- Window AC units on upper floors; roof clutter (vent stacks, hatches, satellite dishes).
- The cleared lots across from the pawn shop are fenced (chain-link, gate gap) with Varga
  "No Trespassing · Meridian Shores Phase II" signs; graffiti on the storm-damaged building's boards.
- Sea-grape hedges and croton planters in front of the apartments, the tax office, the bakery, the
  botánica and the church; dumpsters behind half the shops.
- All six street ends have concrete barriers with "ROAD CLOSED · FLOOD REPAIR" signs, an honest edge
  for the playable area that fits the post-hurricane story.
- Faster eye adaptation from sunlight to interiors (about half a second instead of a few seconds).
- Power lines and utility poles were left out on purpose (thin wire details).
- Check: full flow passes; 113 meshes, about 400 placements; 8 cells stream in about 1.2 s; about 42-45 fps.

## Las Palmas street + interior shading (2026-11-26, third pass)

- Interior shading fixed: `AHeistInteriorVolume` fades the sky light to 6 % while the camera is inside
  the shop (sky light leaking through coarse distance fields caused the blue, blotchy back rooms).
  Interiors are now lit by their own lamps and sunlight through the windows.
- Avenida Flores through Las Palmas: about 320 m of street (x -160 to +160 around the shop) with 8th and
  9th Streets, crosswalks, stop bars, stop signs (STOP / PARE), centre and parking lines, palms,
  streetlights, bins, news boxes, hydrants, a second bus stop.
- 19 buildings generated from data (`Tools/City/LasPalmasData.py`) by one generator: storefront, office,
  door, window, arcade arch, garage, boarded and ventanita bays; flat, Mission, stepped, tile-visor,
  storm-broken and church parapets; one or two floors with Bahama shutters and balconies; awnings;
  lit shallow interiors behind shop glass; hurricane tarp and sandbags; barber pole, tire stacks,
  café tables with umbrellas. 19 painted business signs.
- 7 new discoverable places (Mercado Flores, Botánica Yemayá, Fix-It Cell, Bodega La Esquina,
  Panadería La Gaviota, Café Marisol, Iglesia de la Caridad).
- Ground split into four 80 m chunks; the map now streams 8 World Partition cells (ready in ~1.3 s).
  108 meshes, 361 placements; ~44 fps measured from a background shell.

## Visual fixes (2026-11-26, second pass)

- Palms rebuilt: 18 arched, V-folded fronds per tree in three tiers, a new leaflet texture with clear
  gaps, and alpha-coverage-preserving mips, so they no longer look like solid green stars.
- 15 wall-mounted or wall-facing props were turned the wrong way (cork board, posters, amps, electronics
  shelving and TVs, safe, filing cabinets, toilet, kitchenette, fridge, water cooler, jukebox, meter,
  bus bench, billboard). The orientation rule is now documented in `BuildPawnShop.py`.
- Every image card (signs, posters, screens, mural) now sits 4 mm off its backing so it cannot flicker.
- Interior lighting: fluorescent panels, LEDs, exit signs, neon and screens are bright enough to read
  as lit; streetlights are off in daylight; the white-balance grade was inverted (lower = bluer in
  Unreal) and is now warm; a new `AHeistInteriorVolume` cuts sky light inside the shop.
- Old saves with the broken "b 25" date now show "Saved by an earlier build".
- Automated check after the fixes: full flow passes, ~51-60 fps from a background shell.

## Verified (automated `-HeistShots` run, 2026-11-26)

PLAY hover and click; CONFIRM greyed out before selecting (enabled=0) and active after (enabled=1);
Slot A continued; world streamed and ready in 1.2-1.6 s; a continued save restored Eli's saved position;
Rosa's prompt, conversation, reply list and objective advance (step 0 -> 1); pause-menu save to Slot A
succeeded; Journal opens; 9 review camera views captured; average 28.8 fps from a background shell.

## Known issues / limitations

Added 2026-11-27:
- Chapters 2-5 are outlined, not built; after Chapter 1 the game says the next chapter isn't out yet.
- Crouch and swim animations are procedural stand-ins on the mannequin skeleton; climbing out and vaulting
  move the character without a dedicated animation.
- The water is opaque (no underwater view, no diving); swimming keeps you at the surface by design.
- Cars are parked props; there is no traffic or pedestrians yet. Only the pawn shop is enterable.
- HIGH uses Lumen without mesh cards (lean on memory, approximate far bounce).
- HLOD stand-ins are instanced copies at their lowest LOD (merged/simplified HLOD layers need material
  baking, which this Mac can't do headless).

Older notes:

Still open after the fifth-pass bug hunt:
- In editor (-game) runs, a character can briefly render in the default white material until its
  tinted material finishes compiling; packaged builds compile shaders ahead of time.
- World Partition created two HLOD layer assets whose builder classes are not loaded in -game runs
  (two "Unable to load HLODBuilder..." warnings). Harmless until HLODs are built.
- Only one door leaf of the storefront double door opens per press (each leaf is its own door).
- Area names in the HUD keep the last place entered until another named area is reached.
- Interaction prompts (Talk to Rosa, Open front door) and the controls panel still name keys; that is
  deliberate, but everything else speaks in character.

- Engine "Preparing shaders / distance fields" text shows on the loading screen in editor (-game) runs
  only; it is not present in packaged builds.
- Fixed this session: a background pre-load of the world map made Unreal refuse to open it, which looped
  the game back to the menu. The pre-load was removed and the automated check now runs once per launch.

- Characters are Epic's mannequin (Rosa is tinted). Not final art; MetaHuman is the planned replacement.
- Missions 2-15 are outlined but not built: the Journal shows NEXT MISSION greyed out with the reason
  ("needs the Port Alamar city build").
- The playable area ends at invisible walls around Avenida Flores (x -160..160 m, y -52..36 m around the
  shop) until the rest of the city exists.
- Las Palmas buildings are exterior shells with lit shallow interiors behind the glass; they cannot be
  entered yet.
- Streets are empty: no traffic or pedestrians yet.
- Nanite is off project-wide (see `Docs/TECHNICAL_DESIGN.md`); classic LODs are used.
- `-HeistShots` plays Mission 1 and saves into the slot it uses (A by default). Your pre-open-world saves
  were backed up to `Saved/SaveGames/Backup_2026-11-26_before_openworld/`.
- From Claude's background shell the game renders at a few fps; frame-rate numbers from those runs are
  not representative. Measure with the in-game FPS counter (Settings > Show frame rate).
