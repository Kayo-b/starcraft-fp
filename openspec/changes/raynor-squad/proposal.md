## Why

The user asked for single-player missions with a regular Marine hero, Jim Raynor, who is stronger than a regular Marine
and leads a small squad of five Marines and a Medic. The spec-ops missions are the Ghost's now (`ghost-spec-ops`).
Missions had no squad: the squads existed only in skirmish and multiplayer.

## What Changes

- **A mission squad.** The local player's combat units standing in a location named "FP Squad" when the mission
  starts form the hero's squad (`mission_squad`). It follows the hero from the start and takes every squad order: follow
  me, attack here, move here, hold. No other unit joins on its own (`Squads::set_auto_join`).
- **The command menu in a mission with a squad.** A fourth first-page entry, Squad (key 4), shows the squad's size and
  order. Its page is lettered: A Follow me, B Attack here, C Move here, D Hold, aimed at the crosshair at the pick.
- **The HUD** shows the squad's size and order next to the HP bar ("Squad 6   follow me").
- **Stim Packs for hero Marines.** G now follows StarCraft's own rule (`unit_can_use_tech`), so a hero Marine stims
  without the research, as in StarCraft. Before, it checked the player's research and refused Raynor.
- **A new bundled mission, Raynor's Raiders,** on Bottleneck's terrain:
  - Raynor is the hero Marine: 200 HP and an 18-damage rifle (a Marine has 40 and 6).
  - His squad of five Marines and a Medic lands with him.
  - A Zerg pack holds the crossing. Clearing it grants an airstrike.
  - The nest (a Hatchery and a Sunken Colony, with guards) sends three hunting Zerglings every 40 s while the Hatchery
    stands. The Hatchery's death is Victory, Raynor's is failure. A supply drop and a scan from the start.
- Play tests: a scripted playthrough in `fp_trigtest`, and a window self-test of the squad through the menu (in
  `tools/playtests.sh`).

## Capabilities

### New Capabilities
None.

### Modified Capabilities
- `squads`: a mission's squad from "FP Squad".
- `command-menu`: the Squad page in a mission with a squad.
- `hero-kit`: Stim Packs under StarCraft's own rule (heroes need no research).
- `bundled-missions`: Raynor's Raiders.

## Impact

`src/fp_squads.h`, `src/fp_play.cpp`, `src/fp_fps.h`, `src/fp_missions.h`, `tools/missions.cpp`,
`tools/playtests.sh`; tests in `fp_trigtest` and the mission window self-test. No simulation change beyond the squad's
ordinary commands; protocol unchanged.
