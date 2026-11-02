## ADDED Requirements

### Requirement: A mission's squad
In a mission, the local player's combat units standing in a location named "FP Squad" when it starts SHALL form the
hero's squad (Alpha). It follows the hero from the start and takes follow me, attack here, move here and hold. No other
unit SHALL join it on its own. A mission without "FP Squad", or with nobody of the player's in it, has no squad.
Verified by `fp_trigtest` and the squad mission's window self-test.

#### Scenario: Following
- **WHEN** Raynor walks 450 px away from his squad of five Marines and a Medic
- **THEN** within 12 s at least five of them are within 260 px of him

#### Scenario: Orders
- **WHEN** the squad is ordered to hold, then to attack the crossing
- **THEN** its members hold position, then attack-move until they reach the crossing
