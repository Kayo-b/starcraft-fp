# Design

## Context

- **The director** (`fp_director.h`) plans from the Terran table (`fp_techtree.h`: item, producer, add-on,
  requirements, level-2 requirements). It acts through Game's `*_as` commands: select, train, build, research,
  upgrade, orders.
- **OpenBW's placement check** (`can_place_building`) already refuses a Protoss building outside a Pylon's matrix and
  a Zerg building off creep. Its `action_build` takes the race's own order: `PlaceBuilding` (Terran),
  `PlaceProtossBuilding`, `DroneStartBuild`.
- **Zerg commands:** larvae morph by replay action 35 (`action_morph`, the larva selected); buildings by action 53
  (`action_morph_building`); fighters by action 39 (`action_train_fighter`).
- **Melee starts:** a Nexus and four Probes; or a Hatchery, three larvae, four Drones and an Overlord.

## Goals / Non-Goals

**Goals:**
- Every unit, research and upgrade a Protoss or Zerg player can make through StarCraft's commands is in its race's
  table and can be listed and produced.
- From the melee start, the economy runs and tech paths get built for each race.

**Non-Goals:**
- An AI opponent of each race (roadmap row 7.10).
- Archons and Dark Archons.
- Nydus Canal exits.
- Zerg creep spread beyond what Creep Colonies give.

## Decisions

1. **One table per race.**
   - `tech::table(race)`. `find(name)` and `find(kind, id)` search all three; names are unique (`zealot`,
     `zergling`, `protoss_ground_weapons`, `zerg_carapace`...).
   - `Item` gains `needs_l3` (Zerg levels 3 need a Hive).
   - What a producer is follows from `at`: the race's worker means placed by it; `Zerg_Larva` means morphed from a
     larva; a unit (Hydralisk, Mutalisk) means a unit morph; a Zerg building producing a Zerg building means a building
     morph.
   - Rejected: one merged table with a race column. Each race's pages and checks read their own list.
2. **Satisfied by a later form.** A Lair satisfies "Hatchery", a Hive "Lair" and "Hatchery", a Greater Spire
   "Spire" (`tech::satisfies`). This holds for both the director's counts and the table check. OpenBW reads them the
   same way.
3. **The race's base kit** (`Director::Kit`):
   - worker, town hall(s), gas building, the supply provider and its supply (Depot 8, Pylon 8, Overlord 8), and the
     build order (`PlaceBuilding`, `PlaceProtossBuilding`, `DroneStartBuild`).
   - Workers are trained at the town hall (Terran, Protoss) or morphed from a larva (Zerg).
   - Supply is built by a worker (Depot, Pylon) or morphed from a larva (Overlord).
4. **Protoss power.**
   - A powered building's site search tries the director's usual ring around the base. `can_place_building` refuses
     unpowered sites.
   - With no completed Pylon, the Pylon is the requirement. With Pylons but no powered site, another Pylon is built at
     the next site, at most one at a time.
   - A Pylon itself needs no power.
5. **Zerg creep and larvae.**
   - Sites are on creep: the same check. Creep reaches about 10 tiles from a Hatchery, room for the tech buildings.
   - Units are ordered on the base's larvae (each larva selected, `morph`).
   - With no larva free and 300 minerals or more, it builds another Hatchery at the main, as it adds a second Barracks
     for Terran.
   - A Drone used for a building is replaced by the worker target.
6. **Morphs:**
   - Lair from the main Hatchery; Hive from the Lair; Greater Spire from a Spire.
   - Sunken and Spore Colony from a Creep Colony, by building morph. Lurker from a Hydralisk, Guardian and Devourer
     from a Mutalisk, by unit morph.
   - A morph entry counts what it made (its type), as now.
7. **Fighters.** Every completed Carrier below 4 Interceptors and Reaver below 5 Scarabs gets one more ordered at a
   time, before the list. Those are StarCraft's capacities without the upgrades (8 and 10 with them, read from the
   player's upgrade levels).
8. **Placements by hand.** The Build page offers the race's two defences:
   - Bunker and Missile Turret.
   - Photon Cannon and Shield Battery: an unpowered spot first gets a Pylon on a free 2x2 tile within 3 tiles of it.
   - Sunken and Spore Colony: placed as a Creep Colony (it needs creep), then morphed when it is done and the
     requirement is there (Spawning Pool, Evolution Chamber).
9. **The menu by race.**
   - Produce: the race's combat units in table order, without workers and buildings. Research and Upgrades: the race's
     tables.
   - Build: the two defences. Expand: the town hall's icon. Squads and pages: the race's icons (Zealot or Zergling for
     Alpha, the town hall for Defend).
10. **Setup.** The "Terran only" gate in `fp_play.cpp` goes. The skirmish already passes `--race` for the player; the
    AI stays Terran.

## Risks / Trade-offs

- **Zerg sites.** Creep is small at the start, so the third or fourth Zerg building may wait for room. The search
  covers the creep at every Hatchery, and the test builds a Hydralisk Den, a Spawning Pool and an Evolution Chamber at
  one Hatchery.
- **Pylon spacing.** Pylon placement isn't optimised: buildings may cluster around one Pylon. The tile of space rule
  still applies.
- **Long timings.** Interceptors and Scarabs are tested with a spawned Carrier and Reaver, not the whole path to them,
  which is too long for a headless test.
