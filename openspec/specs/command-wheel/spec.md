# command-wheel Specification

## Purpose
The radial menu the hero commands through without leaving first person (decision G1). Here it carries the support
calls; squads and production join it later.

## Requirements

### Requirement: Opening the wheel
Holding C in the hero's first-person view SHALL open the command wheel around the crosshair. It notes the floor point
the crosshair is on as the target. While it is open, the mouse moves the selection instead of the camera, and the hero
keeps moving with WASD. Verified by the mission window self-test.

#### Scenario: Open
- **WHEN** the player holds C with the crosshair on the floor
- **THEN** the wheel is drawn and the camera stops turning with the mouse

### Requirement: Picking and confirming
The wheel SHALL show its entries evenly around the centre, the first one up. In a mission they are the support calls
(scan up, drop lower right, airstrike lower left), each with its charges. In skirmish and multiplayer games they are the
branches Squads, Produce, Research, Build and Expand. Moving the mouse more than 30 px from the centre toward an entry
selects it. On a branch, LMB or releasing C opens its ring. On an action, it acts at the noted target. With nothing
selected, releasing C closes the wheel. Verified by the mission and skirmish window self-tests.

#### Scenario: Airstrike from the wheel
- **WHEN** the player holds C in a mission, moves the mouse down and left, and releases C
- **THEN** an airstrike is called at the floor point the crosshair was on when the wheel opened

#### Scenario: A squad order through two rings
- **WHEN** the player opens Squads, then Alpha, then picks "attack here"
- **THEN** Alpha attack-moves to the floor point the crosshair was on when the wheel opened

### Requirement: Cancelling
RMB while the wheel is open SHALL step back one ring, and close the wheel at the first. Nothing is done. Verified by the
mission and skirmish window self-tests.

#### Scenario: Cancel
- **WHEN** the player opens the wheel, selects drop and presses RMB
- **THEN** the wheel closes and no drop is called

### Requirement: Producing from the wheel
The Produce ring SHALL list the Terran units. While one is selected, the mouse wheel sets the count (1-20, default 4) and
Shift held makes it a maintain entry. Confirming adds the entry to the end of the production list, for the squad chosen
under Squads → "new units join" (Bravo by default). The ring also has "remove last" to drop the list's last entry.
Research does the same for researches and upgrades. Verified by the skirmish window self-test.

#### Scenario: Marines for Alpha
- **WHEN** the player sets "new units join: Alpha", then picks Marine with the count at 6
- **THEN** the list ends with "Marine x6" for Alpha
