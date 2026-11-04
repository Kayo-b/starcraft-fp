## Why

The user inspected three eye-level units (`--inspect`) and reported:
- the Siege Tank's turret is "not aligned with the body"; it should sit on the middle of the back section;
- the Firebat's green visor has red pixel fragments in some views;
- the Zergling has broken-up shapes between its legs and under its tail.

Measured causes:
- **Tank, inspect only:** inspect turns the hull to face south but leaves the turret at its own heading. In the play
  test without the fix it points 45 degrees off the hull, its barrels across the side.
- **Tank, every unit:** a mirrored frame (a unit facing left on screen) is drawn mirrored but placed as if it were
  not, i.e. at its unmirrored offset in the sprite box. A frame that sits off its box centre lands on the wrong side.
  The tank turret's picture sits up to 7 px forward of its centre, so a tank facing left gets its turret 14 px too far
  back; the hull shifts up to 6 px, other units by a few px.
- **Firebat:** the 3D render coloured some visor pixels from the red armour around it (no original view separates
  them), and the AI repaint kept them. Up to 36 px per frame, in 50 of the 170 directional frames.
- **Zergling:** the 3D carving leaves strands and fragments under the body, where no original view sees.
  161 of its 289 directional frames have a loose piece or a speck that the original frame lacks.

## What Changes

- **Mirrored frames placed mirrored.** The renderer places a mirrored frame at the mirror of its offset in the sprite
  box, as the original game does, for every sprite and every turret.
- **The inspected unit's turret faces its heading.** Inspect turns the turret with the hull.
- **New tool, `tools/sprite3d/anim_tidy.py`.** It cleans a finished eye-level file against its original and the render's
  "unsure" mask (pixels no original view saw):
  - pieces and specks the original frame lacks are dropped;
  - slivers thinner than 3 px are dropped where the render was unsure;
  - small gaps there are closed.
  - `--visor` (the Firebat) refills red pixels inside the green visor from the visor's own greens.
  It keeps every other pixel, so the AI repaint stays.
- **`relief_check.py --visor`** counts red pixels inside the visor's outline and fails above 3 in a frame.
- **Reinstalled:** the Zergling, Firebat and Siege Tank hull eye-level files, cleaned, in `starcraft-data/eyelevel`. They
  are kept as `eyelevel-versions/tidy-v1`; the previous ones are `repaint-v2` (Zergling, Firebat) and `clean-v1` (hull).

## Capabilities

### New Capabilities
None.

### Modified Capabilities
- `world-rendering`: mirrored frames and turrets are placed as in the original; the cleaned eye-level files have no
  fragments the original lacks.
- `viewer-modes`: the inspected unit's turret faces the same way as its hull.

## Impact

- **Game code:** `src/fp_render.h` (frame placement) and `src/fp_play.cpp` (inspect spawn), plus tests in
  `src/fp_fogtest.cpp`. Golden views change where a mirrored unit stands. Protocol and recordings are unchanged.
  Inspect is single player: its spawn and turns were never commands, and the turret's turn joins them there.
- **Tools:** the new `tools/sprite3d/anim_tidy.py`; `relief_check.py`.
- **Local data:** the three files in `starcraft-data/eyelevel`. They are derived from Blizzard data and never committed.
