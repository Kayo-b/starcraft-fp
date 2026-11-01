# hero-kit Specification

## Purpose
What the mission's hero carries and can do beyond its StarCraft unit: tuning set by the mission author, healing, and
the unit's own Stim Packs, so a lone Marine can be made fit for a spec-ops mission.

## Requirements

### Requirement: Kit tuning from directives
`fp: fire_rate P`, `fp: range P` and `fp: damage P` SHALL set the hero's fire rate, range and damage in percent of its
weapon's data (10..1000), for its own shots only. `--fire-rate` and `--range` give the starting values (default 200
each); damage starts at 100. A directive replaces the value it names. Verified by `fp_trigtest`.

#### Scenario: Damage
- **WHEN** the hero's Gauss Rifle (6 damage) fires at an unarmoured Zergling after "fp: damage 150"
- **THEN** the Zergling loses 9 HP

### Requirement: Healing
`fp: heal` SHALL restore the hero's hit points (and shields) to full. Verified by `fp_trigtest`.

#### Scenario: Heal
- **WHEN** the hero is at 10 HP and a trigger runs "fp: heal"
- **THEN** the hero is at full HP

### Requirement: Stim Packs
G SHALL use Stim Packs on the hero when its unit can, under StarCraft's rule: the player has researched Stim Packs and
the hero has more than 10 HP. It costs 10 HP and lasts as long as StarCraft's stim. While stimmed, the hero's shots cool
down in half the time and its free-movement top speed is 1.5 times its normal one. G without the research says so. Verified
by `fp_trigtest`.

#### Scenario: Stimmed
- **WHEN** a Marine hero with Stim Packs researched and 40 HP presses G
- **THEN** it has 30 HP, it is stimmed, and its top speed and fire rate go up while the stim lasts

#### Scenario: Not researched
- **WHEN** the player has not researched Stim Packs and presses G
- **THEN** nothing happens and the HUD says Stim Packs are not researched
