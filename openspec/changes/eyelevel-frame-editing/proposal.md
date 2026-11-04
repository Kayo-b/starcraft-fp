## Why

After the automatic clean-up (7.11) the user still sees fragments between the Zergling's legs in views from behind,
nearly side-on. They want to edit the Zergling's and the Firebat's eye-level frames by hand, in an image editor.
Today the frames live only inside the anim file (DXT-compressed atlases and a frame table), and no tool takes them out
or puts them back.

## What Changes

- **New tool, `tools/sprite3d/anim_frames.py`.**
  - `export ANIM OUT_DIR [--original ORIG.anim]` writes every frame of an eye-level file as PNGs:
    - the picture, with alpha;
    - a greyscale mask of where the player colour goes, in a `team/` folder;
    - for reference only, never read back: the original sprite's frame (`original/`) and the frame as a red
      player sees it (`preview/`).
  - **Layout.** One folder per drawn direction (`dir00` facing north to `dir16` facing south). Its poses are numbered
    in order, so an editor such as Aseprite opens a folder as an animation. Deaths go in `deaths/`.
  - **Canvas.** All frames share one canvas, aligned on the unit's position: flipping through them, the unit does not
    jump.
  - **Index and notes.** `index.png` shows every frame by pose and direction. `README.txt` says which animation plays
    each pose (from the game's animation script) and that directions 1-15 are also drawn mirrored.
  - `import OUT_DIR NEW.anim` writes the file back:
    - edited frames from the PNGs, placed where they were drawn;
    - every frame left alone, byte for byte (its compressed blocks copied), so repeated rounds cost nothing.
  - `selftest ANIM` does a round trip in a temporary folder: unedited, then with one frame edited.
- **Exported for the user:** the Zergling and the Firebat, into `starcraft-data/eyelevel-edit/`.
- **The tank's treads** (the user, while this was being built: "the tank is missing pixels on the front and back ...
  in the treadmill lower part"). The 3D carving thins the tread fronts into drips, and 7.11's clean then dropped the
  drips. Two new `anim_tidy.py` options:
  - `--treads N` closes notches in the lower bottom outline narrower than N px, down to the drips beside them, for
    the front and back views;
  - `--no-slivers` keeps only the piece rule.
  The hull is rebuilt from the render (`clean-v1`) with both and kept as `eyelevel-versions/tidy-v2`.
- **Shared code:** `model_anim.py`'s table of animation script operands moves to module level, so both tools read it.

## Capabilities

### New Capabilities
None.

### Modified Capabilities
- `world-rendering`: eye-level frames can be edited by hand and put back without changing the frames left alone; the
  tank hull's treads reach down solid.

## Impact

- Tools only: `tools/sprite3d/anim_frames.py` (new), `anim_tidy.py` (`--treads`, `--no-slivers`) and `model_anim.py`
  (the table moved). The game's code, protocol, recordings and golden views are unchanged.
- Local data: the exports in `starcraft-data/eyelevel-edit/` and, once edited, the files in `starcraft-data/eyelevel`.
  They are derived from Blizzard data and never committed.
