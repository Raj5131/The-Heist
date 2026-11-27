# Development Progress

Last updated: 2026-11-26. Keep this file current: completed features, work in progress, known bugs, next steps.

## Roadmap status

| Stage | Description | Status |
|---|---|---|
| 1 | Campaign (title) screen polish | **Done** |
| 2 | Two-slot save selection, CONFIRM gating, loading screen, real save system | **Done** |
| 3 | City design: map layout, districts, roads, landmarks, architecture | **Done** (design); see `Docs/CITY_DESIGN.md` |
| 3b | Story bible: plot, cast, antagonist, conflict, missions, heist, endings | **Done**; see `Docs/STORY.md` |
| 4 | City assets in Blender | **In progress**: the pawn shop block + 320 m of Avenida Flores (19 buildings, 2 cross streets) |
| 5 | Starting building: Quintero Pawn & Loan (exterior, interior, furniture, lighting) | **Done (first pass)** |
| 6 | Import to Unreal, streaming and optimisation | **Done for the first block** (World Partition map, LODs, culling) |
| 7 | Initial playable experience (spawn, objective box, controls, Rosa, interactions, pause menu) | **Done** |
| 8 | Two gameplay modes + storyline | **Started**: Free Roam / Storyline switch, NEXT MISSION, Mission 1 playable; missions 2-15 outlined |

## Overhaul status and handoff

The owner's full request is in `Docs/OVERHAUL_BRIEF.md` (stages 1-9). Work happens on branch `stage-1-world`
(stage branches are merged to `main` only with the owner). An hourly scheduled task resumes the work if a session
stops (it checks `Saved/Agent/heartbeat`; create `Saved/Agent/STOP` to stop it).

**Stage 1 (world expansion): in progress.**
- Done: `Tools/City/CityPlan.py` (street grid, 112 blocks, recipes), `city_kit.py` (towers, condos, offices, deco and
  MiMo hotels, City Hall, Hotel Alcazar, Meridian Pavilion, garages, supermarket, gas station, houses, cars, palms,
  signals, props), `lowrise_kit.py` (shared with Las Palmas; LP output verified identical), `BuildCity.py`
  (481 meshes, 4177 placements, ground in 128 m tiles, markings, furniture, parked cars, edge barriers/fences/
  blockers, water and far-land planes, review cameras), new textures (pavers, 29 signs, screens, memorial plaque,
  water), `M_HeistCurtainWall` + `M_HeistWater` + ~110 new material instances in `ImportCityAssets.py`,
  `BuildPortAlamar.py` (merges three layouts into the city frame, HLOD layer for buildings/ground, DF shadows, fog,
  reflection captures), `-HeistShots` camera tour waits for streaming and logs fps per view.
- Next: (1) finish/verify the mesh import (`Saved/Logs/ImportCity.txt`, look for `HEIST_CITY IMPORT_DONE`);
  (2) compile C++ (HeistWorldGameMode.cpp changed); (3) run BuildPortAlamar.py; (4) build HLODs with the
  WorldPartitionHLODsBuilder commandlet (README step 5); (5) run `-game -HeistShots` (back up Saved/SaveGames
  first), review the `HeistView_2x_*` screenshots in Saved/Screenshots/MacEditor/ and fix what looks wrong
  (UV/orientation of new typologies, floating or buried props, z-fighting, material look, edge views); (6) record
  fps; (7) commit, push, move to Stage 2 (graphics presets: `HeistSettings` already applies a quality level).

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
