# topdown-view Specification

## Purpose
The classic StarCraft top-down camera, available in every mode, drawn from the same HD art and the same snapshot of
the game as the first-person view, with the selection, orders and minimap needed to command from above.

## Requirements

### Requirement: V switches views in every mode
V SHALL switch between first person and the top-down view in every mode. `--topdown` SHALL start in the top-down view.
Verified by every window self-test plan (replay, sandbox, FPS, multiplayer, recordings).

#### Scenario: Toggle
- **WHEN** the player presses V in first person, then V again
- **THEN** the top-down view is shown, then first person again

### Requirement: Terrain and creep from the HD art
The ground SHALL be the map's HD tile art (at zoom 4, texel for texel). Creep SHALL be the tileset's creep tiles,
with edge frames spilling onto neighbouring tiles chosen from the 37 HD edge frames by the 256 neighbour patterns.
Every pixel of the frame SHALL be written. Verified by `fp_topdowntest`.

#### Scenario: Plain ground at zoom 4
- **WHEN** the view at zoom 4 shows ground away from units and creep
- **THEN** each pixel equals the map's HD tile texel at that point

#### Scenario: Creep edge
- **WHEN** a tile borders creep
- **THEN** the creep's edge art covers part of it

### Requirement: Sprites in StarCraft's drawing order
Every image of every sprite (shadows, turrets, overlays, bullets, remnants) SHALL be drawn in StarCraft's order:
elevation first, then further south later, flyers over ground units, turrets over their base. Verified by
`fp_topdowntest`.

#### Scenario: South over north
- **WHEN** two Zerglings stand one north of the other
- **THEN** the southern one is drawn later

#### Scenario: Flyer over ground
- **WHEN** an Overlord covers a Drone
- **THEN** the Overlord is drawn over it and a click there picks the Overlord

### Requirement: Both views agree
The top-down view SHALL show the same game snapshot as first person: units between simulation frames, the viewer's
fog of war, remembered buildings and cloaked-unit shimmer. Verified by `fp_topdowntest`.

#### Scenario: Fogged ground
- **WHEN** the top-down view is drawn for a viewer who has not explored an area
- **THEN** that area's ground is darker than without the fog of war

### Requirement: Camera controls
WASD, the arrows and the mouse at the window edge SHALL scroll; the wheel SHALL zoom about the mouse in steps 1, 1.5,
2, 3, 4; MMB SHALL drag the map. The camera SHALL stop at the map's edge. Verified by `fp_topdowntest` (edge) and the
replay self-test (scroll, zoom).

#### Scenario: Map corner
- **WHEN** the view is scrolled past the top-left corner
- **THEN** it stops with map point 0,0 at the view's corner

### Requirement: Selection
LMB SHALL select the player's unit under the mouse. A dragged box SHALL select the player's units in it, units before
buildings, at most 12. Selected units SHALL show selection circles (green own, red others, yellow neutral) and health
bars; the unit under the mouse shows a circle. Verified by `fp_topdowntest` and the sandbox self-test.

#### Scenario: Box over a base
- **WHEN** the player drags a box around their base with workers and a Command Center
- **THEN** the workers are selected and the Command Center is not

#### Scenario: Click on open ground
- **WHEN** the player clicks where no unit is drawn
- **THEN** nothing is picked

### Requirement: Orders from above
RMB SHALL give the selection a smart order at the mouse. B SHALL build a supply building at the mouse. E SHALL go
into the selected unit in first person. The sandbox self-test checks RMB (SCVs sent to the floor point); B and E from
above are untested.

#### Scenario: Move order
- **WHEN** the player right-clicks open ground with an SCV selected
- **THEN** the SCV is ordered to move there

### Requirement: Minimap
The top-down view SHALL show a minimap (terrain, unit dots, the view's rectangle). Clicking or dragging it moves the
view, and RMB on it orders the selection there. Verified by the replay self-test.

#### Scenario: Minimap click
- **WHEN** the player clicks the middle of the minimap
- **THEN** the view moves to the map's middle

### Requirement: Following in replays
In a replay, a click on a unit SHALL make the view follow it; scrolling or F lets go. Verified by the replay
self-test.

#### Scenario: Click to follow
- **WHEN** the player clicks a unit while watching a replay
- **THEN** the view follows that unit

### Requirement: Same pixels on any number of threads
The top-down frame SHALL be identical whether drawn on one thread or many. A 1280x800 frame SHALL take under 40 ms on
one thread and under 12 ms on all cores (currently ~11 and ~2.5 ms on 12 cores). Verified by `fp_topdowntest`.

#### Scenario: One thread versus seven
- **WHEN** the same view is drawn on 1 and on 7 threads
- **THEN** the frames are identical pixel for pixel
