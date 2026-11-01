# hero-movement Specification

## Purpose
Moves the player's first-person hero through the world, either through StarCraft orders or by free movement, in a
way that stays identical in both games of a multiplayer match and in recordings.

## Requirements

### Requirement: Free movement drives the hero directly
In free movement, WASD SHALL drive the hero without orders: top speed 192 px/s at the default `--speed 90` (scaled in
proportion to `--speed`), acceleration 2000 px/s², friction e^(-8t) without input, at rest below 2 px/s. The hero
moves in any direction, slides along walls per axis, and never leaves walkable ground. Verified by `fp_fpstest`.

#### Scenario: Walking in every direction
- **WHEN** the hero walks a path that turns through every direction
- **THEN** it moves along it and no position on it is unwalkable (0 violations)

#### Scenario: Speed ramps up
- **WHEN** the player holds a direction from rest
- **THEN** the hero's speed rises toward the 192 px/s cap

#### Scenario: Faster with --speed
- **WHEN** the hero walks with `--speed 180`
- **THEN** its speed rises toward 384 px/s

### Requirement: Free movement goal at the crosshair
In free movement, RMB SHALL set an auto-walk goal at the crosshair's floor point; the hero steers to it and stops close
to it. Any WASD input SHALL cancel the goal. Verified by `fp_fpstest`.

#### Scenario: Reaching the goal
- **WHEN** the player right-clicks a floor point in free movement
- **THEN** the hero walks there and stops close to the point

### Requirement: Enemies cannot shove a free-moving hero
In free movement, the hero's position SHALL be changed only by its own movement. Enemy units pushing against it
SHALL NOT move it. Verified by `fp_fpstest`.

#### Scenario: Surrounded by enemies
- **WHEN** enemies press against the standing hero
- **THEN** its position is unchanged

### Requirement: Free movement is deterministic and synchronized
Free movement SHALL be computed once per simulation frame in integers, from the player's input sent as commands, so
two games given the same commands hold the same state on every frame. Every walking direction SHALL be representable,
including the one just west of north. Verified by `fp_fpstest` and `fp_nettest`.

#### Scenario: Two games, both heroes walking
- **WHEN** both players of a networked game walk and shoot in free movement
- **THEN** the two games hold the same state on every frame

#### Scenario: Direction 255
- **WHEN** the hero walks in the direction just west of north
- **THEN** it moves north-west at walking speed and is not braked

### Requirement: The camera does not wait for latency
In free movement, the player's own camera SHALL show the hero where the input still in flight will take it, so the
view moves on the key press. Where only terrain and still units stop the hero, the simulation SHALL end up exactly
there. A unit that moves into the hero's way meanwhile can make them differ for a frame, and the camera then follows
the simulation. Verified by `fp_nettest` (camera position compared with the simulation on every frame).

#### Scenario: Predicted view matches the simulation
- **WHEN** a player walks in open ground in a networked game with a latency of 2 frames
- **THEN** the position the camera showed for each frame equals the hero's simulated position on that frame

### Requirement: Units are drawn between simulation frames
The simulation moves units about 24 times a second. Each unit SHALL be drawn on its way between its last two
simulation positions. New units, gaps over 4 frames and jumps over 64 px are drawn where they are, without sliding.
Verified by `fp_fpstest`.

#### Scenario: A new unit
- **WHEN** a unit appears
- **THEN** it is drawn where it is, not on its way from somewhere else

#### Scenario: A hero put back
- **WHEN** a hero is moved back more than 64 px at once
- **THEN** it is drawn at its new position immediately

### Requirement: Out-of-hero cameras
With a hero, F and V SHALL both step out of it to command from the top-down view. There, V switches to the
first-person free camera instead. The hero keeps fighting on its own as a StarCraft unit meanwhile (it can be ordered
around), and F goes back into it. Verified by the FPS window self-test.

#### Scenario: Stepping out and back
- **WHEN** the player presses F in FPS mode, then F again
- **THEN** the view goes to the top-down camera, then back into the hero in first person

### Requirement: Free movement is the FPS default
With `--fps` and no movement option, the hero SHALL move by free movement. `--fps-move-shoot` SHALL still be accepted
and select the same. Both players of a multiplayer game SHALL use the same movement mode, which the start check
already compares. Verified by the FPS window self-test (free movement without options).

#### Scenario: No options
- **WHEN** FPS mode starts with only `--fps`
- **THEN** WASD drives the hero without move orders

### Requirement: Order-driven movement on request
With `--fps-order-move`, WASD SHALL issue short StarCraft move orders in the direction the camera faces, with OpenBW's
pathing and collision, and RMB SHALL be a smart order at the crosshair (move to the floor point, or attack the unit).
`--speed N` scales the hero unit's speed (percent, 10..1000, default 90; other values are refused at start).
`fp_fpstest` checks the scaling; order-driven walking itself is a play check.

#### Scenario: RMB on the floor
- **WHEN** the player right-clicks with the crosshair on a reachable floor point in order-driven mode
- **THEN** the hero is ordered to move there

### Requirement: The hero collides with buildings and other players' ground units
A free-moving hero SHALL NOT step into the bounding box of a building (any owner, mineral fields and geysers
included) or of another player's ground unit; it slides along them per axis. Its own player's units, flyers,
burrowed units and units that do not collide (workers carrying resources) SHALL NOT block it. A step that does not
enter a box the hero was not already in is allowed, so a hero overlapping a unit can always walk out. Verified by
`fp_fpstest`.

#### Scenario: Walking into a Supply Depot
- **WHEN** the hero walks straight at a Supply Depot
- **THEN** it stops at the Depot's edge and never overlaps its box

#### Scenario: Walking into an enemy
- **WHEN** the hero walks straight at an idle enemy Marine
- **THEN** it stops at the Marine's box

#### Scenario: Sliding along a building
- **WHEN** the hero walks diagonally into a building's side
- **THEN** it keeps moving along the side

#### Scenario: Own units
- **WHEN** the hero walks at one of its player's own SCVs
- **THEN** it walks through it
