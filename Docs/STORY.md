# THE HEIST: Story Bible

Working title: **The Heist**. Setting: **Port Alamar, Calusa County, Florida** (fictional), present day,
two years after **Hurricane Delphine**. Everything here is original: names, places, companies and events.

---

## 1. Premise (the one-paragraph pitch)

Delphine drowned half of Port Alamar. What the water didn't take, the recovery did. **Celeste Varga**,
the developer who led the rebuild, bought the flooded blocks of Las Palmas and the harbor for pennies
through her **Meridian Foundation** relief fund, and she built a glass museum on the bay to celebrate
the city's "rebirth." At its centre is the **Meridian Crown**, a 1715 Spanish treasure crown pulled from the
wreck of the *Santa Lucía*. The man who actually found that wreck was **Tomás Navarro**, a salvage diver
whose claim Varga's lawyers erased with a forged survey. His son **Eli** went to prison trying to prove it.
Eli is out now. The crown is behind glass. And somewhere in Varga's building is the **black ledger** that
records every family she bought out and every inspector she paid. The game is about deciding what you
are really stealing, and who you are stealing it for.

## 2. Protagonist: Elias "Eli" Navarro (34)

- Grew up on salvage boats in the Harbor District. Calm under water, impatient on land.
- Four years ago he broke into the Meridian site office to recover his father's survey logs. He was caught,
  the logs vanished from evidence, and he served four years at Calusa County Correctional.
- His father drowned during Delphine trying to save the boat. Eli was inside and missed the funeral.
- **What he says he wants:** to get his father's name back.
- **What he actually needs:** to decide whether he is his father's son (a finder, not a taker) or the
  thief Varga's lawyers said he was. The endings answer that question.
- Skills the player grows into: diving, driving the harbor and the Glades, reading people.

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
