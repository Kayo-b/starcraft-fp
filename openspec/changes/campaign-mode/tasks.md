## 1. Engine and Campaign Support

- [ ] 1.1 Update `src/fp_game.h` (`OWNR` Rescue Passive rewrite + `rescue_mask_`, clear `0x800` unit flag, `kProtocol` 16), `src/fp_mission.h` (initial rescue passive, `next_scenario()`, improved `mission_hero()` with optional spawn), `src/fp_aiscript.h` (`load_broodat`), and `src/fp_fps.h` (`start_mission` respawn flag)
- [ ] 1.2 Create `src/fp_campaign.h` (`CampaignCatalog` for all 6 episodes, direct MPQ `scenario.chk` loader, `CampaignProgress` persistence, next-mission resolution)
- [ ] 1.3 Wire `--campaign`, `--install`, `--progress`, `--list-campaigns`, Model A base command / tactical squad setup, Victory progression + **N** key, and campaign `--selftest-input` plan in `src/fp_play.cpp` and `run.sh`

## 2. Tests and Verification

- [ ] 2.1 Add `src/fp_campaigntest.cpp` and `Makefile` target (catalog, progression save/load, `Set Next Scenario`, `OWNR` Rescue Passive, hero priority, and all 60 playable original campaign maps load+step when local install is present)
- [ ] 2.2 Add campaign playtest entry to `tools/playtests.sh` (when local install is present)
- [ ] 2.3 Run `make test`, `tools/playtests.sh`, and `tools/golden.sh` comparison

## 3. Wrap-up

- [ ] 3.1 Update `README.md` and `docs/PLAN.md` (row 9.3 `done`), validate and archive the OpenSpec change, commit and merge to `main`
