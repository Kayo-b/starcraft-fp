# Design

## Context

- `aiscript.bin` (local Blizzard game data, read locally for the script roster and never committed; clean-room
  behaviour verified differentially against 1.16.1 with parity maps) contains 34 non-town trigger utility scripts
  alongside 259 melee/campaign town scripts.
- OpenBW implements most orders directly (`EnterTransport`, `Unload`, `Patrol`, `AttackMove`, `NukePaint`,
  `CastNuclearStrike`, `CastDisruptionWeb`, `CastRecall`), but stops with an error on `Orders::RescuePassive` and on
  creating/giving units to `controller_rescue_passive`, and leaves `Orders::JunkYardDog` as a no-op.
- All trigger state runs inside `Mission::after_frame()` (after each OpenBW step) and is hashed into `Game::state_hash`
  so multiplayer and recordings stay deterministic.

## Goals / Non-Goals

**Goals:**
- Run all 34 trigger utility AI scripts deterministically via OpenBW orders and `Mission` state.
- Keep campaign and melee town scripts (e.g. `TMCu`, `Ter3`) reported as unsupported until row 9.2.
- Verify behaviour headless in `fp_trigtest` and provide 1.16.1 parity maps in `fp_parity.h` and `docs/PARITY.md`.

**Non-Goals:**
- Interpreting `aiscript.bin` bytecode or running town-building/campaign AI scripts (row 9.2).
- Modifying OpenBW headers.

## Decisions

1. **Dispatch by fourcc id in `Mission`.** The 34 utility scripts are fixed trigger commands (`+Vi0`..`+Vi7`,
   `-Vi0`..`-Vi7`, `Suic`, `SuiR`, `Rscu`, `Enmy`, `Ally`, `MvTe`, `EnBk`, `EnTr`, `ExTr`, `StTg`, `StPt`, `JYDg`,
   `NuHe`, `HaHe`, `DWHe`, `ReHe`, `ClrC`, `VluA`). Dispatching directly on the fourcc in `fp_mission.h` keeps row 9.1
   self-contained and deterministic without reading `aiscript.bin` at runtime (which row 9.2 will introduce for town
   scripts). Both `kAiScript` (whole map) and `kAiScriptAt` (named location) pass through one area/point helper.
2. **Rescue Passive (`Rscu`) tracked in `Mission`, not OpenBW's controller.** Because OpenBW throws on
   `controller_rescue_passive` and `Orders::RescuePassive`, `Mission` keeps `rescue_passive_[8]` (hashed), sets mutual
   ally status (`alliances[owner][p] = alliances[p][owner] = 1`), halts `owner`'s units and any attackers targeting
   `owner`, and every 8 frames hands any unit of `owner` within 96 px of a human player's non-spell unit over via
   `trigger_give_unit_to`. Newly rescued units then rescue adjacent units on subsequent checks, matching 1.16.1 base
   rescues.
3. **Junk Yard Dog (`JYDg`) tracked in `Mission`.** OpenBW ignores `Orders::JunkYardDog`, so `Mission` keeps a
   deterministic `std::set<uint32_t> junkyard_` (hashed). On trigger and every 24 frames when idle, each unit picks a
   walkable/reachable point (or any in-bounds point for flyers) within +/-384 px using OpenBW's `lcg_rand(14)` and
   issues `AttackMove` (or `Move` if unarmed).
4. **Suicide (`Suic`, `SuiR`) re-acquires targets while active.** `Mission` stores `suicide_[8]` (0 none, 1 strategic,
   2 random; hashed). On trigger, all movable non-building units of `owner` attack-move toward the nearest hostile unit
   (`Suic`, preferring one matching air/ground capability) or a deterministic random hostile unit (`SuiR`). Every 30
   frames, idle units of a suiciding player re-acquire a target.
5. **Patrol (`StTg`, `StPt`) uses a 1-frame pending queue.** `StTg` stores `generic_target_[owner]`. `StPt` appends to
   `pending_patrol_` (hashed), which drains on the next frame in `after_frame()` and orders `owner`'s movable units in
   that location to `Orders::Patrol` toward `generic_target_[owner]`. This mirrors `aiscript.bin`'s `wait 1; make_patrol`
   so `StPt` and `StTg` work in either order in the same trigger.
6. **Bunkers and transports (`EnBk`, `EnTr`, `ExTr`).** `EnBk` and `EnTr` track reserved cargo space per container
   while iterating units in the location, ordering each loadable unit `Orders::EnterTransport` toward the closest
   friendly Bunker (`EnBk`) or transport (`EnTr`) with remaining space. `ExTr` stops and orders `Orders::Unload` on
   each friendly transport or bunker with cargo in the location.
7. **Spells (`NuHe`, `DWHe`, `ReHe`) and Nuclear Silos.** Each picks the closest idle/available caster of `owner`
   (Ghost with a ready silo for `NuHe`, Corsair with energy for `DWHe`, Arbiter with energy for `ReHe`) and orders
   `NukePaint`, `CastDisruptionWeb` or `CastRecall` at the location centre. `kModifyHangar` also arms an empty
   `Terran_Nuclear_Silo` with a ready hidden `Terran_Nuclear_Missile` (matching OpenBW's `order_NukeTrain` fields).
8. **Diplomacy (`Enmy`, `Ally`) and hints (`ClrC`, `VluA`).** `Enmy` and `Ally` update `st().alliances[owner][p]`
   (0 or 1) for every other player `p < 8` with a unit in the location; `Ally` also clears orders attacking `p`. `ClrC`
   and `VluA` are accepted without effect until row 9.2's town AI uses them.

## Risks / Trade-offs

- **1.16.1 edge cases:** exact rescue radius, whether `Ally`/`Enmy` is one-way or mutual, and `Suic` target priority
  may differ slightly from 1.16.1; the new parity maps check each directly against 1.16.1.
- **Original vs Expansion parity maps:** `(2)Bottleneck.scm` is a `.scm` (original SC1), so `.scm` parity maps stick
  to SC1 unit types (e.g. Hero Dark Templar 74, Arbiter + Recall tech 20); Brood War units (`DWHe` with Corsair,
  trainable Dark Templar 61) are verified in `fp_trigtest`.
