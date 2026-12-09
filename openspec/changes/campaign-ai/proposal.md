## Why

Roadmap row 9.2, the campaign and melee AI script interpreter. Row 9.1 added the 34 trigger utility scripts, leaving
the 259 town-building, training, expansion and attack-wave scripts in `aiscript.bin` (and optional `bwscript.bin` for
Brood War) reported as unsupported. Campaign and Use Map Settings maps need those scripts running so computer opponents
build bases, train armies, research upgrades, expand and send attack waves.

## What Changes

- **Bytecode loader and interpreter (`src/fp_aiscript.h`):**
  - `AiScriptBin` loads `scripts/aiscript.bin` (and optional `scripts/bwscript.bin`, used for Brood War entries whose
    offset in `aiscript.bin` is 0) from `DATA_DIR` at runtime (local Blizzard data only, never committed), and also
    accepts raw script buffers for synthetic unit tests.
  - `CampaignAi` runs concurrent per-player AI script threads (`multirun`, `call`/`return`, `goto`, `wait`, blocking
    `wait_build`/`wait_buildstart`/`wait_force`/`wait_train`/`wait_upgrades`/`wait_finishattack`, conditional jumps
    `notowns_jump`, `if_owned`, `enemyowns_jump`, `random_jump`, `time_jump`, `race_jump`, `groundmap_jump`,
    `resources_jump`, `enemyresources_jump`, `rush`, `if_dif`, etc.).
  - Town-building, worker caps, unit training, research, upgrades and expansions drive the existing `Director`
    (`fp_director.h`) and `Squads` (`fp_squads.h`) for each computer player, emitting ordinary StarCraft commands
    without touching the human player's selection.
  - Attack-wave opcodes (`attack_clear`, `attack_add`, `easy_attack`, `prep_down`, `attack_prepare`, `attack_do`,
    `quick_attack`, `target_expansion`, `panic`) build units into `Alpha`, draft idle defenders when launching, and
    attack hostile bases or expansions.
  - All `CampaignAi` state is deterministic and included in `Mission`'s per-frame state hash (`kProtocol` 14 -> 15).
- **Director extensions (`src/fp_director.h`):**
  - Support maintaining `count > 1` for buildings (so `build(2, Barracks)` builds a second Barracks), `set_goal()` to
    merge/raise script goals without duplicate entries, `set_worker_cap()` for `defaultbuild_off` scripts, and
    `has_pending_upgrades()` for `wait_upgrades`.
- **Mission and window wiring (`src/fp_mission.h`, `src/fp_behavior.h`, `src/fp_play.cpp`):**
  - `Mission` delegates non-utility AI scripts to `CampaignAi` when attached and stops reporting known `aiscript.bin`
    scripts as unsupported (only truly unknown script ids remain reported).
  - `Behavior` ignores computer players controlled by `CampaignAi` so spec-ops stealth orders do not fight script
    squads, while missions without town AI scripts keep spec-ops behaviour unchanged.
  - `fp_play` creates and ticks `CampaignAi` in `--mission` games.
- **Tests:** `fp_aitest` (synthetic bytecode tests plus real `aiscript.bin` scripts — Terran `TMED`, Zerg `Ter3`,
  Protoss `PMED` — building towns, training armies, launching attack waves and agreeing across two runs) and
  `fp_trigtest` (mission trigger launching a real `aiscript.bin` script with no unsupported warning, while an unknown
  script id `'XXXX'` is still reported).

## Capabilities

### New Capabilities
- `campaign-ai`: the `aiscript.bin` bytecode interpreter for campaign and melee scripts driving `Director` and `Squads`.

### Modified Capabilities
- `trigger-engine`: delegates non-utility AI scripts to `CampaignAi` when attached; only unknown script ids are reported
  as unsupported; `CampaignAi` state is included in the per-frame state hash.

## Impact

- **Code:** `src/fp_aiscript.h` (new), `src/fp_director.h`, `src/fp_mission.h`, `src/fp_behavior.h`, `src/fp_game.h`
  (`kProtocol` 15), `src/fp_play.cpp`, `src/fp_aitest.cpp`, `src/fp_trigtest.cpp`, `Makefile`, `README.md`,
  `docs/PLAN.md`.
- **Protocol:** `kProtocol` goes 14 -> 15 because `CampaignAi` changes simulation orders and adds its state to the
  per-frame hash.
