## ADDED Requirements

### Requirement: Fenix's Vanguard
The mission SHALL play as Raynor's Raiders does, from the Protoss side: Fenix (the hero Zealot) with three Zealots and two
Dragoons, Protoss support, against a Zerg nest; its Hatchery's death is Victory, Fenix's death a failure. Verified by
`fp_trigtest` (a scripted playthrough) and its window self-test.

#### Scenario: Played through
- **WHEN** the crossing is cleared and the Hatchery destroyed
- **THEN** Scouts are granted as the airstrike and the mission ends in Victory

### Requirement: Hunter Killer
The mission SHALL play as Raynor's Raiders does, from the Zerg side: the Hunter Killer (the hero Hydralisk, which
burrows) with four Zerglings and two Hydralisks, Zerg support, against a Terran outpost (a Command Center and a
Missile Turret) sending Marines; the Command Center's death is Victory, the Hunter Killer's a failure. Verified by
`fp_trigtest` (a scripted playthrough) and its window self-test.

#### Scenario: Played through
- **WHEN** the crossing is cleared and the Command Center destroyed
- **THEN** Mutalisks are granted as the airstrike and the mission ends in Victory
