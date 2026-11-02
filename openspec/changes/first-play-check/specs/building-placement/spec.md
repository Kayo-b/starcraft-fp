# Spec Delta

## MODIFIED Requirements

### Requirement: Footprint at the crosshair
Choosing Bunker or Missile Turret in the command menu's Build page SHALL show that building's footprint on the floor at
the crosshair, green where it can be placed (OpenBW's placement rule for the player) and red where not. The view keeps
turning with the mouse. Verified by the skirmish window self-test.

#### Scenario: Ghost
- **WHEN** the player picks Bunker with the crosshair on open buildable ground
- **THEN** a green footprint is drawn there
