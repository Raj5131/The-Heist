# Port Alamar: City Design

Port Alamar is a compact Gulf Coast city in fictional Calusa County, Florida: about **2.4 km x 2.0 km**
of playable mainland and barrier island (GTA 6's map is many times larger; this one is built to be dense
and believable instead). It is the first of three environments (see `STORY.md` section 6).

![Port Alamar planning map](PortAlamar_Map.png)

## Frame and scale

- City frame: metres from the city centre, **x east, y north**. Unreal: X = x * 100, Y = -y * 100 (cm).
- One World Partition grid over the whole city: 128 m cells, loading range 256 m around the player.
- Avenida Flores (the main east-west street) runs along y = 0 from downtown to Route 19.

## Districts and architectural identity

| District | Where | Look and feel | Key locations |
|---|---|---|---|
| **Las Palmas** | Centre-east, along Avenida Flores | Latin-American commercial strip: one- and two-storey stucco buildings in cream, teal, coral and sun-faded pink; Mission-revival parapets, fabric awnings, roll-down shutters, painted signs, murals, blue hurricane tarps still on some roofs, cleared lots with "coming soon" billboards. | **Quintero Pawn & Loan** (start), Café Marisol, Kenji's phone-repair stall, a botánica, a laundromat, a corner bodega. |
| **Bayfront (downtown)** | West, on the bay | New glass-and-concrete towers next to older Spanish-revival civic buildings; palm-lined medians, brick-paved plazas, the bayfront promenade. | **Meridian Pavilion** (heist target: a white concrete museum with a louvered canopy over the water), Calusa Trust tower, City Hall, Bayfront Park. |
| **Meridian Shores** | North of downtown | A flooded neighbourhood being replaced by Varga's luxury towers: half-built concrete frames, tower cranes, fenced lots, a sales pavilion. | Meridian Shores site office (mission *Dead Air*). |
| **Route 19** | North-south arterial on the east side | Classic Florida stroad: gas stations, strip malls, fast food, a neon motor inn, car wash, used-car lot, big pole signs. | Sunstop gas station, Palm Court Motor Inn, Gator Burger, Seabreeze Plaza, County impound lot. |
| **Seabreeze** | East | 1960s ranch homes and newer stilt houses on finger canals with docks, pools with screened cages, sabal palms, crotons, sea grape hedges. | Canal homes, the boat ramp. |
| **Harbor District** | South | Working waterfront: warehouses, fish market, container yard with gantry cranes, marina, bait shops, rusted salvage yards. | Marina, Navarro Salvage (Eli's father's yard), Sentinel Gulf HQ, fish market. |
| **Gulf Strand** | Barrier island across the Calusa Channel | Art deco and MiMo beach hotels, a boardwalk, lifeguard towers, the fishing pier, beach parking. | Alamar Pier, the hotel row. Reached by the bascule-bridge Causeway and the south bridge. |

**Rule against generic buildings**: every block mixes building ages, heights and materials; every
important location gets bespoke geometry, signage and set dressing (the pawn shop is the template for
that level of detail). Generic filler buildings are built from a modular kit (stucco wall bays, storefront
bays, parapet caps, awnings, shutters) with per-building colour and sign variation.

## Roads and traffic infrastructure

- Avenida Flores: two travel lanes, two parking lanes, double-yellow centre line, 3.5 m sidewalks with
  tree grates and palms, cobra-head streetlights on concrete poles, bus stops (Calusa Transit route 12).
- Route 19: six lanes with a planted median, mast-arm traffic signals, pole signs.
- Residential streets: two lanes, no centre line, grass swales instead of curbs.
- Intersections: signalised at arterials (mast arms), stop signs elsewhere, crosswalks with piano-key paint.

## Vegetation (Florida-specific)

Sabal (cabbage) palms on streets, royal palms on downtown medians, coconut palms on the Strand, live oaks
with Spanish moss in older neighbourhoods, sea grape and saw palmetto at the beach, crotons, hibiscus
and bird of paradise in planters, St. Augustine grass lawns, mangroves along the channel edges.

## Lighting and atmosphere

Humid, warm, late-afternoon light from the south-west; soft haze over the bay; neon and sodium light at
night. Storm days (Tropical Storm Ines) arrive for Act III. The current build has the late-afternoon setup.

## Build order for the city

1. **Done**: the Quintero Pawn & Loan block (building, interior, street, parking lot, alleys, lot across the street).
2. **Done (first pass)**: 320 m of Avenida Flores through Las Palmas with 8th and 9th Streets: 19 generated
   buildings (Mercado Flores, Botánica Yemayá, Gómez Tax, Los Primos, Lavandería, Farmacia, the Fix-It Cell
   arcade, Bodega La Esquina, a storm-damaged building under a tarp, Panadería La Gaviota, Iglesia de la
   Caridad, Taller Mecánico Ruiz, two apartment blocks, the Centro Comunitario, Café Marisol with its
   ventanita, 99¢ Plus, Llantas Express, Flores Inn). Building data lives in `Tools/City/LasPalmasData.py`.
   Next for Las Palmas: rear facades and side-wall murals, walkable interiors for Café Marisol (Mission 3).
3. **Done (Stage 1, first pass)**: the city grid and downtown. `Tools/City/CityPlan.py` lays out 20 streets
   (Bayshore Drive and Calusa Boulevard with palm medians, Avenida Flores, Coral Way, the downtown avenues and
   numbered Las Palmas streets, Route 19 and Meridian Blvd as backdrop) and 112 blocks; 60 are playable.
   `BuildCity.py` fills them:
   - **Downtown Bayfront** (x -610..-20): the skyline steps down from the bay. Landmarks: Calusa Trust Tower
     (210 m, lit crown with the bank's name), Varga's Meridian Tower (190 m, bronze glass, "VARGA" crown),
     One Bayshore (wavy-balcony condo tower), Hotel Alcazar (1925 Mediterranean-revival tower and cupola),
     City Hall (arcade, clock tower, plaza and fountain), The Sandpiper (MiMo slab hotel with a boomerang
     canopy), a deco hotel row, Sunfresh Market, the Meridian Pavilion (raised white gallery under a louvered
     canopy running out over the bay), the marina, the promenade and Bayfront Park. Other blocks come from
     seeded recipes: glass towers on podiums, condo towers with pool decks, precast office blocks, garages,
     low-rise shops and surface lots.
   - **Las Palmas back streets** (x 0..570): six house types on 14-16 m lots with driveways, cars, palms and
     fences; garden apartments; shops along Coral Way; a school; Calusa Gas; Parque Delphine with the
     hurricane memorial, a playground and a basketball court.
   - Streets: sidewalks and curbs, crosswalks and stop bars, lane lines, mast-arm signals on arterials,
     stop signs elsewhere, streetlights, palms, parked cars, hydrants, bins, bus stops.
   - **Edge**: the playable area is the seawall, 12th St, Pelican St and Royal Palm Ave. Streets leaving it
     are closed for flood repair (barriers, fences); beyond them stand backdrop masses (and Meridian Shores'
     half-built towers and cranes to the north), so no street looks into a void.
4. Route 19 strip (gas station, motel, strip mall, impound lot) for mission 2: the backdrop east of 12th St.
5. Seabreeze, Harbor District (the backdrop south of Pelican St), Meridian Shores proper, Gulf Strand.
