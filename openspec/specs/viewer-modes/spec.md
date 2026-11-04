# viewer-modes Specification

## Purpose
The ways to be in the first-person world without an FPS hero: watching a StarCraft replay from inside it, walking a
map, playing a live sandbox by selecting, ordering and possessing units, and circling one unit to inspect it.

## Requirements

### Requirement: Watching a replay from inside the world
`--replay FILE` SHALL play a StarCraft replay with a free first-person camera and no orders. `--start-frame N` skips
ahead; `./run.sh` with no mode watches the bundled demo replay from frame 6000. Verified by the replay window
self-test.

#### Scenario: Default run
- **WHEN** `./run.sh` runs without arguments
- **THEN** the demo replay plays from frame 6000 with the free camera

### Requirement: Free camera controls
The free camera SHALL turn with the mouse and move with WASD (Shift runs), and SHALL never stand where OpenBW's
terrain is unwalkable for it. ESC releases and captures the mouse, Q quits, F12 saves a screenshot. Verified by the
replay window self-test (walk, look) and `--autotest` (walls stop the camera where the simulation does).

#### Scenario: Turning
- **WHEN** the mouse moves by the amount for 30 degrees
- **THEN** the camera turns 30 degrees

#### Scenario: Walking into a wall
- **WHEN** the camera is pushed east into terrain the simulation says is unwalkable
- **THEN** it stops at the last standable position before it

### Requirement: Replay and sandbox controls
TAB SHALL follow the next unit; P SHALL pause; `=` and `-` SHALL change the simulation speed (`--sim-speed` sets it);
R SHALL restart. Verified by the replay window self-test (follow, pause, restart).

#### Scenario: Pause
- **WHEN** the player presses P while watching a replay
- **THEN** the simulation stops advancing until P is pressed again

### Requirement: A map with neutral units only
`--map FILE` SHALL load a map with its neutral units only (minerals, geysers, critters, scenery) and the free camera.
Map names that are not files SHALL be looked up in the StarCraft maps folder, with or without `.scm`/`.scx`.
Play check.

#### Scenario: Map by name
- **WHEN** `./run.sh --map "(2)The Small Divide"` runs
- **THEN** that map from the maps folder loads with its neutral units

### Requirement: The live sandbox
`--game MAP` without `--fps` SHALL start a melee game in which the player has one base and a second base sits idle
(there is no AI). The game SHALL be deterministic: two identical sessions end in the same state. Verified by
`fp_gametest`.

#### Scenario: Determinism
- **WHEN** the same sandbox session runs twice
- **THEN** both end in the same state

### Requirement: Commanding from first person in the sandbox
In the sandbox, LMB SHALL select the unit under the crosshair (Shift adds) and RMB SHALL give it a smart order at the
crosshair (move, attack, gather, rally). T SHALL train a worker and Y a combat unit at the selected building. B SHALL
build a supply building at the crosshair floor point. X SHALL stop. Verified by the sandbox window self-test and
`fp_gametest`.

#### Scenario: Training an SCV
- **WHEN** the player selects the Command Center under the crosshair and presses T
- **THEN** an SCV is queued and 50 minerals are spent

#### Scenario: Gathering
- **WHEN** an SCV is ordered onto a mineral field
- **THEN** the player's minerals rise

#### Scenario: Building a Supply Depot
- **WHEN** an SCV is selected, the crosshair is on a valid site and the player presses B
- **THEN** a Supply Depot is placed there

### Requirement: Possessing a unit
E SHALL possess the selected unit (the camera rides it, and WASD drives it through orders) and release it again.
Releasing W SHALL stop it. Verified by the sandbox window self-test.

#### Scenario: Driving an SCV
- **WHEN** the player possesses an SCV and holds W, then releases it
- **THEN** the SCV moves while W is held and stops after

### Requirement: Inspect camera
`--inspect` SHALL show one unit (a Marine; `--inspect-unit ID` another) standing still on a bare map, facing south
with its turret, if it has one, facing the same way, the camera circling it, and no crosshair, marks or orders. W/S
and the wheel set the distance, A/D or the mouse orbit, Space stops the circling, Up/Down set the eye height, L
toggles eye-level sprites. Verified by the inspect window self-test (`tools/playtests.sh`: a Marine and a Siege Tank).

#### Scenario: Default inspect
- **WHEN** `./run.sh --inspect` runs
- **THEN** one Marine stands still at the start location and the camera circles it at the orbit distance

#### Scenario: Inspect controls
- **WHEN** the player presses Space, then holds W, then Up
- **THEN** the circling stops, the camera closes in, and the eye rises

#### Scenario: Inspecting a Siege Tank
- **WHEN** `./run.sh --inspect --inspect-unit 5` runs
- **THEN** the tank's turret faces south with its hull, its barrels over the front
