## MODIFIED Requirements

### Requirement: Cleaned eye-level files have no fragments the original lacks
The eye-level Zergling, Firebat and Siege Tank hull SHALL have no frame with a loose piece or speck its original frame
lacks (`relief_check.py` exits 0). The Firebat's visor SHALL have at most 3 red pixels inside its outline in any
frame (`relief_check.py --visor`). Unsure slivers under 3 px SHALL be gone from the Zergling and the Firebat; the
tank's treads SHALL reach the ground line front and back (`anim_tidy.py --treads 26`). Local data; play check.

#### Scenario: Under the Zergling
- **WHEN** a Zergling is seen side-on at eye level
- **THEN** nothing floats apart from its body, and no strands hang under its belly or tail

#### Scenario: The Firebat's visor
- **WHEN** a Firebat faces the viewer at eye level, in any direction its visor shows
- **THEN** the visor is green, without red fragments inside it

#### Scenario: The tank's treads
- **WHEN** a Siege Tank faces the viewer, or away, at eye level
- **THEN** its treads reach down to the floor it stands on, solid, and the gaps under its hull and engine stay open
