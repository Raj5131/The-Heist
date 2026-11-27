# The Heist: expansion brief 2 (from the project owner, 2026-11-27)

The owner's second large request, kept in the repo so any work session can pick it up. It follows the
overhaul in `Docs/OVERHAUL_BRIEF.md` (stages 1-9, done and merged into `main` on 2026-11-27).
Progress against it lives in `DEVELOPMENT_PROGRESS.md` ("Expansion 2 status and handoff").

## How to work

- Work directly in the project (UE 5.8, C++, macOS, M4 16 GB). Implement, don't explain. Blender for models,
  the scripted pipeline in `Tools/`. Use whatever tools give the best result.
- Inspect the project first; preserve everything that works; reuse and extend existing systems, never
  duplicate them. No placeholder models where proper ones are needed; nothing that only *looks* functional.
- Work in stages, finish and test each one (in the real game) before moving on; fix bugs before proceeding.
  If something is too big for one pass, build a polished, functional foundation first.
- The owner thought the project was "on Stage 2"; it is actually past the 9-stage overhaul. This brief is
  numbered on from it as stages 10-19 (branch per stage, each from the previous one; `main` only with the
  owner's yes).
- **Performance is extremely important**: no big fps drops, stutter or freezes. 30 vehicle models does not
  mean 30 loaded and simulated at once.

## Requests

1. **Temporary Admin mode** (dev only, removable before release): toggle with a key; fly freely anywhere,
   adjustable speed, up/down, no walking physics or collision; seamless in and out without breaking anything.
2. **~30 vehicles** modelled in Blender, inspired by real categories: everyday sedans, luxury sedans, sports
   cars, supercars, hypercars (a good number of super/hypercars), SUVs, pickups, muscle cars, EVs,
   performance coupes. **Original fictional manufacturers, model names, logos and badges** (e.g. "Bugar");
   broad category inspiration only, no copies of branded models or trademarked styling. Each: detailed
   exterior, real proportions, proper wheels/tyres, head- and taillights, windows and interior, working doors,
   proper materials, a distinct personality (not 30 variations of one body).
3. **Interactable vehicles and theft**: walk up to a car (e.g. stopped at a light), use its door, open it,
   deal with the driver, the driver gets out with a believable animation, Eli gets in and drives. Doors
   independently interactable, NPC occupants, enter/exit, clean control hand-over between walking and
   driving, works for every model, UI prompts. **No police or wanted system.**
4. **Improve the existing map** (not bigger): building design and variety, road textures, sidewalks, street
   furniture, streetlights, markings, intersections, landscaping, details, lighting, atmosphere. Modern,
   professional; each area with its own identity.
5. **Interstate**: multi-lane highway with on/off ramps, markings, barriers and guardrails, signage,
   connected naturally to the street network, usable by AI traffic, a faster way across the city.
6. **Traffic and traffic lights**: all traffic uses the new vehicle collection, varied types across the city,
   working lights at intersections that cars obey (stop on red, pull away on green), lane following,
   collision avoidance, traffic on the interstate too. A living city, not random driving.
7. **Second island**: separate, surrounded by water, a noticeable distance from the mainland, about the size
   of the original starting map (~9 blocks), its own roads, buildings and details, a slightly different
   identity. **No land link, no bridge, no boats yet** (boats come later; Admin mode reaches it for now).
8. **Performance**: world streaming (only load what is needed); vehicles not all simulated, distant AI
   reduced or suspended, smooth reactivation, minimal physics; LODs for vehicles and buildings, Nanite only
   where it helps, lean textures/materials/lighting; cap active traffic, distance-based AI updates, no
   endless accumulation; profile throughout, avoid ticks, efficient collision, optimise before import.
9. **UI**: cleaner, more modern prompts, vehicle interaction indicators, HUD, typography, icons, menus;
   uncluttered, in the spirit of a modern interactive open-world map. Not much to change.
10. **Order** (adjustable): inspect, admin mode, vehicles, interaction/theft, map polish, interstate,
    traffic + lights, island, streaming/performance, polish and test.
11. **Final testing and handoff**: test admin mode, every vehicle, enter/exit, doors, NPC interactions,
    lights, traffic on streets and interstate, both islands, streaming, performance in different areas, and
    that existing gameplay still works. Then a summary: what was implemented, systems modified, new assets,
    stages completed, what remains, known bugs/limitations, performance work, and the next roadmap stage.
