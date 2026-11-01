# hero-movement Specification

## Purpose
Moves the player's first-person hero through the world, either through StarCraft orders or by free movement, in a
way that stays identical in both games of a multiplayer match and in recordings.

## Requirements

### Requirement: Order-driven movement is the FPS default
With `--fps` and no movement option, WASD SHALL issue short StarCraft move orders in the direction the camera faces,
with OpenBW's pathing and collision, and RMB SHALL be a smart order at the crosshair (move to the floor point, or
attack the unit). `--speed N` scales the hero unit's speed (percent, default 90; values below 10 are raised to 10,
and there is no upper limit). `fp_fpstest` checks the scaling; order-driven walking itself is a play check.

#### Scenario: Speed scaling
- **WHEN** the hero is spawned with the default `--speed`
- **THEN** its top speed is 90% of its unit type's speed

#### Scenario: RMB on the floor
- **WHEN** the player right-clicks with the crosshair on a reachable floor point
- **THEN** the hero is ordered to move there

### Requirement: Free movement drives the hero directly
With `--fps-move-shoot`, WASD SHALL drive the hero without orders: top speed 192 px/s, acceleration 2000 px/s²,
friction e^(-8t) without input, at rest below 2 px/s; `--speed` does not change it. The hero moves in any direction,
slides along walls per axis, and never leaves walkable ground. Verified by `fp_fpstest`.

#### Scenario: Walking in every direction
- **WHEN** the hero walks a path that turns through every direction
- **THEN** it moves along it and no position on it is unwalkable (0 violations)

#### Scenario: Speed ramps up
- **WHEN** the player holds a direction from rest
- **THEN** the hero's speed rises toward the 192 px/s cap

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
view moves on the key press. The simulation SHALL end up exactly there. Verified by `fp_nettest` (camera position
compared with the simulation on every frame, 0 off).

#### Scenario: Predicted view matches the simulation
- **WHEN** a player walks in a networked game with a latency of 2 frames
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
