## 1. Engine

- [x] 1.1 Add trigger utility AI script state (`suicide_`, `rescue_passive_`, `generic_target_`, `has_generic_target_`, `pending_patrol_`, `junkyard_`) and hash it in `src/fp_mission.h`; bump `kProtocol` 13 -> 14 in `src/fp_game.h`
- [x] 1.2 Implement all 34 trigger utility scripts (`+Vi0`..`+Vi7`, `-Vi0`..`-Vi7`, `Suic`, `SuiR`, `Rscu`, `Enmy`, `Ally`, `MvTe`, `EnBk`, `EnTr`, `ExTr`, `StTg`, `StPt`, `JYDg`, `NuHe`, `HaHe`, `DWHe`, `ReHe`, `ClrC`, `VluA`) and periodic updates in `after_frame()`
- [x] 1.3 Support `Terran_Nuclear_Silo` in `kModifyHangar` and update `report_unsupported()` so only non-utility AI scripts are reported

## 2. Tests and Parity Maps

- [x] 2.1 Add headless tests in `src/fp_trigtest.cpp` covering every trigger utility script (including `-Vi`, `SuiR`, `HaHe`, `DWHe`, both `StTg`/`StPt` orders, `ClrC`/`VluA`, determinism, and campaign script `'TMCu'` still reported as unsupported)
- [x] 2.2 Add 1.16.1 parity maps in `src/fp_parity.h` (`ai-suicide`, `ai-rescue`, `ai-bunker`, `ai-transport`, `ai-patrol`, `ai-diplomacy`, `ai-junkyard`, `ai-move-dt`, `ai-nuke`, `ai-recall`) and record them in `docs/PARITY.md`
- [x] 2.3 Run `make test`, `tools/playtests.sh`, and `tools/golden.sh` comparison

## 3. Wrap-up

- [x] 3.1 Update `README.md` and `docs/PLAN.md` (row 9.1 `done`), validate and archive the OpenSpec change, commit and merge to `main`
