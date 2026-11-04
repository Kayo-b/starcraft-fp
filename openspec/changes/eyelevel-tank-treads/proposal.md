## Why

The user, on the tank of 7.12 (tidy-v2): "the tank still has a missing bottom treadmill part". Measured on its front
and back views:
- The tread bodies end 10-21 HD px above the ground line, where the game stands the sprite.
- Only drips reach the ground: 170 of 175 columns end more than 4 px above it.

7.12's `--treads` only closed the notches between the drips, so the treads still stop short and the tank seems to
float. The 3D carving loses the lower part of the tread fronts, where they wrap down to the floor.

## What Changes

- **`anim_tidy.py --treads REACH` now reaches the ground.** In the front and back views (`--tread-dirs`, default 0-3
  and 13-16), each tread column whose body ends within REACH px of the ground line has its lowest 40 px stretched down
  to the ground. The plates continue, a little taller, and the drips are covered.
- **Finding the tread columns.**
  - Front views: columns whose body ends near the ground and whose lowest 30 px are not the hull's blue-white. The
    hull's belly ends higher and is bluish, so the gap under it stays open.
  - Back views (0-3): at the back the engine block's lower band is as dark as the treads. They take the columns of
    their front counterpart (16 - d). For a left-right symmetric unit, the treads cover the same screen columns from
    the front at 16 - d as from behind at d.
- **The ground line** is the game's: the median bottom of all the frames' tiles. A tile that ends above it grows
  downward, its top-left and block grid kept.
- **Reinstalled:** the Siege Tank hull, rebuilt from the render (`clean-v1`) with `--no-slivers --treads 26`, kept as
  `eyelevel-versions/tidy-v3`; tidy-v2 stays as the previous one.

## Capabilities

### New Capabilities
None.

### Modified Capabilities
- `world-rendering`: the tank's tread fronts reach the ground in its front and back views.

## Impact

- Tools only: `tools/sprite3d/anim_tidy.py` (`--treads` redefined; 7.12's notch closing is replaced). The game's code,
  protocol, recordings and golden views are unchanged.
- Local data: `starcraft-data/eyelevel/main_250.anim`. It is derived from Blizzard data and never committed.
