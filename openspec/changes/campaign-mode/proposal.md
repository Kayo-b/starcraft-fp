## Why

Roadmap row 9.3, the original StarCraft and Brood War campaigns in first person. Rows 8, 9.1 and 9.2 built the UMS
trigger engine, all 34 trigger utility AI scripts and the `aiscript.bin` interpreter. What remains is loading the
original campaign maps directly from the user's local StarCraft install, picking (or spawning) an appropriate hero and
command layer per mission, and tracking campaign progression across missions.

## What Changes

- **Campaign catalog, MPQ loader and progression (`src/fp_campaign.h`):**
  - `CampaignCatalog` defines the six episodes (`terran`, `zerg`, `protoss`, `bw-protoss`, `bw-terran`, `bw-zerg`),
    loads any mission's `staredit\scenario.chk` directly from the local install's `StarCraft.mpq` / `BroodWar.mpq`
    (never committed; `--install DIR` or `SC_DIR` in `run.sh`), and flags the four Installation trap/door maps
    (`terran04`, `zerg05`, `protoss06`, `expterran/terran07`) as unsupported because OpenBW runs no traps or doors.
  - `AiScriptBin::load_broodat()` (`src/fp_aiscript.h`) also loads `scripts\bwscript.bin` directly from `BrooDat.mpq`
    so Brood War campaign scripts run without manual extraction.
  - `CampaignProgress` persists completed mission ids and current campaign mission to a plain-text file (default
    `out/campaign_progress.txt`, override `--progress FILE`), resolving the next mission from `Set Next Scenario`
    (`Mission::next_scenario()`) with fallback to the next playable mission in the episode.
- **OpenBW campaign map compatibility (`src/fp_game.h`, `src/fp_mission.h`):**
  - `Game::open_mission()` records any `OWNR` Rescue Passive slots (controller 3), rewrites them in-memory to computer
    slots so OpenBW does not abort with `"fixme rescue passive"`, and clears `units.dat` flag `0x800` (carryable
    mission powerups) so OpenBW does not abort with `"fixme unknown flag"`. `Mission` activates `rescue_passive_` for
    those slots at mission start. All 60 non-Installation original campaign maps now load and step cleanly.
  - `Mission` records `Set Next Scenario` (`next_scenario()`, hashed); `kProtocol` goes 15 -> 16.
- **Hero selection and Model A base command per mission (`src/fp_mission.h`, `src/fp_fps.h`, `src/fp_play.cpp`):**
  - `mission_hero()` prioritizes `"FP Hero"` -> armed ground story hero (`ut_hero`) -> armed ground non-worker combat
    unit -> worker (or, in campaign mode with `allow_spawn=true`, spawns a race hero if the map starts without an armed
    ground combat unit).
  - In `--campaign`, base-building missions (player has a resource depot or worker) automatically enable the Model A
    `Director`, `Squads` and keyed command menu (`C`), and non-story heroes respawn at the base after 10 s instead of
    failing the mission. Tactical no-base missions put your other starting combat units into `Alpha` following you.
- **CLI and HUD (`src/fp_play.cpp`, `run.sh`):**
  - `--campaign NAME[:N]|MISSION`, `--install DIR`, `--progress FILE`, `--list-campaigns`.
  - Victory HUD in campaign mode saves progress and lets **N** advance directly to the next playable mission.
- **Tests:** new `fp_campaigntest` target (plus `fp_trigtest` and `tools/playtests.sh` checks) verifying catalog lookup,
  progression save/load, `Set Next Scenario` branching, `OWNR` rescue-passive loading, hero priority, and (when the
  local install is present) loading and stepping all 60 playable original StarCraft & Brood War campaign maps.

## Capabilities

### New Capabilities
- `campaign-mode`: loading original StarCraft & Brood War campaign maps from the local install, per-mission hero and
  base command setup, and campaign progression.

### Modified Capabilities
- `mission-mode`: improved hero selection priority (story hero and non-worker combat units before workers) and `OWNR`
  Rescue Passive support on map load.
- `trigger-engine`: `Set Next Scenario` records the target scenario string (hashed) for campaign progression.

## Impact

- **Code:** `src/fp_campaign.h` (new), `src/fp_campaigntest.cpp` (new), `src/fp_game.h` (`kProtocol` 16, `rescue_mask_`,
  flag `0x800`), `src/fp_mission.h` (initial rescue passive, `next_scenario()`, improved `mission_hero`),
  `src/fp_aiscript.h` (`load_broodat`), `src/fp_fps.h` (`start_mission` respawn option), `src/fp_play.cpp`, `run.sh`,
  `Makefile`, `tools/playtests.sh`, `README.md`, `docs/PLAN.md`.
- **Protocol:** `kProtocol` goes 15 -> 16 because `next_scenario_` and initial `rescue_passive_` affect mission state.
