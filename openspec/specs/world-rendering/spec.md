# world-rendering Specification

## Purpose
Draws the StarCraft map as a first-person world rebuilt from the map's own data and HD art: terrain shape and levels,
cliffs, the map edge, units and buildings, and what the crosshair picks in it.

## Requirements

### Requirement: Terrain walkability matches the simulation
The world SHALL be a grid of 8 px cells (minitiles) in which a cell is walkable exactly when OpenBW reports its
centre walkable. Verified by `fp_terraintest` on every map it is given.

#### Scenario: Every cell agrees with OpenBW
- **WHEN** the terrain model is built for a map
- **THEN** for every cell, the model's walkability equals OpenBW's walkability at the cell centre (0 differences)

### Requirement: Floor levels match the simulation's ground height
Each floor cell's level SHALL equal OpenBW's ground height at its centre (low, mid, high). A level is currently 112 px
tall (`--level-h`). Verified by `fp_terraintest`.

#### Scenario: Levels agree with OpenBW
- **WHEN** the terrain model is built
- **THEN** every floor cell's level equals OpenBW's ground height at that point (0 differences)

### Requirement: Ramps are smooth slopes between their two levels
Ramp cells SHALL have heights between the two levels they join. Floors are one continuous surface interpolated from
cell corners, with no unramped jumps between levels. Verified by `fp_terraintest`.

#### Scenario: Ramp heights lie between their levels
- **WHEN** a ramp joins a low and a mid level
- **THEN** every ramp cell's height lies between the low and the mid level's height

### Requirement: Cliffs and obstacles never sink below the floor beside them
A cliff cell SHALL be no lower than the top of any floor beside it, and no solid block SHALL sink below an adjacent
floor. Water, lava and the space platform's void SHALL lie below the non-liquid ground around them. Verified by
`fp_terraintest`.

#### Scenario: A cliff stands above the plateau it borders
- **WHEN** a floor cell borders a cliff cell
- **THEN** the floor is not higher than the cliff's top

#### Scenario: Liquids lie low
- **WHEN** a water or void cell borders non-liquid ground
- **THEN** the water or void is lower than that ground

### Requirement: Cliff shape follows the tileset family
On natural tilesets (Badlands, Jungle, Ash World, Desert, Ice, Twilight) cliffs and obstacles SHALL be draped slopes
or mounds carrying the map's cliff art. On Space Platform and Installation they SHALL be blocks whose wall stands at
the walkable edge, with the band below the lip as unwalkable floor at the foot's level. Verified by `fp_terraintest`.

#### Scenario: Draped cliff meets the plateau without a wall
- **WHEN** a natural-tileset cliff joins its upper level
- **THEN** there is no step at the top edge and the drop lies below the walkable edge

#### Scenario: Block cliff apron
- **WHEN** a block cliff's band lies below its lip
- **THEN** those cells are at the foot's level and no lower floor borders them

### Requirement: Units at a cliff edge can see and be seen across it
A unit standing at the walkable edge of a higher level SHALL be able to see, and target, a unit on the level below,
and the other way round. Line of sight is real: a unit far back from the edge is hidden from below. Verified by
`fp_fpstest` on Bottleneck.

#### Scenario: Looking down from the edge
- **WHEN** the hero stands at a high platform's edge and an enemy stands in the trench below
- **THEN** the enemy is drawn and can be targeted

#### Scenario: Looking up at the edge
- **WHEN** the hero stands on the low ground and an enemy stands at the platform's edge
- **THEN** the enemy is drawn and can be targeted

### Requirement: The terrain model is deterministic
Building the terrain model twice from the same map SHALL give identical cells. Verified by `fp_terraintest`.

#### Scenario: Two builds agree
- **WHEN** the model is built twice for one map
- **THEN** every cell is identical

### Requirement: The world continues past the map edge
Beyond the map border the world SHALL continue as a darkened mirror image of the map (currently 96 cells), then a
plain ground plane in the map's average colour, so nothing near the edge stands against the sky below the horizon.
Checked by golden views (`tools/golden.sh`); no automated assertion.

#### Scenario: Resources at the edge
- **WHEN** the camera looks toward the map edge past a mineral field
- **THEN** ground is drawn behind the mineral field up to the horizon

