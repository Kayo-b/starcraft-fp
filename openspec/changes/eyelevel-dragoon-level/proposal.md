## Why

After `eyelevel-relief-edges` the user said the eye-level Dragoon "has still a slight inclination as if it was being
seen from above on an angle" and asked for one at a true eye level. Eye-level frames are drawn from 5 degrees above.

## What Changes

- **The Dragoon is drawn level.** Its frames are drawn from 0 degrees (`--elev 0` in `eyelevel_batch.py`), so the
  tops of its plate and shoulders all but disappear.
- **The depth scale stays −1.30.** That is the value fitted on the Zealot's voxel models, the other unit drawn from the
  same 36-degree tilt. The Dragoon has no voxel model to fit its own (its body never turns). At −1.67 and −2.1 the
  body squashed into a band.
- **`bridge` drops what it cannot join.** Pieces still apart and under 80 px are dropped (`BRIDGE_DROP`). Drawn level,
  a 39 px sliver was left beside the core in frame 170.
- **Corrected notes.** The bottom part the user saw is the core that hangs under the body on a rod (it spins in the
  attack). In the walk the rear feet come loose too. The earlier notes said rear feet only.
- **Install.** The new file goes to `starcraft-data/eyelevel` and is kept as `eyelevel-versions/level-v1`. The 5-degree
  version stays as `edges-v1`.

## Capabilities

### New Capabilities
None.

### Modified Capabilities
- `world-rendering`: the Dragoon's eye-level frames are drawn level.

## Impact

Tools only (`tools/sprite3d/relief_eye.py`, `eyelevel_batch.py`) and local data. The game's code is unchanged.
