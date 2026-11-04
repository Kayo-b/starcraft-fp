# Design

## Context

- **The eye-level pipeline** (`tools/sprite3d/`):
  - `eyelevel_anim.py` writes a drop-in anim file (diffuse DXT5 and teamcolor DXT1 layers, the original's frame
    numbering and box placement).
  - Its frames come either from voxel models drawn per direction (turning units) or from each frame redrawn by its own
    depth (`relief_eye.py`; the Dragoon today, drawn from 0 degrees).
- **How the game draws it:** it picks a frame by the unit's heading relative to the camera, mirrors directions 17–31,
  and stands the art on the median frame bottom. Eye-level frames are used unless the view looks down more than
  18 degrees.
- **Existing mod-model tools:**
  - `mod_unit.py` (tried on the Firebat) already samples an `.m3` animation at any time (vectors interpolated,
    quaternions normalised-interpolated), skins it, and fits the model to a sprite (turn, size, place) by outline IoU
    through the sprite camera.
  - `m3_pose.py` poses by an animation's first key only.
  - `m3_obj` writes the rest-pose OBJ and the textures as PPM, without their alpha.
  - The buildings' recolour is `trellis_compose.colour_map`: iterative distribution transfer to the sprite's palette,
    with `gold:1.6:6` for Protoss.
- **The Dragoon's animation script** (`iscript.bin`, image 122):
  - Init (idle): frames 0..119 in steps of 17, wait 2 (or random) per pose.
  - Walking: 136..255, wait 1 per pose, a move each pose.
  - Attack: 272..391 forward, then back down.
  - Death: 408..414, not directional.
- **The mod's DragoonSCBW.m3:** 4,418 triangles, two 1024² textures, 51 bones. Sequences Stand (1500 ms),
  Walk (1000 ms), Attack (834 ms), plus walk variants.

## Goals / Non-Goals

**Goals:**
- One anim file the game uses as it is, with every directional frame a picture of the posed model turned to that
  direction.
- Idle, walk and attack in the script's own order and count.

**Non-Goals:**
- Drawing models live in the renderer (roadmap M3.6).
- Other units, and changing the 18-degree switch to the original art.
- Matching the original's exact design: the mod's Dragoon is its own design, as for the buildings.

## Decisions

1. **Poses at even phases.** Each script group takes its animation at an even phase:
   - idle group g: Stand at g/8 × 1500 ms;
   - walk group g: Walk at (g − 8)/8 × 1000 ms;
   - attack group g: Attack at (g − 16)/8 of the time to its strike.

   The strike is the time of the Attack's largest forward motion of the core bone, found once and logged. If it can't
   be found, the whole 834 ms is used.

   Rejected: `mod_unit.py`'s per-pose best match against the sprite's outline. On the Firebat the chosen walk times
   jumped around the cycle (161, 201, 604 ms...). For the Dragoon there is no turning outline to match.
2. **The fit is done once.** It uses the stand frames' front view (direction 16, the body facing the sprite camera,
   36 degrees): the turn (±20 degrees around facing the camera), size and place by outline IoU, as in `mod_unit.fit`.
   The same transform serves every pose.
3. **Drawn level, orthographic, in the original's scale.**
   - Elevation 0 degrees (`--elev`, default 0), the 17 headings d × 11.25 degrees from north (16 facing the camera).
   - Rendered at 2× and reduced; alpha drawn at 128 and over.
   - Frames are placed on the box like `eyelevel_anim.py`'s, the ground plane on the row where the original's feet
     stand.
4. **A small numpy z-buffer rasteriser in the tool.** It is per-pixel barycentric with bilinear texture.
   - About 4,400 triangles × 408 frames, in parallel jobs (`--jobs`): a few minutes.
   - Rejected: Blender. The 24 posed meshes and recoloured textures would have to go through files, and the team mask
     needs its own pass.
   - Rejected: the game's C++ rasteriser. It has no skinning.
5. **Recolour as for the Protoss buildings.** The `colour_map` is learnt where the sprite camera sees the fitted
   standing model against the original's front frame, with `gold:1.6:6`, then applied to the textures.
   - Rejected: painting with the sprite's pixels. It only covers the front, and it would follow the sprite's pose
     rather than the model's from frame to frame.
6. **The game's light, fixed to the camera.**
   - Formula: 0.55 + 0.6 × max(0, n·L), with L = (−0.35 left, 0.55 toward the camera, 0.76 up). These are the game's
     model-lighting numbers, read in the camera frame because Remastered's art is lit from the screen's south-west.
   - Set with `--light AMB,DIF`. The glow textures (the mod's emissive) are added after lighting, as `fp_render.h` does.
7. **Team colour from the textures' alpha.**
   - Mask: 255 − alpha, where the batch's material uses it, as `fp_render.h` reads SC2 models.
   - `m3_obj` writes `OUT_tN_alpha.pgm` beside each PPM.
   - The rim rule of 7.7 (`rim_team`) is applied after rendering.
8. **The attack glow from the original.**
   - The original attack frame's emissive layer above 40 marks the glow. Those diffuse pixels go over the model frame,
     their centre moved to the model's projected core point (the bone nearest the original glow's centre in the
     fitted stand pose, found once).
   - It is one screen-facing light, so it is the same for every direction, as in the original.
9. **Deaths and placement.** Death frames are copied, as `eyelevel_anim.py` does now. The box grows evenly if the
   turned model needs room.

10. **The turn check (found while building).** It compares symmetry only in poses whose front view is symmetric
    (0.8 or more). As first written, the side view had to be 0.15 less symmetric than the front in every pose, but a
    walk's front view is itself lopsided mid-stride (0.54–0.76). The other rule, that a pose's 17 directions are 17
    different pictures, already fails the original in every group.

## Risks / Trade-offs

- **Foot sliding.** The mod's walk stride may not match StarCraft's travel per cycle (8 poses at the Dragoon's speed),
  so the feet can slide. The tool logs the posed foot travel over one cycle beside the unit's travel, in game px. The
  user's play check decides; a scaled phase is the follow-up.
- **The cliff switch.** From a cliff the original art replaces it, a different design, so the change is visible there.
- **Washed-out gold.** The recolour may read washed out (the mod's panels are lit flat). The camera-fixed light should
  help; `gold` and `--light` are the tuning knobs.
- **Asymmetric parts mirrored.** Directions 17–31 mirror 15–1, as the original does.
- **The glow's position.** It is placed by one bone, so it may sit off in some attack poses. It is checked in the
  contact sheet.
