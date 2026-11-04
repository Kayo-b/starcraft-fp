## ADDED Requirements

### Requirement: Mirrored frames are placed mirrored
A frame drawn mirrored (a unit facing the viewer's left) SHALL be placed at the mirror image of its offset in the
sprite box, as in the original game, for sprites, eye-level sprites and turrets. A turret SHALL sit at its hull's
turret point in every direction. Verified by `fp_fogtest`: Siege Tanks facing east and west, seen side-on, have hull
and turret boxes that mirror each other about the unit's position, within 1 px.

#### Scenario: A tank facing left
- **WHEN** a Siege Tank faces west and is seen from the south
- **THEN** its turret sits over the back half of its hull, as it does facing east, mirrored

#### Scenario: Any unit facing left
- **WHEN** a unit faces west and is seen from the south
- **THEN** its picture's box is the mirror image, about the unit's position, of its box facing east

### Requirement: Cleaned eye-level files have no fragments the original lacks
The eye-level Zergling, Firebat and Siege Tank hull SHALL have no frame with a loose piece or speck its original frame
lacks (`relief_check.py` exits 0). The Firebat's visor SHALL have at most 3 red pixels inside its outline in any
frame (`relief_check.py --visor` exits 0; the encoder's block error; there were up to 22). Slivers under 3 px wide
SHALL be gone where the render was unsure. Verified on local data; the look is a play check.

#### Scenario: Under the Zergling
- **WHEN** a Zergling is seen side-on at eye level
- **THEN** nothing floats apart from its body, and no strands hang under its belly or tail

#### Scenario: The Firebat's visor
- **WHEN** a Firebat faces the viewer at eye level, in any direction its visor shows
- **THEN** the visor is green, without red fragments inside it
