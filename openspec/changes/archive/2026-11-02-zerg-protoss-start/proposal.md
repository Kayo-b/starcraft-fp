## Why

The user asked to start work on Zerg and Protoss gameplay from their own perspective. Until now everything around the
hero was Terran: the support calls (Comsat, Dropship, Wraiths), the ability key (Stim Packs), the missions, and even a
mission map's races. The game loaded every mission player as Terran, whatever the map said.

## What Changes

- **Support calls by race.** The three calls stay the same (scan, drop, airstrike, with the same directives), but they
  bring the caller's own race's units:
  - Terran: a Comsat scan, a Dropship, three Wraiths.
  - Protoss: an Observer over the point for 15 s (a detector), a Shuttle that restores life and shields, three Scouts.
  - Zerg: an Overlord over the point for 15 s (a detector), an Overlord drop, three Mutalisks.
  - The command menu and the HUD use the race's titles and the units' own icons.
- **Zerg: burrow.** G burrows and unburrows a Zerg hero that can (StarCraft's Burrowing; heroes need no research). It is
  then hidden from all but detectors and can neither move nor shoot. G pressed while it is still digging in brings it up
  once it is down.
- **Protoss: shields.** The HUD shows a Protoss hero's shields as a blue band over its HP bar, with their value.
- **G and Z in every mode with a hero** (missions, waves, skirmish, multiplayer): stim, cloak or burrow, and the scope.
- **The map's races.** A mission keeps the races its map sets (SIDE); user select and random become Terran. Before, every
  player became Terran (OpenBW marks open and computer slots "user select" before our setup ran).
- **Two new bundled missions** on the squad mission's layout (which is now a description per mission):
  - Fenix's Vanguard (Protoss): Fenix, the hero Zealot, with three Zealots and two Dragoons, against a Zerg nest.
  - Hunter Killer (Zerg): the hero Hydralisk, which burrows, with four Zerglings and two Hydralisks, against a Terran
    outpost whose Missile Turret detects it.
- `kProtocol` 12 (the burrow command).

## Capabilities

### New Capabilities
None.

### Modified Capabilities
- `support-calls`: calls bring the race's units.
- `hero-kit`: Zerg burrow; Protoss shields on the HUD; G and Z in every hero mode.
- `mission-mode`: the map's races.
- `bundled-missions`: Fenix's Vanguard and Hunter Killer.

## Impact

`src/fp_support.h`, `src/fp_fps.h`, `src/fp_game.h`, `src/fp_play.cpp`, `src/fp_missions.h`, `tools/missions.cpp`,
`tools/playtests.sh`; tests in `fp_fpstest` (burrow), `fp_trigtest` (the three squad missions, the race's support
units) and the squad window self-test, now per race. Not yet: a production director for Protoss and Zerg (multiplayer
and skirmish keep the Terran one; a Protoss or Zerg player commands the base from above).