### Requirement: Buildings and minerals are 3D models where a model exists
When a models directory is given (`--models`), completed buildings and mineral fields with a model SHALL be drawn as 3D
models: team colour, depth-tested with sprites and terrain, scaled to cover the unit's footprint. Types without a model
and unfinished buildings SHALL stay sprites. Checked by golden views and the FPS self-test screenshots.

#### Scenario: A building without a model
- **WHEN** a Lair (no model in the mod) is in view with models enabled
- **THEN** it is drawn as its HD sprite

#### Scenario: A building under construction
- **WHEN** a Barracks is being built
- **THEN** it is drawn as a sprite until it is complete

### Requirement: Model modes switch while playing
The M key SHALL cycle three model modes: sprites only, 3D buildings and minerals (the default with `--models`), and 3D
buildings, minerals and units (`--model-units` starts there; units in their rest pose, turned to their heading).
The FPS window self-test (`--selftest-input`) checks one step of the cycle.

#### Scenario: Cycling with M
- **WHEN** the player presses M three times from the default
- **THEN** the view goes through 3D units, sprites only, and back to 3D buildings

### Requirement: Every unit drawn has HD art
Every unit SHALL be drawn from the Remastered HD art, including units whose image shares another image's sprite
file, and never as a flat placeholder box. Verified by `fp_fogtest` and `fp_topdowntest`. Doodad sprites are not
covered: one Jungle doodad image has no HD art yet (design F3).

#### Scenario: Images that share art
- **WHEN** a Command Center or a Dark Templar is drawn
- **THEN** it is drawn with the HD art of the image whose sprite file it shares

### Requirement: Units stand on the floor
Sprites SHALL stand on their art's ground line on the floor surface beneath them, interpolated between cells, so
units on ramps and slopes neither float nor sink. Checked by golden views; no automated assertion.

#### Scenario: A unit on a ramp
- **WHEN** a unit stands halfway up a ramp
- **THEN** its sprite's ground line is at the ramp surface's height at that point

### Requirement: Looking up and down
The camera SHALL look up and down by shifting the horizon up to 2.5 render heights (about 64 degrees). Distant
terrain SHALL fade toward the horizon colour up to the view distance (`--view-dist`). Play check only.

#### Scenario: Steep look down
- **WHEN** the player moves the mouse fully down
- **THEN** the view tilts down about 64 degrees and no further

### Requirement: The crosshair picks what is drawn in front
The unit under the crosshair SHALL be the one nearest the eye at that pixel, sprites and models alike. A model
behind a sprite SHALL NOT win the pick. The sandbox self-test checks picking the Command Center under the crosshair;
the model-behind-sprite case is untested.

#### Scenario: Sprite in front of a model
- **WHEN** a Marine's sprite stands between the camera and a Command Center model
- **THEN** the crosshair on the Marine picks the Marine

### Requirement: Eye-level sprites
When an eye-level sprite directory is given (`--eyelevel`), units with an eye-level version SHALL use it unless the
view looks down steeply. L SHALL switch eye-level sprites on and off, and say so when there are none. Verified by the
inspect window self-test (`--inspect --selftest-input`).

#### Scenario: Toggling eye-level sprites
- **WHEN** a Marine with an eye-level version is in view and the player presses L
- **THEN** the Marine is drawn with the original top-down-angle sprite until L is pressed again

### Requirement: Frame cost is measured
The single-player autotest (`--autotest`) SHALL report average and maximum render time at the render resolution.
The time is reported, not enforced; the current reference is about 3-6 ms at 640x400 in the demo replay's base view.

#### Scenario: Autotest timing
- **WHEN** `fp_play --autotest` runs
- **THEN** it prints `render ms: avg A max M` for 240 rendered frames

