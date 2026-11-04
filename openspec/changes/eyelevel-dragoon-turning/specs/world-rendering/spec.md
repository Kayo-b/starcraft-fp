## ADDED Requirements

### Requirement: The eye-level Dragoon turns to its heading
The eye-level Dragoon SHALL show its body turned to its heading relative to the viewer, in idle, walk and attack.
In each pose the 17 directions SHALL be different pictures; where the front view is symmetric (0.8 or more,
`--sym`) the side view's symmetry SHALL be at least 0.15 below it (`--margin`). Verified by
`tools/sprite3d/turn_check.py ORIGINAL EYE` (the original fails it) and `relief_check.py` (local data).

#### Scenario: A Dragoon walking past
- **WHEN** a Dragoon walks across the hero's view at eye level
- **THEN** it is drawn side-on, its legs walking, not facing the hero

#### Scenario: The original art fails the check
- **WHEN** `turn_check.py` checks the original Dragoon sprite against itself
- **THEN** it exits 1 (its idle and attack poses are one picture in every direction)

#### Scenario: Attack glow
- **WHEN** a Dragoon attacks
- **THEN** its charge glow builds on its front as in the original, in every direction
