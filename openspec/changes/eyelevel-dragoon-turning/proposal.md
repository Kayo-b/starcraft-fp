## Why

The user asked about the eye-level Dragoon's walk. It plays, but the original art can't show a Dragoon walking past
you:
- **Walk:** StarCraft draws each walk pose with only three leg pictures (away, sideways, toward), and the body always
  faces the camera.
- **Idle and attack:** these are one picture for all 17 directions. Measured left-right symmetry is 0.84–0.85 in every
  direction.

In first person, a Dragoon crossing in front of the hero keeps facing it and steps sideways. Redrawing the frames at eye
level (rows 7.7 and 7.8) only changed the camera height. The user chose option 2 of three (roadmap row 7.9, first among
the todo rows): a Dragoon that faces where it walks, from the SC Evo mod's model. That model has its own Stand, Walk
(1 s loop) and Attack (0.83 s) animations.

## What Changes

The game's eye-level Dragoon file (`main_122.anim`) is rebuilt from the mod's model. The engine is unchanged.

- **Posed per pose.** The model is posed through its own animations at the poses StarCraft's animation script plays:
  - idle, groups 0–7: Stand;
  - walk, groups 8–15: Walk;
  - attack, groups 16–23: Attack.
- **Drawn per direction.** Each pose is drawn level (0 degrees) in the 17 directions, the body turned to each heading,
  in the same frame layout as now. The game picks and mirrors frames exactly as it does today.
- **Colours and light.** The mod's textures are recoloured to the Remastered palette, as for the buildings the user
  picked. The model is lit as the game lights its 3D models. The team colour comes from the textures' own team mask.
- **The attack glow** is taken from the original frames' emissive layer.
- **Deaths.** The 7 death frames stay the original's.
- **Tools.** New script `tools/sprite3d/model_anim.py`. `m3_pose.py` samples an animation at any time, as
  `mod_unit.py` already does. `m3_obj` keeps the textures' alpha (the team mask). New check
  `tools/sprite3d/turn_check.py`.
- **Install.** The new file goes to `starcraft-data/eyelevel` and is kept as `eyelevel-versions/model-v1`. The level
  relief version stays as `level-v1`.

## Capabilities

### New Capabilities
None.

### Modified Capabilities
- `world-rendering`: the eye-level Dragoon turns to its heading and walks with its legs, from the mod's model.

## Impact

- **Code:** tools only (`tools/sprite3d/`, plus a `Makefile` target for `m3_obj`). The game's code, protocol,
  recordings and golden views are unchanged.
- **Local data:** `starcraft-data/eyelevel/main_122.anim`, derived from Blizzard's and the mod's art and never
  committed.
- **Look:** the Dragoon's design becomes the mod's (in Remastered colours), not the original pixels. The original art
  still comes back when looking down from a cliff (over 18 degrees), so the two meet there.
