# Design

## Context

- Blizzard campaign maps (`StarCraft.mpq`, `BroodWar.mpq`) and `BrooDat.mpq` (`scripts\bwscript.bin`) are local game
  files read from the user's StarCraft install (`--install DIR`, never committed). Clean-room implementation only.
- Probing all 64 maps listed in `BrooDat.mpq:arr\mapdata.tbl` against OpenBW found:
  - 25 maps use `OWNR` Rescue Passive slots (controller 3), which hit OpenBW's `error("fixme rescue passive")`.
  - 4 maps place carryable mission powerups with `units.dat` flag `0x800`, hitting `error("fixme unknown flag")`.
  - 4 Installation maps (`terran04`, `zerg05`, `protoss06`, `expterran/terran07`) have disabled trap/door `THG2`
    entries (`error("disable thingy unit")`), matching `trigger-engine`'s documented OpenBW limitation.
  - With `OWNR` rescue slots handled in `Mission` and `units.dat` flag `0x800` cleared in `open_mission`, **all 60
    non-Installation campaign maps** load and step cleanly with zero OpenBW errors.

## Goals / Non-Goals

**Goals:**
- Load and play all 60 non-Installation original StarCraft & Brood War campaign maps straight from the local install's
  MPQs with zero manual extraction.
- Give each mission an appropriate first-person hero (story hero when present, else combat unit, else spawned race hero)
  and enable Model A base command (`Director` + `Squads` + command menu) automatically on base-building missions.
- Track campaign progression and advance to the next mission (`Set Next Scenario` or episode order) on Victory.

**Non-Goals:**
- Implementing traps/doors in OpenBW for the 4 Installation maps (they stay cleanly flagged as unsupported).
- Playing original briefing voiceovers or animated briefing portraits.

## Decisions

1. **Direct MPQ loading (`src/fp_campaign.h`).** `CampaignCatalog` stores the 6 episodes (`terran`, `zerg`, `protoss`,
   `bw-protoss`, `bw-terran`, `bw-zerg`) and each mission's MPQ (`StarCraft.mpq` or `BroodWar.mpq`), internal CHK path
   (`campaign\...\staredit\scenario.chk`), short id, title, and whether it is an unsupported Installation trap/door map.
   `load_chk(install_dir, mission)` extracts the CHK bytes into memory using OpenBW's `bwgame::data_loading::mpq_file<>`.
   `AiScriptBin::load_broodat(install_dir)` likewise reads `scripts\bwscript.bin` from `BrooDat.mpq` into bank 1.
2. **In-memory `OWNR` Rescue Passive rewrite (`src/fp_game.h`, `src/fp_mission.h`).** Before calling OpenBW's
   `load_map_data`, `Game::open_mission()` checks `OWNR` bytes 0..7 for value `3` (`kRescue`), records `rescue_mask_`,
   and rewrites them to `5` (`kComputer`) in the in-memory CHK buffer. It also clears `0x800` from `unit_types.vec`
   flags in `setup`. `Mission`'s constructor calls `enable_rescue_passive(i)` for every slot in `g_.rescue_mask()`,
   reusing row 9.1's `Rscu` rescue-passive implementation.
3. **Hero selection and respawn (`src/fp_mission.h`, `src/fp_fps.h`).**
   - `mission_hero(g, m, allow_spawn)` checks: (1) `"FP Hero"` location, (2) armed ground `ut_hero` unit, (3) armed
     ground non-worker unit, (4) armed ground worker (if `!allow_spawn`), (5) when `allow_spawn` is true and no
     non-worker armed ground unit exists, spawns `Hero_Jim_Raynor_Marine` / `Hero_Fenix_Zealot` / `Hero_Hunter_Killer`
     near the player's town hall, first unit, or start location.
   - `Fps::start_mission(hero, respawn)` supports `respawn = true` on base-building campaign missions with non-story
     heroes (respawning at the player's base/start after 10 s instead of instantly failing the mission).
4. **Model A base command and tactical squads (`src/fp_play.cpp`).** In `--campaign`, if the player owns a resource
   depot or worker (`has_base`), `Session` creates `Director` + `Squads` (with `C` opening the keyed command menu). On
   tactical no-base missions, `Session` creates `Squads` (`auto_join = false`, `Alpha` on `kFollow`) containing the
   player's other starting combat units so you lead your squad with `C` -> Squad.
5. **Progression (`CampaignProgress`, `Mission::next_scenario()`).** `Mission` captures `Set Next Scenario` in
   `next_scenario_` (hashed). On Victory, `fp_play` records the mission as completed in `--progress FILE` (default
   `out/campaign_progress.txt`), resolves the next playable mission (preferring `next_scenario()` when it matches a
   campaign mission, else the next playable mission in the episode), and lets **N** launch it immediately.

## Risks / Trade-offs

- **Tests without local MPQs:** `fp_campaigntest` verifies catalog, progression, `OWNR` rescue passive, hero priority
  and `Set Next Scenario` unconditionally using `(2)Bottleneck.scm`, and runs the 60-map MPQ load/step sweep when the
  local install (`SC_DIR` / `--install`) is passed or present.
- **Missions spawning units on frame 1:** some Brood War missions start with 0 player units at frame 0 and create them
  via triggers; spawning a race hero gives the player immediate FPS presence without blocking map triggers.
