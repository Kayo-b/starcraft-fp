## Context

- **Placement.** `Renderer::geometry` (`src/fp_render.h`) places a frame by its offset from the sprite box centre,
  `xoff + w/2 - box_w/2`. Mirrored frames reuse the frame of the opposite direction with its pixels flipped (`d.flip`),
  but the offset is not negated. A turret is placed at its hull's box centre plus the turret point, and that point is
  negated for a mirrored hull, so only the frame's own offset is wrong. Measured offsets (game px, directions 0-16):
  - the tank hull, up to 3 px;
  - its turret, up to 7.2 px forward of the turret's pivot, because of the barrels.
- **Inspect.** It spawns the unit and calls `set_unit_heading` on it. OpenBW's `set_unit_heading` sets only that
  unit; the turret keeps its spawn heading. An idle turret (TurretGuard) steers to its hull's next waypoint. Inspect
  sets that waypoint to the unit's own position, and with the waypoint on itself a unit keeps its heading. So a turret
  turned once stays turned.
- **The three eye-level files.** All three derive from `eyelevel_anim.py`'s voxel renders:
  - Zergling and Firebat are repainted (repaint-v2); the hull is the plain render (clean-v1).
  - The repaint kept the render's outline, so the render's unsure masks (`main_NNN.masks.npz` beside the render in
    `out/sprite3d/eyelevel_q/UNIT/` on the sprite-3d worktree) match the live files frame for frame. The Zergling's
    groups 12-16 were copied from the original and have no mask.

## Goals / Non-Goals

**Goals:**
- Place mirrored frames and turrets as the original does.
- Clean the three files the user named without losing their repaint.

**Non-Goals:**
- Re-rendering or re-repainting the units: that needs the Kaggle GPU runs.
- Running the clean over the other eye-level units. The tool works on any of them; each needs a look first.

## Decisions

- **Mirror the offset in `geometry`.** For a mirrored frame the centre offset becomes `-(xoff + w/2 - box_w/2)`. The
  original game draws a flipped frame at `box_w - xoff - w`, which is the same thing. Picking, overlays and the drawing
  all read `geometry`, so they stay together.
- **Turn the turret in inspect, not in the renderer.** The renderer draws what the simulation has: a turret facing
  backwards is a real state (a tank firing behind itself). Inspect turns `u->subunit` with the hull. Inspect is single
  player and not a match, so editing the simulation directly is the same thing it already does for the hull.
- **Clean the finished files instead of the renders.** `anim_tidy.py` decodes each directional frame of the live file.
  Where the render's mask says unsure, it applies Lurker-style tidy rules (`relief_eye.tidy`): an opening drops slivers
  under 3 px, the largest piece is kept when the original frame is one piece, and closing fills holes up to 40 px.
  Sure pixels are kept as they are, so the claws and spikes the originals show stay sharp. Added pixels take the
  nearest colour and team mask. The file is written again by `eyelevel_anim.write_placed` (same placement and art
  tilt), DXT re-encoded by quicktex; untouched frames come back within the encoder's error.
  - Alternative: fix the carving and render again. This removes the cause, but the repaint has to be redone on
    Kaggle and the user's look starts over.
- **The visor rule is narrow.** Visor pixels are those where green is the strongest channel and more than 25 above red,
  with red under 150. They are grouped with a 2 px reach; the largest group's convex hull is the visor. Red pixels
  inside it (red over green by 20) take the 5x5 mean of the visor pixels around them.
  - Looser rules were tried. One caught the blue-grey fuel tanks; another caught a pale olive light, and painted red
    armour green in a side view.
  - The original's visor also has red inside its hull (its rim, about 1.9 px per frame). So the check fails on red in
    the eye-level visor, not on a difference from the original.

## Risks / Trade-offs

- [Golden views shift] Mirrored units move by up to their frame offset. → Inspect the golden views before and after.
  The shift is the fix.
- [The tidy removes a real far-side leg sliver] Only unsure pixels are opened; what remains of a leg stays joined. →
  The user's look; the previous files stay in `eyelevel-versions`.
- [The visor rule misses a view] It fixes what it finds and leaves the rest as they were. → `relief_check --visor`
  numbers in the log; the user's look.

## Migration Plan

- Install the three files in `starcraft-data/eyelevel` and keep them as `eyelevel-versions/tidy-v1`.
- To roll back, copy back `repaint-v2/main_054.anim`, `repaint-v2/main_226.anim` and `clean-v1/main_250.anim`.
- These files are derived from Blizzard data: local use only, never committed or uploaded.
