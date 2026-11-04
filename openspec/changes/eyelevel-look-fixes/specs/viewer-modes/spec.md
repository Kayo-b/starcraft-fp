## MODIFIED Requirements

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
