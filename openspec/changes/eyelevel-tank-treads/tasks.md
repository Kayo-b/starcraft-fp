# Tasks

## 1. The tool

- [ ] 1.1 `tools/sprite3d/anim_tidy.py --treads REACH`. Tread columns are found in the front views (body ends within REACH px of the game's ground line, lowest 30 px not blue); back views take their front counterpart's columns. Each column's lowest 40 px are stretched down to the ground; a tile ending above the ground grows downward. This replaces 7.12's notch closing. Verify: on the hull, front and back columns ending more than 4 px above the ground go from 170 of 175 to the gaps under the hull only

## 2. The tank

- [ ] 2.1 Rebuild the hull from `clean-v1` with `--no-slivers --treads 26`. `relief_check.py` exits 0 and the ground line is unchanged; install it and keep it as `eyelevel-versions/tidy-v3` with a README. Verify: front/back sheets with the ground line, and a game render
- [ ] 2.2 `tools/sprite3d/README.md`, README and `docs/PLAN.md` row 7.13; `make test` passes (the game is unchanged); `openspec validate --specs --strict` after archiving

## Workflow follow-up

- Commit, merge to main with `--no-ff`, `openspec archive`, and ask the user for a look at the tank front and back.
