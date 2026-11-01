# Spec Delta

## ADDED Requirements

### Requirement: Entries name a squad
Each entry SHALL name a squad (Escort, Alpha or Bravo; Bravo by default), and units made for it join that squad.
Verified by `fp_dirtest`.

#### Scenario: Tanks for Alpha
- **WHEN** "Siege Tank x2" is listed for Alpha
- **THEN** both tanks join Alpha

### Requirement: Placements by hand
The director SHALL take a building and a tile from the player (Bunker or Missile Turret), build its requirements first,
then have an SCV build it on that tile. A placement that cannot go there any more is dropped with a message. Verified by
`fp_dirtest`.

#### Scenario: A Bunker on the ramp
- **WHEN** the player places a Bunker on a buildable tile and has a Barracks
- **THEN** a Bunker goes up on that tile
