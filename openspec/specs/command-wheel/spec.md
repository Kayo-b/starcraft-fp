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
The wheel SHALL show its entries around the centre (support: scan up, drop lower right, airstrike lower left), each with
its charges. Moving the mouse more than 30 px from the centre toward an entry selects it. Releasing C, or LMB, makes that
call at the noted target. With nothing selected, releasing C closes the wheel without a call. Verified by the mission
window self-test.

#### Scenario: Airstrike from the wheel
- **WHEN** the player holds C, moves the mouse down and left, and releases C
- **THEN** an airstrike is called at the floor point the crosshair was on when the wheel opened

### Requirement: Cancelling
RMB while the wheel is open SHALL close it without a call. Verified by the mission window self-test.

#### Scenario: Cancel
- **WHEN** the player opens the wheel, selects drop and presses RMB
- **THEN** the wheel closes and no drop is called
