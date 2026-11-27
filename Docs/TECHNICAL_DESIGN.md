# Technical Design

Unreal Engine 5.8, C++ only for game code (no Blueprint logic; Epic's free mannequin animation
blueprint is the one exception). Target machine: Apple Silicon Mac, 16 GB RAM.

## Game flow and code map

```
MainMenu map (AHeistGameMode)                       PortAlamar map (AHeistWorldGameMode)
  3D vault + SHeistStartScreen                         AHeistPlayerCharacter  (Eli, CharacterMovement physics)
   Title: logo, PLAY, QUIT                             AHeistPlayerController (Enhanced Input built in code,
   Slots: two large cards, CONFIRM greyed                                      interaction, conversations, menus)
          until a slot is selected                     SHeistHUD      objective box, controls (H), prompt,
   Loading: vault opens, loading card                                 dialogue, toasts, loading cover
      -> prefetch PortAlamar package                   SHeistPauseMenu (Esc) / SHeistJournal (J)
      -> OpenLevel(PortAlamar, game=World)             AHeistNPC, AHeistDoor, AHeistUsableActor, AHeistAreaVolume
```

| File | Responsibility |
|---|---|
| `HeistCampaignSubsystem` | Active save slot, save/load of everything, the crew planning model (trust, heat, plan, decisions, betrayal) |
| `HeistStorySubsystem` | Storyline / Free Roam mode, missions and steps, flags, discoveries, NPC conversations |
| `HeistSaveGame` | Versioned save object (v2 = open world; v0 = old planning-only saves, still readable) |
| `HeistSettings` | Player settings in GameUserSettings.ini (quality, frame cap, vsync, sensitivity, invert, FOV, panels) |
| `HeistDevShots.h` | `-HeistShots` automated visual check (state-driven, not timer-driven) |

### Save system

- Two slots (`HeistCampaignSlot0/1.sav`). Picking a slot calls `BeginSessionInSlot`: an existing save is
  loaded, an empty slot starts a new game and is written immediately, so the slot is claimed.
- Every later save goes to that slot: pause menu SAVE GAME, SAVE AND QUIT, and an autosave whenever a
  mission ends.
- A save holds the planning state plus `FHeistWorldState`: mode, mission index/step, completed missions,
  discovered places, flags (items collected, conversations had), player position/rotation, play time,
  area name. The slot cards read mission title, mode, area, cash, play time, story % and the date.
- On load the player is put back where they saved; movement stays frozen until World Partition reports
  the cells around that point are streamed in and a floor trace hits.

## Content pipeline (Blender -> Unreal, all scripted and repeatable)

```
python3 Tools/City/MakeCityTextures.py      tileable PBR sets + signage -> ArtSource/City/Textures
Blender -b --python Tools/City/BuildPawnShop.py
                                            79 meshes -> ArtSource/City/Meshes/*.glb
                                            layout   -> ArtSource/City/PawnShopLayout.json
                                            editable -> ArtSource/City/PawnShop.blend
UnrealEditor-Cmd ... Tools/City/ImportCityAssets.py   textures, masters, MIs, meshes, LODs, collision
UnrealEditor-Cmd ... Tools/City/BuildPortAlamar.py    MainMenu + PortAlamar (World Partition) maps
```

Asset rules (enforced by `Tools/City/blender_kit.py`):
- Metres in Blender, centimetres in Unreal, Z up, pivot at the natural base of each object.
- Real bevels on hard edges; smooth shading with sharp edges above 50 degrees.
- UVs in metres by box projection, so one 1024 tileable texture set covers any surface at a consistent
  texel density; graphics (signs, posters, screens) keep explicit 0-1 UVs.
- Material slots are named after the Unreal material instance (`Stucco_Cream` -> `MI_Stucco_Cream`).
- Reuse: each unique mesh is exported once and placed many times (232 placements from 79 meshes).

Materials: five masters (`M_HeistSurface`, `M_HeistGraphic`, `M_HeistGraphicMasked`, `M_HeistGlass`,
`M_HeistEmissive`) and about 90 instances. The surface master adds a world-space macro variation so
repeating tiles do not read as a grid.

## Performance and optimisation

| Technique | Status | Notes |
|---|---|---|
| **World Partition** (streaming) | On | PortAlamar is a partitioned map; actors are one file each and stream by grid cell around the player. |
| **Loading screen tied to streaming** | On | The bar follows real cell streaming; the player is frozen until the floor exists. |
| **LOD** | On | 3 LODs (100 / 45 / 18 %) on every mesh over 1500 triangles. |
| **Draw-distance culling** | On | Small props vanish beyond 25 m, medium beyond 50 m, large beyond 120 m. Interior lights fade out beyond 45 m. |
| **Occlusion culling** | On | Unreal's hardware occlusion queries are on by default; the closed interior hides most props from the street. |
| **Texture optimisation** | On | Tileable 1024 sets (BC1/BC5/BC7), mips, texture streaming; graphics capped at 2048. |
| **Efficient lighting** | On | Fully dynamic, no baking. Only a handful of lights cast shadows; cascaded shadow maps instead of virtual shadow maps; no Lumen. Distance-field ambient occlusion for sky occlusion indoors. |
| **Nanite** | Off on purpose | On this Mac Unreal renders the coarse Nanite fallback mesh (the vault's round parts went polygonal). Classic LODs are used instead. Revisit on hardware where Nanite renders natively. |
| **HLOD** | Next | Needs more than one block to be worthwhile; planned with the Las Palmas kit. |
| **Data layers for interiors** | Next | Interiors will load only near their doors once there are several. |

## Physics

Chaos physics with real masses: Eli is 80 kg; cardboard boxes 3-9 kg, dive tanks 14 kg, the office chair
12 kg, the street bin 12 kg. Eli pushes simulated props with a force scaled by mass. Doors swing on a
hinge away from whoever opens them. Physics substepping is on for stable stacking and contacts.

## Free tools that genuinely help (no paid software)

| Tool | Use |
|---|---|
| **Blender** (already used) | All modelling, layout, UVs. |
| **MetaHuman** (free with Unreal) | Realistic faces and bodies for Eli, Rosa and the crew, replacing the mannequin stand-ins. Heavy on 16 GB: use the "optimized/medium" LODs. |
| **Quixel Megascans via Fab** (free for Unreal projects) | Scanned surfaces and vegetation (palms, grass, concrete) to replace procedural textures where photographic detail matters. |
| **Material Maker** or **ArmorLab** (free, open source) | Procedural PBR texture authoring beyond the Python generators. |
| **GIMP** / **Krita** (free) | Signs, posters, decals, UI art. |
| **Audacity** (free) | Editing ambience, footsteps and dialogue. |
| **Mixamo** (free with an Adobe account) | Extra humanoid animations (idle variations, talking gestures) retargeted to the UE5 skeleton. |
| **RenderDoc** / Unreal Insights (free) | GPU and frame-time profiling. |
| **Git + Git LFS** (free) | Version control for code and large assets. Strongly recommended: the project has none yet. |
