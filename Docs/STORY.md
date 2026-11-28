# THE HEIST: Story Bible

Working title: **The Heist**. Setting: **Port Alamar, Calusa County, Florida** (fictional), present day,
two years after **Hurricane Delphine**. Everything here is original: names, places, companies and events.

---

## 1. Premise (the one-paragraph pitch)

Delphine drowned half of Port Alamar. What the water didn't take, the recovery did. **Celeste Varga**, the
developer who led the rebuild, sold six hundred people condos at **Meridian Shores** before the storm. After it,
the sales company folded, the deposits went into her **Meridian Foundation**, and the foundation throws a gala
every year in the glass **Meridian Pavilion** on the bay. **Eli Navarro** was one of the six hundred. He put
everything into Unit 14C: his savings and his father's life insurance. Now he works the counter at a pawn shop,
he's behind on rent, and he wants out: out of Port Alamar, out of the country, somewhere warm where nobody has
heard of Meridian Shores, with enough money never to worry again. Once a year, on gala night, everything the
foundation has taken in sits in one vault under the Pavilion. That vault is his way out.

(Revised 2026-11-27 for the chapter campaign. Earlier drafts had Eli fresh out of prison over his father's
salvage claim; the father, the crown and the black ledger remain as background and later-chapter material.)

## 2. Protagonist: Elias "Eli" Navarro (34)

- Grew up around the Harbor District salvage boats. Calm under water, impatient on land.
- Lost $38,000, his savings and his late father's insurance money, on a Meridian Shores deposit. The letter
  says the deposit is "non-refundable under Section 14(c)".
- Works the counter at Rosa Quintero's pawn shop on Avenida Flores. Behind on rent. Sleeps badly.
- **What he says he wants:** his money back.
- **What he actually wants:** to leave, for good, and live well somewhere far away. The heist is the way.
- **What the endings ask:** what he's willing to become to get there, and who he leaves behind.
- The motivation comes out in play: the eviction notice in his mail, the letter, what he tells Rosa when she
  asks how business is, a postcard he keeps, what he says to June. Never a text dump.

## Chapters (the campaign structure)

| # | Chapter | Missions | Status |
|---|---|---|---|
| 1 | **Underwater** | Overdue (Rosa), Ventanita (June), Unlocked (Kenji), Old Debts (Dominic, Benny) | Playable |
| 2 | **Phase Two** | Gala Season (June, Mara), Open House (Mara), Sentinel (Dominic) | Playable |
| 3 | **Storm Season** | Saltgrass (Alex), Fault Lines (June), Dry Run (June) | Playable |
| 4 | **The Meridian Job** | Landfall (June), The Meridian Job (June) | Playable |
| 5 | **Open Water** | Undertow (Rosa), Open Water (June) | Playable |

Missions start with the person who gives them (one giver at a time, in order). Choices that matter are
recorded as decisions and change the crew:
- **June** (planner) joins if you tell her you're in; otherwise she stays a contact.
- **Kenji** (hacker) joins if you pay him; a promise keeps him open; brushing him off loses him.
- **Dominic** (safecracker) joins if you pay toward his debt; giving him up to **Benny** loses Dominic and
  gains Benny (fixer) and $200; lying to Benny keeps both at arm's length.
- **Mara** (inside woman) joins for a full share or $250; threatening her loses her, and June gives
  *Open House* in her place.
- **Alex** (boat) joins if you promise him a shot at Harlan or a full share; calling it a vendetta loses him
  (the Dry Run then ends at the marina without him).
- *Sentinel*: bribe the gate guard ($150) for the exact shift times, or talk shop for the rough version.
- *Fault Lines*: the split (even, by risk, or June takes more); Kenji's ledger (copying it is why he's in:
  saying no drops him to a contact); Benny's buyer (20%) or your own. Dominic tells you the vault door's
  bad habit: after a power cut it reboots and forgets it's locked for ninety seconds.
- A step with someone who has walked away drops out of the mission; a mission whose giver walked away is
  given by June instead.

### Chapters 4 and 5 (the finale, `HeistStoryFinale.cpp`)
- *Landfall*: June asks how you go in: **through the gala** with Mara's invitations (only if Mara is in) or
  **the caterers' gate**. Pick up Kenji's camera loop and Dominic's tools, look over the marina, see Alex.
- *The Meridian Job* (gala night, Tropical Storm Ines: the city goes dark and blue): get a car; the gate
  (keypad) or the gala (find Mara, moved to the forecourt for the night); loop the cameras; pull the
  breaker; **90 seconds** to the service stairs (miss it and the door locks: back to the breaker); the
  vault cut-away (the start-screen vault door opens) and **the choice: the crown or the ledger**; then the
  rehearsed run against the clock (car, I-9, Exit 2, marina) and Alex's boat.
