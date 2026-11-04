## MODIFIED Requirements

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
