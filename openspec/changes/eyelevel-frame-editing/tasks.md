# Tasks

## 1. The tool

- [ ] 1.1 `tools/sprite3d/model_anim.py`: the operand table moves to module level (`ISCRIPT_OPS`); verify: `script_groups` gives the same groups as before for the Dragoon (122)
- [ ] 1.2 `tools/sprite3d/anim_frames.py export ANIM OUT_DIR [--original ORIG]`. It writes `dirDD/gGG.png`, `dirDD/team/gGG.png`, `dirDD/original/`, `dirDD/preview/`, `deaths/`, `index.png`, `manifest.json` (source md5, canvas origin, each frame's file and hashes) and `README.txt` (pose names from the script, the mirror note, how to import). Verify: the Zergling's export opens and lines up, and its `index.png` shows every frame
- [ ] 1.3 `anim_frames.py import OUT_DIR NEW.anim [--force]`. Edited frames are cropped, alpha 0 or 255, and placed back; unedited frames get the source's blocks copied after encoding. It lists edited frames with loose-piece and speck counts and refuses a changed source or a PNG without alpha. Verify: 1.4
- [ ] 1.4 `anim_frames.py selftest ANIM`: export to a temporary folder; an unedited import decodes pixel-identical; erasing a 6x6 patch of one frame changes only that frame, by those pixels, at the same place. Verify: exits 0 on the Zergling and the Firebat

## 2. For the user

- [ ] 2.1 Export the live Zergling (main_054) and Firebat (main_226) into `starcraft-data/eyelevel-edit/zergling` and `firebat`, with their originals. Verify: folders and index sheets looked at
- [ ] 2.2 `tools/sprite3d/README.md` and README (the editing round trip), `docs/PLAN.md` row 7.12. `make test` passes (the game is unchanged)

## Workflow follow-up

- Commit, merge to main with `--no-ff`, `openspec archive`. When the user has edited: import, `relief_check.py`, install in `starcraft-data/eyelevel`, and keep as `eyelevel-versions/edit-v1`.
