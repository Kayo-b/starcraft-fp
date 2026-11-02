## ADDED Requirements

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
