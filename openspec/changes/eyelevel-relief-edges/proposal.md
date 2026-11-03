## Why

The user looked at the eye-level Dragoon and reported two problems: "pixel fragments on its borders", and "the
spinning part in the bottom is detached from the main dragoon body". Measured over its 408 frames redrawn by their own
depth (`relief_eye.py`):
- About every other frame had a loose piece. The pieces are the rear feet: the body hid their legs from the original
  camera, 36 degrees above, and lowered to eye level the feet move down away from it.
- There were about 5 specks per frame.
- The outline had about 394 bright player-coloured pixels per frame.

## What Changes

`tools/sprite3d/relief_eye.py`, which redraws a frame from eye level by its own depth, changes as follows:
- **Only drawn pixels are warped.** Only the pixels the game draws (alpha 128 and up) are warped, so the output's alpha
  is 0 or 255. Before, the see-through rim was blended into drawn pixels, which made stray outline pixels.
- **The team mask loses its rim.** Remastered's mask is high on the outermost ring of pixels and 0 two pixels in; drawn
  opaque, that ring is a red outline. A rim pixel keeps at most the strongest mask within 2 px inside it, so the
  plate's flanges stay red where they reach the outline.
- **Smoothing (`--relief-smooth`).** Slivers thinner than 3 px are dropped from the outline.
- **Bridges (`--relief-bridges`).** A piece the warp cut off from the main piece is joined back. The fill is the hidden
  surface behind the step, in the farther side's colour, darkened and without player colour.
- **New check, `tools/sprite3d/relief_check.py`.** It reports loose pieces, specks and player-coloured outline pixels
  against the original, and fails on a frame with a loose piece or speck the original frame does not have.

The Dragoon is rebuilt with both options. The batch list now holds its full options. The new file is installed in
`starcraft-data/eyelevel` and kept as `eyelevel-versions/edges-v1`; the previous one is `clean-v1`.

The other units redrawn by depth (Vulture, Overlord, Drone, Lurker) keep their files. The first two fixes apply to them
when they are next rebuilt; the two options stay off for them until checked.

## Capabilities

### New Capabilities
None.

### Modified Capabilities
- `world-rendering`: eye-level frames redrawn by their own depth keep their parts attached and their outline clean.

## Impact

- Tools only (`tools/sprite3d/relief_eye.py`, `eyelevel_anim.py`, `eyelevel_batch.py`, the new `relief_check.py`).
  The game's code, protocol, recordings and golden views are unchanged.
- Local data: `starcraft-data/eyelevel/main_122.anim`. It is derived from Blizzard data and never committed.
