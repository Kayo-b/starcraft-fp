# building-placement Specification

## Purpose
The one kind of building the player places by hand from first person (decision G2): defences, where the hero wants
them.

## Requirements

### Requirement: Footprint at the crosshair
Choosing Bunker or Missile Turret in the command menu's Build page SHALL show that building's footprint on the floor at
the crosshair, green where it can be placed (OpenBW's placement rule for the player) and red where not. The view keeps
turning with the mouse. Verified by the skirmish window self-test.

#### Scenario: Ghost
- **WHEN** the player picks Bunker with the crosshair on open buildable ground
- **THEN** a green footprint is drawn there

### Requirement: Placing
LMB on a valid spot SHALL place it: the director builds what the building needs first (a Barracks for a Bunker, an
Engineering Bay for a turret), then sends the nearest SCV to build it on that spot. RMB SHALL cancel. A red spot SHALL be
refused with a message. Verified by `fp_dirtest` (the building goes up on the chosen tile) and the skirmish self-test.

#### Scenario: A turret without an Engineering Bay
- **WHEN** the player places a Missile Turret and has no Engineering Bay
- **THEN** an Engineering Bay is built first, then the turret on the chosen spot
