# Proposal

## Why

Spec-ops missions are written with StarCraft's own triggers in StarEdit (decision S1). OpenBW runs only the melee
subset (5 conditions, 13 actions), stops with an error on anything else, and loads triggers for human players only,
so a Use Map Settings map cannot be played at all. This change is the engine the missions run on, plus a way to check
it against real 1.16.1.

## What Changes

- A mission mode: `--game MAP --mission` plays a Use Map Settings game. The map's own players, forces, units,
  locations, strings and triggers are used. The local player takes the first human slot, computer slots stay computer
  players (inert apart from their triggers: there is no AI yet), and the player fights as a hero adopted from their
  own units.
- A trigger engine of our own for missions: StarCraft's trigger loop (every player's triggers in order, the 2-second
  check, waits, preserve), triggers for computer players too, and the conditions and actions spec-ops maps use
  (listed in the spec). Unsupported ones are reported once when the map loads: a condition that cannot be evaluated is
  false, and an unsupported action is skipped. Comment actions do nothing (they carry `fp:` directives from change 3).
- Per-player death and kill counts, switches, the countdown timer, mission objectives, and text messages shown on
  the HUD.
- Self-checking parity maps: a tool builds small test maps from a stock map's terrain, each ending in Victory when
  trigger semantics are right and Defeat otherwise. The same `.scm` files go into the 1.16.1 install's Maps folder to be
  played there (the differential check of P1). A headless test runs them in our engine.
- The hero keeps the FPS weapon tuning without changing the shared weapon data, so a Marine hero does not buff every
  Marine on the map.

## Capabilities

### New Capabilities

- `trigger-engine`: how map triggers run in mission games: the loop, timing, conditions, actions, counters and
  switches, and what happens with unsupported ones.
- `mission-mode`: playing a Use Map Settings map in first person: setup, the hero, the mission HUD (messages,
  objectives, timer) and how a mission ends.

### Modified Capabilities

- `fp-combat`: weapon tuning applies to the hero alone in missions (no shared weapon data changed).

## Impact

- New: `src/fp_mission.h` (setup and engine), `src/fp_chk.h` (scenario sections, MPQ writing), `src/fp_trigtest.cpp`,
  `tools/parity_maps` (writes the `.scm` set). Changed: `src/fp_game.h` (mission open, an after-frame hook, combined
  hash), `src/fp_fps.h` (mission hero, per-hero tuning), `src/fp_play.cpp` (`--mission`, HUD), Makefile, README,
  `docs/PLAN.md`.
- Multiplayer and recordings are unaffected: melee games keep OpenBW's own trigger loop.
- Parity maps are generated from a stock map at test time and never committed (local-use data).