### Requirement: Eye-level frames redrawn by depth stay whole
An eye-level sprite frame redrawn by its own depth SHALL have no loose piece (30 px or more apart from the main one)
and no speck that its original frame lacks. Its outline SHALL NOT be player-coloured where the original's team areas do
not reach it. The Dragoon's frames SHALL be drawn level (0 degrees). Verified by `tools/sprite3d/relief_check.py
ORIGINAL EYE` (local data), which exits 0 for the Dragoon.

#### Scenario: The Dragoon's rear feet
- **WHEN** the Dragoon's eye-level file is checked against its original
- **THEN** no frame has a loose piece or speck the original frame does not have

#### Scenario: No red outline
- **WHEN** a red player's eye-level Dragoon is drawn
- **THEN** its gold shoulders and legs have no red pixels on their outline

#### Scenario: The Dragoon seen level
- **WHEN** the hero stands near a Dragoon on the same ground
- **THEN** the Dragoon is drawn from 0 degrees, the tops of its plate and shoulders all but hidden

### Requirement: The eye-level Dragoon turns to its heading
The eye-level Dragoon SHALL show its body turned to its heading relative to the viewer, in idle, walk and attack.
In each pose the 17 directions SHALL be different pictures; where the front view is symmetric (0.8 or more,
`--sym`) the side view's symmetry SHALL be at least 0.15 below it (`--margin`). Verified by
`tools/sprite3d/turn_check.py ORIGINAL EYE` (the original fails it) and `relief_check.py` (local data).

#### Scenario: A Dragoon walking past
- **WHEN** a Dragoon walks across the hero's view at eye level
- **THEN** it is drawn side-on, its legs walking, not facing the hero

#### Scenario: The original art fails the check
- **WHEN** `turn_check.py` checks the original Dragoon sprite against itself
- **THEN** it exits 1 (its idle and attack poses are one picture in every direction)

#### Scenario: Attack glow
- **WHEN** a Dragoon attacks
- **THEN** its charge glow builds on its front as in the original, in every direction

### Requirement: Mirrored frames are placed mirrored
A frame drawn mirrored (a unit facing the viewer's left) SHALL be placed at the mirror image of its offset in the
sprite box, as in the original game, for sprites, eye-level sprites and turrets. A turret SHALL sit at its hull's
turret point in every direction. Verified by `fp_fogtest`: Siege Tanks facing east and west, seen side-on, have hull
and turret boxes that mirror each other about the unit's position, within 1 px.

#### Scenario: A tank facing left
- **WHEN** a Siege Tank faces west and is seen from the south
- **THEN** its turret sits over the back half of its hull, as it does facing east, mirrored

#### Scenario: Any unit facing left
- **WHEN** a unit faces west and is seen from the south
- **THEN** its picture's box is the mirror image, about the unit's position, of its box facing east

### Requirement: Cleaned eye-level files have no fragments the original lacks
The eye-level Zergling, Firebat and Siege Tank hull SHALL have no frame with a loose piece or speck its original frame
lacks (`relief_check.py` exits 0). The Firebat's visor SHALL have at most 3 red pixels inside its outline in any
frame (`relief_check.py --visor` exits 0; there were up to 22). Zergling and Firebat: slivers under 3 px SHALL be gone
where the render was unsure. Tank hull, seen front or back: bottom-outline notches under 9 px SHALL be closed
(`anim_tidy.py --treads 9`). Local data; the look is a play check.

#### Scenario: Under the Zergling
- **WHEN** a Zergling is seen side-on at eye level
- **THEN** nothing floats apart from its body, and no strands hang under its belly or tail

#### Scenario: The Firebat's visor
- **WHEN** a Firebat faces the viewer at eye level, in any direction its visor shows
- **THEN** the visor is green, without red fragments inside it

#### Scenario: The tank's treads
- **WHEN** a Siege Tank faces the viewer, or away, at eye level
- **THEN** its treads reach down solid, with no gaps along their lower edge, and the gap under its hull stays open

### Requirement: Eye-level frames can be edited by hand
`tools/sprite3d/anim_frames.py export` SHALL write every frame of an eye-level file as PNGs: picture and player-colour
mask, on one canvas aligned on the unit's position, by direction and pose. `import` SHALL write the file back with
the edited frames where they were drawn and every other frame byte for byte. Verified by `anim_frames.py selftest
ANIM` (local data): an unedited round trip changes no pixel, and one edited frame changes only that frame.

#### Scenario: An unedited round trip
- **WHEN** a Zergling's eye-level file is exported and imported with nothing edited
- **THEN** every frame of the new file decodes to the same pixels as before

#### Scenario: One frame edited
- **WHEN** a few pixels of one exported frame are erased and the folder is imported
- **THEN** only that frame differs, by those pixels, and the unit stands where it stood
