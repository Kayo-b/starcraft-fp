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
