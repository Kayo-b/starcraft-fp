# bundled-missions Specification

## Purpose
Missions that come with the project, defined in code over a stock map's terrain and written out as `.scm` files, so
there is something to play and a reference for authors writing their own in StarEdit.

## Requirements

### Requirement: Writing the missions
`build/missions DATA_DIR BASE_MAP [OUT_DIR]` SHALL write "fp outpost raid.scm" and "fp demo mission.scm" (default
`out/missions/`), built on the base map's terrain (Bottleneck). The files open in StarEdit and StarCraft 1.16.1, and they
hold Blizzard terrain, so they stay local. Verified by `fp_trigtest` (both load and play).

#### Scenario: Write
- **WHEN** `build/missions` runs with the stock Bottleneck
- **THEN** both files exist and load as missions

### Requirement: Outpost Raid
The mission SHALL play as the Ghost's spec-ops mission: insertion on the plains (a Ghost with Personnel Cloaking and
one scan), the ridge on the plateau (an airstrike granted), the outpost's relay turret destroyed (a drop granted, the
hero healed, the outpost hunting it), then the evac point for Victory. The hero's death fails it. Verified by
`fp_trigtest` (a scripted playthrough) and the Ghost window self-test.

#### Scenario: Played through
- **WHEN** the hero reaches the ridge, the turret is destroyed, and the hero reaches the evac point
- **THEN** each step's message appears, the airstrike and the drop are granted, and the mission ends in Victory

#### Scenario: Evac too early
- **WHEN** the hero reaches the evac point before the turret is destroyed
- **THEN** the mission goes on

#### Scenario: A Ghost
- **WHEN** the mission starts
- **THEN** the hero is a Ghost that can cloak, and the briefing names cloak (G) and scope (Z)

#### Scenario: The relay sees through the cloak
- **WHEN** the cloaked hero comes within the relay turret's detection range
- **THEN** the outpost's soldiers can see and shoot it

### Requirement: Raynor's Raiders
The mission SHALL play as: Jim Raynor (StarCraft's hero Marine, 200 HP and 18 damage) with his squad of five Marines
and a Medic, a supply drop and a scan; the crossing's Zerg pack cleared (an airstrike granted); three hunting Zerglings
from the nest every 40 s while the Hatchery stands; the Hatchery destroyed for Victory. Raynor's death fails it.
Verified by `fp_trigtest` (a scripted playthrough) and the squad mission's window self-test.

#### Scenario: Played through
- **WHEN** the crossing is cleared and the Hatchery destroyed
- **THEN** the airstrike is granted and the mission ends in Victory

#### Scenario: The nest answers
- **WHEN** 45 s pass with the Hatchery standing
- **THEN** three new Zerglings come from the nest, hunting Raynor

#### Scenario: Raynor falls
- **WHEN** Raynor dies
- **THEN** the mission fails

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
