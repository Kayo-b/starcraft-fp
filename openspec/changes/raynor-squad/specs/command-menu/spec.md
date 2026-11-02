## MODIFIED Requirements

### Requirement: The pages
In a mission the first page SHALL be the support calls: 1 scan, 2 supply drop, 3 airstrike, the same numbers as the
direct keys. A mission with a squad SHALL add 4 Squad, a lettered page: A Follow me, B Attack here, C Move here, D Hold.
In skirmish and multiplayer games the first page SHALL be Produce, Research, Upgrades, Squads, Build and Expand, with
Support last when the game has support calls. Verified by the mission and skirmish window self-tests.

#### Scenario: Airstrike from the menu
- **WHEN** in a mission the player presses C, then 3
- **THEN** an airstrike is called at the floor point under the crosshair

#### Scenario: The squad moves where the crosshair is
- **WHEN** in Raynor's Raiders the player presses C, 4, then C with the crosshair on the floor
- **THEN** the squad's order is "move" to that point, and the menu closes
