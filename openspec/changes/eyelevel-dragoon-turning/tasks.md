## 1. Tools

- [x] 1.1 `m3_obj` writes each texture's alpha (`OUT_tN_alpha.pgm`); `Makefile` target `build/m3_obj`
- [x] 1.2 `m3_pose.py`: pose at any time (`mod_unit.tracks_at` / `pose_at` moved there and shared)
- [x] 1.3 `model_anim.py`: fit once to the stand front view; poses at even phases (Stand, Walk, Attack to its strike); numpy rasteriser (level, orthographic, 2x, alpha at 128), camera-fixed game light (`--light`), glow textures; team mask from alpha with `rim_team`; recolour (`colour_map`, `gold:1.6:6`); attack glow from the original's emissive layer; deaths copied; anim written with `eyelevel_anim.write_anim`; contact sheet; log (fit IoU, strike time, foot travel per walk cycle against the unit's)
- [x] 1.4 `turn_check.py ORIGINAL EYE`: per pose, the 17 directions distinct, side-view symmetry at least `--margin` (0.15) below the front's; exits 1 otherwise

## 2. Dragoon

- [x] 2.1 Built; `turn_check.py` and `relief_check.py` exit 0; the original fails `turn_check.py`
- [x] 2.2 Installed in `starcraft-data/eyelevel`, kept as `eyelevel-versions/model-v1` (previous: `level-v1`)

## 3. Tests

- [x] 3.1 In the game (`fp_view`, red player): front, side and back of a standing Dragoon; a walk strip per direction; an attack with its glow
- [x] 3.2 `make test`, the inspect self-test; golden views unchanged (no game code changed); the refactored `eyelevel_anim.py` rebuilds `level-v1` byte for byte

## 4. Wrap-up

- [x] 4.1 README (eye-level sprites), `tools/sprite3d/README.md`, `docs/PLAN.md` row 7.9 (the user's play check, foot sliding and the look, is owed)
