## Why

Roadmap row 7.6. Since 7.5, Protoss and Zerg heroes have their race's support calls, burrow and shields. But in
skirmish and multiplayer a Protoss or Zerg player still gets no production director, squads or command menu. The game
says "the production director is Terran only" and leaves the base to be commanded from above. The user asked the
roadmap to go on with the recommended options.

## What Changes

- **Tech tables for Protoss and Zerg**, beside the Terran one, checked against OpenBW's rules the same way.
  - Protoss: units at the Nexus, Gateway, Robotics Facility and Stargate; buildings warped in by a Probe; research and
    upgrades.
  - Zerg: units morphed from larvae, Lurkers from Hydralisks, Guardians and Devourers from Mutalisks; buildings morphed
    from a Drone; Lair, Hive, Greater Spire, and Sunken and Spore Colonies morphed from buildings; research and
    upgrades, with weapon and carapace levels 2 and 3 needing a Lair and a Hive.
  - Archons and Dark Archons (two units merging) are not offered.
- **The director plays the player's race.**
  - It uses the race's worker, town hall, gas building and supply (Supply Depots, Pylons, Overlords from larvae).
  - Probes warp in a building and go back to mining. Protoss buildings go where a Pylon powers them; another Pylon is
    built when there is no powered room.
  - Drones become the building, and Zerg buildings go on creep.
  - Units come from larvae; a building or unit morph is ordered with StarCraft's own morph commands.
  - Carriers and Reavers get their Interceptors and Scarabs.
- **Placements by hand.** Photon Cannon and Shield Battery: a Pylon goes up beside the spot first if it isn't powered.
  Sunken and Spore Colony: a Creep Colony goes on the spot, then morphs.
- **The command menu shows the player's race.**
  - Produce, Research and Upgrades list its items.
  - Build offers its static defences.
  - Expand shows its town hall, and the Squads page uses its icons.
- **No more "Terran only".** Skirmish and multiplayer give every race the director, squads and menu. The skirmish AI
  opponent stays Terran (its script is Terran's); an AI of each race is a new roadmap row (7.10).

## Capabilities

### New Capabilities
None.

### Modified Capabilities
- `production-director`: every race's tech path, economy, placement, expansion and placements by hand; larvae,
  morphs, power, creep, fighters.
- `command-menu`: Produce, Research and Upgrades list the player's race.
- `multiplayer-fp`: a player of any race has the director, squads and menu.
- `skirmish-mode`: the player's side plays `--race`.

## Impact

- **Code:** `src/fp_techtree.h`, `src/fp_director.h`, `src/fp_game.h` (morph, building morph and train-fighter
  commands), `src/fp_play.cpp` (menu, setup), `src/fp_dirtest.cpp`, the skirmish window self-test, `tools/playtests.sh`.
- **Protocol:** the new commands are OpenBW's own replay actions (35, 53, 39), which both games already apply. The
  protocol and recordings don't change, so `kProtocol` stays 12.
