# campaign-ai Specification

## Purpose
Runs StarCraft's `aiscript.bin` (and optional `bwscript.bin`) campaign and melee scripts for computer players in
missions, translating town building, training, research, upgrades, expansions and attack waves onto the production
director and squads.

## ADDED Requirements

### Requirement: Loading aiscript.bin and optional bwscript.bin
`AiScriptBin` SHALL load `scripts/aiscript.bin` (and `scripts/bwscript.bin` when present) from `DATA_DIR` at runtime
without committing game data, index every non-zero-offset script by its 4-byte id, and resolve zero-offset entries in
`aiscript.bin` against `bwscript.bin` when loaded. Verified by `fp_aitest`.

#### Scenario: Real script table loaded
- **WHEN** `AiScriptBin` loads `DATA_DIR/scripts/aiscript.bin`
- **THEN** campaign and melee scripts such as `Ter3`, `TMED`, `TMCu`, `ZMCu` and `PMCu` are found and decodable

### Requirement: Bytecode control flow and concurrency
`CampaignAi` SHALL execute per-player script threads with `goto`, `wait`, `call`/`return`, `multirun`, `stop`,
`kill_thread`, blocking waits (`wait_build`, `wait_buildstart`, `wait_force`, `wait_train`, `wait_upgrades`,
`wait_finishattack`) and conditional jumps (`notowns_jump`, `if_owned`, `enemyowns_jump`, `random_jump`, `time_jump`,
`race_jump`, `groundmap_jump`, `resources_jump`, `enemyresources_jump`). Verified by `fp_aitest`.

#### Scenario: Multirun and conditional jump
- **WHEN** a bytecode script forks a thread with `multirun` and branches on `notowns_jump` and `wait_build`
- **THEN** both threads progress concurrently and resume once the awaited building completes

### Requirement: Town building, training, upgrades and expansions
`CampaignAi` SHALL drive each script player's `Director` (`fp_director.h`) to build multiple copies of requested
structures, respect worker caps under `defaultbuild_off`, train combat and defense units, research tech and upgrades,
and expand on `expand` or `capt_expand`, without touching the human player's selection. Verified by `fp_aitest`.

#### Scenario: Campaign scripts across all three races
- **WHEN** computer players run real `aiscript.bin` scripts (`TMED` Terran, `Ter3` Zerg, `PMED` Protoss) on a map
- **THEN** each player builds production buildings and trains combat units of its race

### Requirement: Attack waves and determinism
`CampaignAi` SHALL accumulate waves via `attack_add`, `easy_attack` and `prep_down`, draft units into `Alpha` on
`attack_prepare`, send `Alpha` to attack hostile targets on `attack_do` or `quick_attack`, and run deterministically
with its state included in the per-frame state hash. Verified by `fp_aitest` and `fp_trigtest`.

#### Scenario: Attack wave and determinism
- **WHEN** the same mission running a campaign AI script runs twice headless
- **THEN** an attack wave engages the opponent and both runs have identical state hashes on every frame