- *Undertow*: Rosa confesses she sold Tomás's flood survey to Varga's people (**forgive her or cut her
  off**). Det. Marcus Bell meets you in Parque Delphine: he wants the ledger, or warns you off the crown.
- *Open Water*: the crown road sells it (Benny's buyer, or Mr. Calloway at the Hotel Alcazar if you chose
  your own buyer) and leaves by boat; the ledger road goes to the Meridian Tower, where Varga is led out.
- Branch steps use `OnlyIfDecision` (`Approach`, `Vault_Take`, `Sale`). Late-story people and objects
  (Bell, Varga, Calloway, the breaker, the service stairs) are placed at runtime by `AHeistStoryStage`.

### Chapter 2 and 3 mechanics
- **Tailing** (*Sentinel*): Wade Harlan walks from the marina up the waterfront to the Pavilion's north
  gate. Keep between 9 and 40 m: closer than 6 m for a moment, or in front of him while he looks back (he
  stops every 9-14 s), and he sees you; past 50 m for five seconds and you've lost him. Either way he goes
  back to the start. The HUD shows the distance and warns when he looks back.
- **Timed runs** (*Saltgrass*, *Dry Run*): a clock under the objective (red in the last ten seconds).
  Running out sends you back to the start of the run.
- **Get a car**: any car, or a fast one (260 km/h or more; a slower one gets a "not fast enough" note).
- **Story objects** (the caterer's binder, the floor plan, the camera cabinet, the gate keypad) only show a
  prompt while their step is active.

## 3. Supporting cast

| Character | Role | Says they want | Actually wants | Arc |
|---|---|---|---|---|
| **Rosa Quintero** (62) | Pawn shop owner on Avenida Flores, the player's first guide, later the crew's fence | To keep Eli out of trouble | Forgiveness. After Delphine she sold Tomás's survey copy to Varga's people to save her shop. | Act III reveal (*What Rosa Sold*). The player decides whether she stays in the crew. |
| **June Lindquist** (41) | Mastermind. Former insurance fraud investigator for the Meridian Foundation | Money, a clean exit | Revenge. She found the ledger fraud, was fired and framed for it. | Wants ten minutes alone in Varga's office during the heist. |
| **Kenji Mori** (29) | Hacker. Runs a phone-repair stall in Las Palmas | To expose Varga (the cause) | Money: he owes the people who taught him | Asks to copy the donor ledger during the job. |
| **Dominic Reyes** (58) | Safecracker. Third-generation locksmith | To clear his debt to loan shark Benny Salas | Redemption: he built the Pavilion's vault door and knows its flaw | Can be cleared of debt in *Old Locks*. |
| **Mara Okafor** (33) | Infiltrator. Event planner on the gala circuit, failed actress | Fame | Debt: her family's motel was one of Varga's buyouts | Gets the crew into the Meridian Gala. |
| **Alex Kessler** (37) | Driver and muscle. Ex-Coast Guard boat handler | Money | Revenge on Wade Harlan, whose private security killed his brother during a post-storm "looting" response | The getaway runs through the Saltgrass Glades. |
| **Det. Sgt. Marcus Bell** (50) | Port Alamar PD, robbery | To catch the crew | To catch Varga, and he can't do it legally | Pressure in Acts II-III; possible ally in the *Daylight* ending. |

These six crew members (June, Kenji, Dominic, Mara, Alex, plus the player) already exist in the game's
planning systems: trust, rapport, secret motives, betrayal and heat (`HeistCampaignSubsystem`).

## 4. Antagonists

- **Celeste Varga** (55): developer, philanthropist, chair of the Meridian Foundation. Charming in public,
  surgical in private. She believes she saved the city and that the people she pushed out were the price.
  She is never a cartoon: every mission that shows her cruelty also shows something she rebuilt.
- **Wade Harlan** (46): head of **Sentinel Gulf**, Varga's private security firm. The physical threat. He runs
  the Pavilion's security and the island estate's guards.
- **Benny Salas**: Las Palmas loan shark. A smaller, local antagonist for Act I.

## 5. Central conflict

External: get into the Meridian Pavilion vault on the night of the Meridian Gala, while Tropical Storm Ines
closes the city, and get out through the Glades.

Internal: every crew member wants a different thing from the same vault. **The crown** is money and freedom.
**The black ledger** is justice and exposure. You can't comfortably carry both, and the crew won't agree on
which matters. Trust, rapport and secrets decide who is still with you when the vault opens.

## 6. Three environments

1. **Port Alamar** (main city, built first): downtown Bayfront, Las Palmas, the Route 19 strip, Seabreeze
   canal homes, the Harbor District, Gulf Strand beach. See `CITY_DESIGN.md`.
2. **The Saltgrass Glades**: mangrove channels, sawgrass, stilt fishing camps and an abandoned airboat tour
   dock east of the city. Alex's hideout and the getaway route.
3. **Isla Coral**: Varga's private island estate in the keys south of the harbor. Where the ledger is copied
   and where one ending plays out.

## 7. Story progression and missions

Missions never start on their own. After each one the player chooses **NEXT MISSION** in the Journal (J)
whenever they are ready, or switches to **Free Roam**. Optional exploration (scouting places, finding
camera positions, meeting vendors) feeds the plan quality used by the final heist.

### Act I: Landfall (meet the city, meet the crew)
1. **Fresh Air** *(playable)*: Eli's first stop out of prison is Rosa's pawn shop. She returns his things
   (his father's dive watch, a dead phone, the truck keys, $400), explains how the city has changed and
   tells him June Lindquist is looking for him. Tutorial: movement, talking, interacting, objectives,
   missions, Free Roam.
2. **Dad's Truck**: get Tomás's pickup out of the Route 19 impound before it is auctioned. Driving tutorial.
3. **Café Marisol**: meet June. She shows Eli the insurance pattern: every flooded block Varga bought was
   condemned by the same inspector. She needs a crew; Eli needs proof.
4. **Dead Air**: help Kenji plant a tap in the Meridian Shores site office (stealth tutorial).
5. **Old Locks**: Dominic owes Benny Salas. Pay it, work it off, or take Benny's books. The choice changes
   Dominic's trust and the crew's heat.

### Act II: Storm Surge (build the plan)
6. **Gala Season**: get Mara two invitations to the Meridian Gala.
7. **Open House**: walk the Meridian Pavilion as a visitor. Map cameras, exits, guard posts (plan quality).
8. **Sentinel**: tail Wade Harlan through the Harbor District; learn the guard rotation and his habits.
9. **Saltgrass**: the boat and the route out through the Glades (environment 2).
10. **Fault Lines**: the planning board. The split, the night guard, Kenji's detour, June's errand, the inside
    woman, the buyer. These are the six decisions already in the planning system.

### Act III: Eye of the Storm (pay for it)
11. **What Rosa Sold**: Eli learns who gave Varga the survey. Keep Rosa as fence, cut her out, or turn her
    into a witness.
12. **Isla Coral**: get onto Varga's island and find where the ledger lives (environment 3).
13. **Dry Run**: rehearse the job end to end at night. Mistakes here raise heat.
14. **The Meridian Job**: Tropical Storm Ines closes the causeway. The gala goes on. The power fails at
    9:40. Approach (quiet or fast), crew assignments and what you take are the player's choices.
15. **Undertow**: the aftermath. Who kept their word, who sold you out, and what Port Alamar learns.

## 8. The major heist: The Meridian Job

- **Target**: the Meridian Pavilion vault level: the Crown on a pressure plinth, and Varga's private
  archive room behind it (the ledger).
- **Entry**: through the gala (Mara), the service tunnel from the loading dock (Alex's old route), or the
  roof during the storm.
- **Systems that decide it**: plan quality (exploration, scouting, Open House findings), heat (police and
  Sentinel attention), crew skill and trust, and hidden betrayals (`ComputeSuccessChance`).
- **Exit**: by boat through the flooded marina and into the Glades, or by road across the closing causeway.

## 9. Endings

**In the game now: two endings**, decided by the vault choice and coloured by everything else (crew,
split, buyer, Alex's grudge, Kenji's copy of the ledger, Rosa):
- **Open Water** (the crown): rich, gone, a new name; Varga untouched unless Kenji leaked the ledger.
- **Daylight** (the ledger): Varga indicted, the deposits returned, Eli stays in Port Alamar.

The table below is the original, larger plan (kept for reference):

| Ending | How you get it | What happens |
|---|---|---|
| **Both Hands** (best) | Take crown and ledger, high trust, no traitors, good plan | Varga is indicted, the crown goes back to the state, the crew keeps the fence money from the rest of the vault. Eli clears his father's name. |
| **Daylight** | Take only the ledger and give it to Det. Bell | Varga falls. Eli does a short sentence or walks, depending on heat. Little money; the Navarro claim is reopened. |
| **The Long Con** | Take only the crown, sell to the buyer | The crew is rich; Varga is untouched and Las Palmas keeps emptying. A bitter epilogue at Rosa's shop. |
| **Double Cross** | A traitor in the crew | Someone sells the route to Harlan. Eli escapes into the Glades with whatever he can carry; the others are caught or gone. |
| **Undertow** | Failure: low plan, high heat | Arrested on the causeway. The ledger surfaces anyway, months later, because June mailed a copy. |

## 10. Why players explore

- Plan quality comes from things you find yourself: camera angles, service doors, guard habits, boat routes.
- Each district has **Delphine stories** (people, murals, ruins, before/after photos) that make the
  antagonist's rebuild concrete and that unlock dialogue choices later.
- Vendors and fences (Rosa first) appear as you discover places; cash buys gear and crew loyalty.
- Free Roam is always available: nothing in the story forces the pace.
