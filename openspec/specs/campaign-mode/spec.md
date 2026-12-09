# campaign-mode Specification

## Purpose
Plays the original StarCraft and Brood War campaigns in first person by loading mission maps directly from the local
install's MPQs, choosing or spawning an appropriate hero and Model A command layer per mission, and persisting
progression across missions.

## Requirements

### Requirement: Campaign catalog and MPQ map loading
`CampaignCatalog` SHALL list all six StarCraft and Brood War episodes (`terran`, `zerg`, `protoss`, `bw-protoss`,
`bw-terran`, `bw-zerg`), load any playable mission's `scenario.chk` directly from the local install's `StarCraft.mpq`
or `BroodWar.mpq` (`--install DIR`, never committed), load `scripts\bwscript.bin` from `BrooDat.mpq`, and flag the four
Installation trap/door maps as unsupported. Verified by `fp_campaigntest`.

#### Scenario: Load all playable original campaign maps
- **WHEN** `fp_campaigntest` opens each non-Installation mission from the local StarCraft install
- **THEN** all 60 maps load, select or spawn a hero, and step cleanly

### Requirement: Campaign hero and command layer per mission
In `--campaign`, the hero SHALL be the map's story hero if present, else a non-worker armed ground combat unit, else a
spawned race hero. Missions where the player owns a base or worker SHALL enable `Director`, `Squads` and the keyed
command menu (`C`), with non-story heroes respawning after 10 s; no-base tactical missions SHALL place other starting
combat units in `Alpha` following the hero. Verified by `fp_campaigntest` and `tools/playtests.sh`.

#### Scenario: Base-building campaign mission
- **WHEN** a Terran base-building mission (`terran01` or `terran03`) starts in `--campaign`
- **THEN** a non-worker hero is selected and the production director, squads and command menu are active

### Requirement: Campaign progression and next mission
`CampaignProgress` SHALL save completed mission ids to `--progress FILE` (default `out/campaign_progress.txt`). On
Victory, the next mission SHALL resolve from `Mission::next_scenario()` when set, else the next playable mission in the
episode (skipping unsupported Installation maps), and pressing **N** in `fp_play` SHALL launch it. Verified by
`fp_campaigntest`.

#### Scenario: Progression and skipping unsupported maps
- **WHEN** a player completes `terran03` and saves progress
- **THEN** `terran03` is recorded completed and the next playable mission skips `terran04` (Installation) to `terran05`
