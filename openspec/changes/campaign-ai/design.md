# Design

## Context

- `scripts/aiscript.bin` (and optional `scripts/bwscript.bin`) are local Blizzard game files read from `DATA_DIR` at
  runtime and never committed. The interpreter is a clean-room implementation from public `aiscript.bin` bytecode
  documentation (no decompiled or disassembled 1.16.1 code enters the repo).
- `aiscript.bin` contains a 4-byte table offset followed by bytecode and a directory of 16-byte entries `(fourcc,
  offset, string_index, flags)`. All 137 non-zero-offset scripts in `aiscript.bin` decode cleanly with opcodes
  `0x00..0x70`. Entries with `offset == 0` (Brood War campaign scripts `PB1A`..`ZB0F`) resolve against `bwscript.bin`
  when present.
- `Director` (`fp_director.h`) and `Squads` (`fp_squads.h`) already build, research, upgrade, expand and command armies
  for Terran, Protoss and Zerg through ordinary StarCraft commands (`*_as`) without touching the human player's
  selection.

## Goals / Non-Goals

**Goals:**
- Run real campaign and melee scripts from `aiscript.bin` (and optional `bwscript.bin`) deterministically for any
  computer player in a mission game.
- Translate script building, training, research, upgrade, expansion and attack-wave opcodes onto `Director` and
  `Squads`.
- Keep existing skirmish `Ai`, spec-ops `Behavior` and all 34 trigger utility scripts working identically.

**Non-Goals:**
- Campaign map loading from MPQs, per-mission hero selection, or campaign progression (row 9.3).
- Exact micro-level parity with StarCraft's internal town-region AI (tactical placement, transport drops, spellcaster
  micro); the director and squads provide macro building, training, defense and attack waves.

## Decisions

1. **Per-player `Director` + `Squads` driven by bytecode threads (`src/fp_aiscript.h`).** When a computer player runs a
   non-utility script, `CampaignAi` lazily creates a `PlayerAi` owning a `Director`, a `Squads` (`auto_join = true`,
   `f = nullptr`), and a list of bytecode `Thread`s (capped at 64 per player). Each simulation frame, threads step up to
   64 non-blocking instructions until they hit `wait`, a blocking `wait_*`, or `stop`. `Director::tick()` and
   `Squads::tick()` then execute the queued goals and orders.
2. **Multi-building goals and worker caps in `Director` (`src/fp_director.h`).**
   - `Director::serve()` previously relied on `ensure(t)`, which stops after 1 building. It now also builds additional
     buildings when `count_type(id) < e.count` and no matching plan/morph is already in flight.
   - `Director::set_goal(kind, id, count, maintain, squad, front)` updates an existing entry's count/maintain/squad in
     place instead of duplicating entries when a script raises `build(1, Barracks)` to `build(2, Barracks)` or queues
     repeated `train` / `attack_add` waves.
   - `Director::set_worker_cap(int cap)` (`-1` default = automatic `worker_target()`) lets `defaultbuild_off` scripts
     limit worker production to what `build(N, worker)` requests.
3. **Attack waves (`attack_add`, `attack_prepare`, `attack_do`, `attack_clear`).** `attack_add` / `easy_attack` /
   `prep_down` record desired unit counts in `attack_plan` and immediately request them via `Director::set_goal(...,
   Squads::kAlpha)`. `attack_prepare` drafts matching idle units from `Bravo` into `Alpha`. `attack_do` / `quick_attack`
   picks a hostile target (an enemy expansion if `target_expansion` was set, else nearest hostile building/unit, else
   hostile start location) and orders `Alpha` to attack-move there. Waves return to `kDefend` once depleted to <= 25%
   or after 120 s.
4. **Defense (`defensebuild_*`, `defenseuse_*`).** `defensebuild_*` adds a bounded `maintain` goal for `Squads::kBravo`
   (honoring `define_max` if set), so campaign towns maintain a home garrison while `Alpha` handles attack waves.
5. **Deterministic execution and hashing.** `random_jump` uses OpenBW's `lcg_rand(14)`. `CampaignAi::hash()` hashes all
   active players' threads, wait states, attack plans, wave counters, expansions and flags, and hooks into
   `Mission::ai_hash`. `kProtocol` goes 14 -> 15.
6. **Interaction with `Behavior`.** `Behavior` gets an `ignore_player` predicate; in `fp_play.cpp`, any player running
   a `CampaignAi` script is ignored by spec-ops `Behavior` so the two systems do not fight over unit orders.

## Risks / Trade-offs

- **Unreachable or cross-race script requests:** a few campaign scripts build units of another race or tech disabled on
  a test map; `Director::set_goal()` returns `false` on mismatched race, and blocking `wait_*` checks use a generous
  fallback only when a unit type does not belong to the player's race so a thread never deadlocks on a cross-race item.
- **Brood War `bwscript.bin`:** not extracted in `DATA_DIR` yet; `AiScriptBin` loads it optionally when present, so
  `PB1A`..`ZB0F` scripts report unsupported until `bwscript.bin` is extracted for row 9.3.
