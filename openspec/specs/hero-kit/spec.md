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
For a Marine or Firebat hero, G SHALL use Stim Packs under StarCraft's rule (the research, or a hero unit; more than
10 HP). It costs 10 HP and lasts as long as StarCraft's stim. While stimmed, the hero's shots cool down in half the time
and its free-movement top speed is 1.5 times its normal one. G without the research says so. Verified by `fp_trigtest`
and the squad mission's window self-test.

#### Scenario: Stimmed
- **WHEN** a Marine hero with Stim Packs researched and 40 HP presses G
- **THEN** it has 30 HP, it is stimmed, and its top speed and fire rate go up while the stim lasts

#### Scenario: Not researched
- **WHEN** the player has not researched Stim Packs and the hero is a plain Marine pressing G
- **THEN** nothing happens and the HUD says Stim Packs are not researched

#### Scenario: A hero needs no research
- **WHEN** Jim Raynor presses G in a mission without the research
- **THEN** he is stimmed

### Requirement: Ghost cloak
For a mission hero that is a Ghost (Terran_Ghost, Sarah Kerrigan, Alexei Stukov, Samir Duran), G SHALL cloak it and G
again decloak it, with StarCraft's Personnel Cloaking: the research (heroes need none), the tech's energy (25), the
energy drain while cloaked, the cloak ending at zero. Only detectors see the hero then. G without the research or the
energy says why. Verified by `fp_fpstest` and the Ghost window self-test.

#### Scenario: Cloaked
- **WHEN** Kerrigan with 200 energy presses G and an enemy Marine stands 90 px away
- **THEN** she has 175 energy or less, it keeps draining, and the Marine does not shoot her

#### Scenario: Detected
- **WHEN** an enemy Missile Turret stands beside the cloaked hero
- **THEN** the hero is detected and the Marine shoots it

### Requirement: Caster hero HUD
For a hero with energy (the Ghost), the HUD SHALL show an energy bar with its value, and CLOAKED and SCOPE while they
are on. Verified by the Ghost window self-test (screenshot).

#### Scenario: Cloaked and scoped
- **WHEN** a Ghost hero is cloaked with its scope up
- **THEN** the HUD reads "Energy N / M   CLOAKED   SCOPE"

### Requirement: Sniper scope
For a Ghost hero, Z SHALL raise the sniper scope and Z again lower it. While it is up, the hero's shots SHALL deal 300%
damage at 150% range and cool down 200% as long, and the hero SHALL walk at 50% of its top speed (`Fps::kScopeDamage`,
`kScopeRange`, `kScopeCooldown`, `kScopeSpeed`). It is a command. Death or commanding from above lowers it. Z for another
hero says only a Ghost has one. Verified by `fp_fpstest` and the Ghost window self-test.

#### Scenario: A scoped shot
- **WHEN** a Ghost hero scopes and shoots an enemy Marine 200 px away
- **THEN** the Marine loses three times the rifle's damage (40 -> 10 HP)

#### Scenario: The cost
- **WHEN** the scope is up
- **THEN** a shot's cooldown is twice the unscoped one, and the hero's top speed is half

### Requirement: Scope view
While the scope is wanted, the view SHALL zoom to a third of its field of view (`kScopeZoom` 3, in `fp_play.cpp`), with
mouse turning as much finer, behind a round black mask with cross hairs. The zoom follows the key at once. Verified by
the Ghost window self-test.

#### Scenario: Zoomed
- **WHEN** Z raises the scope with `--fov 66`
- **THEN** the view's field of view is 22 degrees, and back to 66 when Z lowers it
