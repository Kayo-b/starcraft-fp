## 1. relief_eye.py

- [x] 1.1 Warp only the drawn pixels (alpha >= 128), output alpha 0 or 255; team mask taken only from drawn pixels
- [x] 1.2 `rim_team`: the team mask's outermost ring cleared unless the team area runs inward
- [x] 1.3 `smooth` (`SMOOTH`, `--relief-smooth`): slivers thinner than 3 px dropped from the outline
- [x] 1.4 `bridge` (`BRIDGES`, `--relief-bridges`): pieces the warp cut off joined back by the shaded hidden surface, filled across between columns

## 2. Dragoon

- [x] 2.1 `eyelevel_batch.py`: the Dragoon's full options (`--calib 36,0 --gate 1.01 --relief-smooth --relief-bridges`)
- [x] 2.2 Rebuilt; installed in `starcraft-data/eyelevel`, kept as `eyelevel-versions/edges-v1` (previous: `clean-v1`)

## 3. Tests

- [x] 3.1 `relief_check.py`: loose pieces, specks and player-coloured outline pixels against the original; old file fails (408 frames), new passes
- [x] 3.2 In the game (`fp_view`, red player): no red outline, rear feet attached; the inspect self-test still runs

## 4. Wrap-up

- [x] 4.1 README (eye-level sprites), `docs/PLAN.md` row 7.7, `tools/sprite3d/README.md`
