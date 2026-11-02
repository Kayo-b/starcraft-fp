## ADDED Requirements

### Requirement: Every hostile player's units are targets
The hero's targets SHALL be the units of every player its player is not allied with (StarCraft's alliance table, which
Set Alliance Status changes), not only the game's first enemy. Units of allied players and neutral units SHALL NOT be
targets, and a shot command at one SHALL do nothing in the simulation. The HUD SHALL call an allied player's unit
"allied". Verified by `fp_fpstest`.

#### Scenario: A second enemy player
- **WHEN** a unit of a third player, not the game's first enemy, stands in range and the hero fires at it
- **THEN** it is a target and takes the damage

#### Scenario: An ally
- **WHEN** the hero's player is allied with the enemy player
- **THEN** that player's units are no targets and `fire()` takes no shot

### Requirement: The weapon fits the target
The hero SHALL fire its air weapon at flyers and its ground weapon at everything else, with that weapon's range. A
target its unit has no weapon for SHALL NOT be a target. One cooldown SHALL cover both weapons, and the weapon tuning
SHALL scale both. Verified by `fp_fpstest`.

#### Scenario: No air weapon
- **WHEN** the hero is a Zealot (Fenix) and a Mutalisk and a Zergling stand near it
- **THEN** the Mutalisk is no target and the Zergling is one
