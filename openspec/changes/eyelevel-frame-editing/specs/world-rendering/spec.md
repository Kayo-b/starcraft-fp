## ADDED Requirements

### Requirement: Eye-level frames can be edited by hand
`tools/sprite3d/anim_frames.py export` SHALL write every frame of an eye-level file as PNGs: picture and player-colour
mask, on one canvas aligned on the unit's position, by direction and pose. `import` SHALL write the file back with
the edited frames where they were drawn and every other frame byte for byte. Verified by `anim_frames.py selftest
ANIM` (local data): an unedited round trip changes no pixel, and one edited frame changes only that frame.

#### Scenario: An unedited round trip
- **WHEN** a Zergling's eye-level file is exported and imported with nothing edited
- **THEN** every frame of the new file decodes to the same pixels as before

#### Scenario: One frame edited
- **WHEN** a few pixels of one exported frame are erased and the folder is imported
- **THEN** only that frame differs, by those pixels, and the unit stands where it stood

## MODIFIED Requirements

### Requirement: Cleaned eye-level files have no fragments the original lacks
The eye-level Zergling, Firebat and Siege Tank hull SHALL have no frame with a loose piece or speck its original frame
lacks (`relief_check.py` exits 0). The Firebat's visor SHALL have at most 3 red pixels inside its outline in any
frame (`relief_check.py --visor` exits 0; there were up to 22). Zergling and Firebat: slivers under 3 px SHALL be gone
where the render was unsure. Tank hull, seen front or back: bottom-outline notches under 9 px SHALL be closed
(`anim_tidy.py --treads 9`). Local data; the look is a play check.

#### Scenario: Under the Zergling
- **WHEN** a Zergling is seen side-on at eye level
- **THEN** nothing floats apart from its body, and no strands hang under its belly or tail

#### Scenario: The Firebat's visor
- **WHEN** a Firebat faces the viewer at eye level, in any direction its visor shows
- **THEN** the visor is green, without red fragments inside it

#### Scenario: The tank's treads
- **WHEN** a Siege Tank faces the viewer, or away, at eye level
- **THEN** its treads reach down solid, with no gaps along their lower edge, and the gap under its hull stays open
