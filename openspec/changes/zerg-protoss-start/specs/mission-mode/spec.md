## ADDED Requirements

### Requirement: The map's races
A mission SHALL give each player the race its map sets (Zerg, Terran or Protoss). Only "user select" and "random"
SHALL become Terran. Verified by `fp_trigtest` (Fenix's Vanguard's player is Protoss and its calls are Protoss).

#### Scenario: A Protoss mission
- **WHEN** a map sets player 1 to Protoss and player 8 to Zerg
- **THEN** in the mission player 1 is Protoss and player 8 Zerg
