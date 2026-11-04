## MODIFIED Requirements

### Requirement: Counts for production
Picking a unit in Produce SHALL ask how many: 1-9, or 0 for 10. Shift held with the digit SHALL make it a maintain
entry. The entry goes to the end of the production list for the squad chosen under Squads ("new units join", Bravo by
default). Produce SHALL list every combat unit of the player's race the director can make, plus "remove the last
entry". Verified by `fp_dirtest` and the skirmish window self-tests.

#### Scenario: Marines for Alpha
- **WHEN** the player chooses "new units join Alpha", then presses C, 1 (Produce), A (Marine) and 6
- **THEN** the list ends with "Marine x6" for Alpha

#### Scenario: Keep Medics
- **WHEN** the player picks Medic and presses Shift+4
- **THEN** the list ends with a maintain entry of 4 Medics

#### Scenario: Zerglings for a Zerg player
- **WHEN** a Zerg player presses C, 1, A and 4
- **THEN** the list ends with "Zergling x4"

### Requirement: Research and upgrades
Research SHALL list every research of the player's race, and Upgrades every upgrade of it. Picking one adds it to the
production list. For an upgrade, that is the level after the player's current or listed one. A research that is
researched or listed, or an upgrade whose last level is reached or listed, SHALL be shown as not available and SHALL
NOT be added. Verified by the skirmish window self-tests.

#### Scenario: Stim Packs twice
- **WHEN** the player picks Stim Packs, then picks it again
- **THEN** the list holds one Stim Packs entry and a message says it is researched or listed already

#### Scenario: Infantry Weapons twice
- **WHEN** the player picks Infantry Weapons twice
- **THEN** the list holds Infantry Weapons level 1, then level 2
