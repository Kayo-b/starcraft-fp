## 1. Director and Interpreter

- [ ] 1.1 Extend `src/fp_director.h` with multi-building `serve()`, `set_goal()`, `set_worker_cap()`, and `has_pending_upgrades()`
- [ ] 1.2 Implement `AiScriptBin` and `CampaignAi` in `src/fp_aiscript.h` covering all `aiscript.bin` opcodes (`0x00..0x70`), multi-threading (`multirun`, `call`/`return`), town building, training, research/upgrades, expansions, defense, attack waves and deterministic hashing
- [ ] 1.3 Hook `CampaignAi` into `src/fp_mission.h`, `src/fp_behavior.h`, `src/fp_play.cpp`, `src/fp_game.h` (`kProtocol` 15), and `Makefile`

## 2. Tests and Verification

- [ ] 2.1 Add `CampaignAi` tests in `src/fp_aitest.cpp` (synthetic bytecode control flow, real `aiscript.bin` Terran `TMED`, Zerg `Ter3`, Protoss `PMED` building/training/attacking, determinism, human selection untouched)
- [ ] 2.2 Update `src/fp_trigtest.cpp` (mission trigger running a real `aiscript.bin` script with `CampaignAi` attached and zero unsupported warnings; unknown script `'XXXX'` still reported)
- [ ] 2.3 Run `make test`, `tools/playtests.sh`, and `tools/golden.sh` comparison

## 3. Wrap-up

- [ ] 3.1 Update `README.md` and `docs/PLAN.md` (row 9.2 `done`), validate and archive the OpenSpec change, commit and merge to `main`
