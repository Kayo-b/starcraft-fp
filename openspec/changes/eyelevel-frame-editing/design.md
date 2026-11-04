## Context

An eye-level anim (written by `eyelevel_anim.write_anim`) has:
- a frame table: atlas x and y, offsets in the sprite box, width and height;
- two atlases: `diffuse` (DXT5) and `teamcolor` (DXT1), 2048 wide.

Its tiles start on the 4x4 block grid (`pack`): measured on the Zergling's and Firebat's files, none is off it. The game
draws a pixel when its alpha is 128 or more. The player colour follows the mask's red channel; in red-player areas the
diffuse's lightness becomes the player colour's shading. Directions 17-31 are directions 1-15 mirrored, so an edit to
direction 5 shows in direction 27 too.

## Goals / Non-Goals

**Goals:**
- Frames out to plain PNGs any editor opens, and back in, with nothing lost on frames the user did not touch.

**Non-Goals:**
- Editing Blizzard's own anims: they are not on the block grid this way and are not what the game's eye-level mode
  loads.
- An editor of our own. Aseprite, LibreSprite, GIMP and Krita all read and write RGBA PNGs.

## Decisions

- **One canvas per unit, aligned on the box centre.** The canvas is the union of every frame's tile, with 8 px of
  room, in box coordinates. Each PNG is a frame placed on it, so the unit stands still while flipping through, and
  painting into the room is allowed. The manifest records the canvas's place in the box. Import crops an edited frame
  to what is drawn and places it back by that.
- **Folders by direction, files by pose (`dirDD/gGG.png`).** An editor that opens a numbered sequence as an animation
  then shows one direction's poses in order, so an edit across a walk can be checked for flicker. The masks sit in
  `dirDD/team/` with the same names, outside the sequence.
- **Unedited means pixel-equal to the export.** The manifest keeps a hash of each exported picture and mask. On import
  a frame whose PNGs still hash the same is kept: its tile is placed as before, and after encoding its blocks are
  overwritten with the source file's own blocks (16 bytes DXT5, 8 DXT1), so it is byte-identical.
  - Re-encoding the decoded tile instead is close (44-59 dB on 7.11's files) but drifts with every round of edits.
- **An edited frame is stored as the game draws it.** Alpha 128 and up becomes 255, the rest 0 with black colour and
  no mask. Its blocks are encoded fresh by the same encoder as every eye-level file (quicktex, level 18).
- **Poses named from the animation script.** Each entry of the image's script (Init, Walking, GndAttkInit, Burrow…)
  is followed through its jumps, and the groups its `playfram`s play are listed. The operand table is the one
  `model_anim.script_groups` already uses, moved to module level so both read it.
- **The source is checked.** Import refuses when the anim the manifest names has changed since export (md5); `--force`
  overrides.

These files are derived from Blizzard data: local use only, never committed or uploaded (`starcraft-data/`, outside
the repo).

## Risks / Trade-offs

- [An editor saves without alpha, or indexed] → Import converts to RGBA and refuses a picture with no alpha channel,
  naming the file.
- [An editor changes unseen pixels] (premultiplying, colour of fully transparent pixels) → Those pixels are not drawn,
  but the hash sees them, so the frame counts as edited and is re-encoded. Harmless; the import lists edited frames,
  so the user can check the count.
- [Edits make new specks] → Import prints `relief_check`-style counts of loose pieces and specks for the frames it
  changed.
