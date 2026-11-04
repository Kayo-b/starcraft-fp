# Tasks

## 1. Mirrored frames and turrets

- [ ] 1.1 `src/fp_render.h` `geometry`: negate a mirrored frame's centre offset in its box (sprites, eye-level sprites, turrets); verify: build, and 1.2 passes
- [ ] 1.2 `src/fp_fogtest.cpp`: Siege Tanks facing east and west, seen side-on from the south. Hull boxes and turret boxes mirror each other about the unit's screen position within 1 px, and so do two Marines (a public `turret_billboard` beside `billboard`). Verify: `build/fp_fogtest` passes, and fails with 1.1 reverted
- [ ] 1.3 `src/fp_play.cpp` inspect spawn: the turret (`u->subunit`) turned with the hull. The inspect self-test checks that the turret faces the hull's heading when there is one. `tools/playtests.sh` gains `inspect-tank` (`--inspect-unit 5`). Verify: `tools/playtests.sh` passes

## 2. Cleaning the eye-level files

- [ ] 2.1 `tools/sprite3d/anim_tidy.py ORIGINAL EYE MASKS OUT_DIR [--visor]`. Unsure slivers are opened away, the body kept when the original frame is one piece, and unsure gaps closed (holes up to 40 px). With `--visor`, red pixels inside the visor are refilled. The anim is written by `write_placed` with the same tilt, plus a log of the pixels dropped, added and refilled. Verify: it runs on the three units
- [ ] 2.2 `tools/sprite3d/relief_check.py --visor`: red pixels inside the visor per frame, original and eye-level; exits 1 when an eye-level frame has any. Verify: it fails on the live Firebat and passes on the cleaned one
- [ ] 2.3 Clean and check the Zergling (054), Firebat (226, `--visor`) and Siege Tank hull (250). Verify: `relief_check.py` exits 0 for all three, `--visor` for the Firebat; untouched frames re-encode within the encoder's error (PSNR in the log); contact sheets before and after
- [ ] 2.4 Install the three in `starcraft-data/eyelevel` and keep them as `eyelevel-versions/tidy-v1` with a README.txt (how made, numbers, previous versions). Verify: md5 matches and the inspect window shows them

## 3. Wrap-up

- [ ] 3.1 `make test` (10 suites) and `tools/playtests.sh` (19 runs) pass
- [ ] 3.2 Golden views before and after (`tools/golden.sh`): differences only where a unit is drawn mirrored
- [ ] 3.3 README (inspect, eye-level tools), `tools/sprite3d/README.md` (anim_tidy, relief_check --visor), and `docs/PLAN.md` row 7.11 updated

## Workflow follow-up

- Commit, merge to main with `--no-ff`, `openspec archive`, and ask the user for a look at the three units.
