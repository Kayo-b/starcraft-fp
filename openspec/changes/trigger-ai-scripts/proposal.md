## Why

Roadmap row 9.1, trigger AI utility scripts. `aiscript.bin` holds 293 scripts: 259 are melee or campaign town scripts
(row 9.2), and 34 are trigger utilities that Use Map Settings and campaign maps call through Run AI Script and Run AI
Script At Location (shared vision on/off, suicide missions, rescue passive, diplomacy, bunkers, transports, patrols,
Junk Yard Dog, Dark Templar moves, harass, nukes, Disruption Web, Recall, and combat/area hints). Right now only `+Vi0`
through `+Vi7` run; every other AI script is reported and skipped.

## What Changes

- **All 34 trigger utility AI scripts** implemented in `src/fp_mission.h` for both Run AI Script (whole map) and Run AI
  Script At Location (the named location):
  - **Shared vision:** `+Vi0`..`+Vi7` (on) and `-Vi0`..`-Vi7` (off).
  - **Diplomacy and rescue:** `Enmy` (hostile to players with units in the location), `Ally` (allied to them, dropping
    combat orders against them), `Rscu` (player becomes passive and mutually allied; human units walking within rescue
    range take control of its units).
  - **Suicide and harass:** `Suic` (strategic: movable units attack-move toward the nearest hostile unit, re-acquiring
    when idle), `SuiR` (random: attack-move toward a deterministic random hostile unit), `HaHe` (combat units
    attack-move to the location), `MvTe` (Dark Templars attack-move to the location).
  - **Bunkers and transports:** `EnBk` (Terran infantry in the location enter the closest friendly Bunker with space),
    `EnTr` (loadable ground units in the location enter the closest friendly transport with space), `ExTr` (transports
    and bunkers in the location unload their cargo).
  - **Patrol and Junk Yard Dog:** `StTg` (sets the player's generic target position), `StPt` (units in the location
    patrol to the generic target on the next frame, matching `aiscript.bin`'s 1-frame wait so either trigger order
    works), `JYDg` (units in the location wander deterministically and attack enemies they meet).
  - **Spells:** `NuHe` (an available Ghost launches a Nuclear Strike from a ready Nuclear Silo at the location),
    `DWHe` (an available Corsair with energy casts Disruption Web at the location), `ReHe` (an available Arbiter with
    energy casts Recall on the location).
  - **AI hints:** `ClrC` and `VluA` accepted without effect until row 9.2's town AI uses them.
- **Nuclear Silo support in Modify Unit Hangar Count** (`fp_mission.h`): arms an empty `Terran_Nuclear_Silo` with a
  ready `Terran_Nuclear_Missile` (matching StarCraft 1.16.1, so maps and parity tests can arm silos via triggers).
- **Unsupported reporting and protocol:** only non-utility scripts (campaign and melee town scripts) remain reported as
  unsupported; `kProtocol` goes 13 -> 14 because new trigger-script state is hashed.
- **Parity maps for 1.16.1** (`fp_parity.h`, `docs/PARITY.md`) and headless tests (`fp_trigtest.cpp`) covering the
  utility scripts.

## Capabilities

### New Capabilities
None.

### Modified Capabilities
- `trigger-engine`: trigger utility AI scripts, Nuclear Silo hangar count, updated unsupported-action example, parity
  maps.

## Impact

- **Code:** `src/fp_mission.h`, `src/fp_game.h` (`kProtocol` 14), `src/fp_parity.h`, `src/fp_trigtest.cpp`,
  `docs/PARITY.md`, `docs/PLAN.md`, `README.md`.
- **Protocol:** `kProtocol` goes 13 -> 14; all new AI script state (`suicide_`, `rescue_passive_`, `generic_target_`,
  `has_generic_target_`, `pending_patrol_`, `junkyard_`) is included in the per-frame state hash.
