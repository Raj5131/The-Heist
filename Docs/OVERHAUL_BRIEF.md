# The Heist: overhaul brief (from the project owner, 2026-11-26)

This is the owner's request for the current expansion, kept in the repo so any work session can pick it up.
Progress against it lives in `DEVELOPMENT_PROGRESS.md` (see "Overhaul status and handoff").

## How to work

- Work directly on the project (Unreal Engine 5.8, C++, macOS, Apple M4 16 GB). Implement, don't explain.
- Read `DEVELOPMENT_PROGRESS.md`, `README.md` and `Docs/` first. Build on existing systems; no rewrites of working
  systems, no duplicate systems. Use Blender for custom models (scripted pipeline in `Tools/City/`).
- Stages in order. For each: inspect, plan, implement, test, optimise, update `DEVELOPMENT_PROGRESS.md`, commit.
- One git branch per stage (`stage-N-<name>`), commit at working milestones, merge to `main` after testing.
  The remote is a private GitHub repo (`origin`); binary assets go through Git LFS (`.gitattributes`).
- A feature is not done because its UI exists: the underlying functionality must work. Performance matters
  throughout. UI text must read as human-written game text, not AI-generated.

## Stages

1. **World expansion.** A much larger (not GTA-sized) fictional downtown Florida city (Miami-inspired): high-rises,
   offices, apartments, hotels, roads, intersections, sidewalks, parking, alleys, smaller buildings, real
   architectural detail and variation, inhabited details. Streaming: World Partition, HLOD, LODs, distance culling,
   Nanite only where appropriate; interiors should not render from outside. Better lighting and shadows without
   expensive features.
2. **Graphics settings.** Two presets that really change rendering. LOW (current look plus the new lighting,
   performance first). HIGH (better lighting, shadows, reflections, detail; ray tracing only if the project and
   hardware support it) with a warning that it needs stronger hardware. Apply and save.
3. **Water, boundaries, physics.** Water around the city edges with waves and reflections, no visible skybox edge,
   a believable boundary. Swimming (enter/exit deep water, animation, directional movement, no walking on the sea
   floor). Fix props launching when walked into. Fix crouch (capsule, animation, speed, camera, no standing up
   under low ceilings).
4. **Doors.** Interior doors swing into their rooms, building entrances swing outward; consistent hinges. Modify the
   existing door system.
5. **UI redesign.** GTA V / VI level of polish (not copied assets). Palette: black, white, turquoise, deep red.
   Concise human text, clean text boxes, selected item slightly enlarged with a subtle pop, smooth transitions.
   Remove the storyline text above each mission box.
6. **Chapter campaign.** Replace the J-key next-mission flow with 4-6 chapters of several missions each (build the
   system, then chapters one at a time). Story: the protagonist is unhappy, broke, was scammed, wants to leave the
   country for a better life; the heist is his way out. Reveal through dialogue and play, not text dumps. Decisions
   with consequences, including which crew members can be recruited (extensible).
7. **Save slots and start.** Pressing Play in the editor must go through the existing start/loading screen (reuse it).
   Pick a save slot first; each slot keeps chapter, missions, current mission, decisions, recruits, quest progress.
   Save any time to the chosen slot; slots never overwrite each other.
8. **Map and navigation.** Minimap (roads, simple building outlines, player, mission markers, quest NPCs,
   waypoints) and an expandable map in the middle of the screen (not full screen, translucent glass look) with a
   working cursor, pan, zoom, waypoints, mission and NPC locations. NPC markers: available vs locked. Only one main
   mission giver available at a time, in order; side-quest NPCs can coexist. Extensible quest system.
9. **Integration and QA.** Test everything together (startup, slots, chapters, NPCs, map, movement, crouch, swim,
   doors, physics, graphics presets, streaming, lighting, performance); fix broken references and errors.

Priority if a dependency needs it: world, then physics/movement/swimming/doors, graphics, UI, chapters, saves, map, QA.
