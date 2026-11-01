# Spec Delta

## MODIFIED Requirements

### Requirement: Weapon tuning
`--fire-rate N` SHALL scale the hero's weapon cooldown down and `--range N` its range up, in percent of the StarCraft
data (10..1000, default 200 each; other values are refused at start). In wave and multiplayer games the hero's own
weapon entry is tuned, once per weapon type. In a mission, where other units share the hero's weapon, the tuning applies
to the hero's shots alone and the weapon data stays unchanged. Verified by `fp_fpstest` and `fp_trigtest`.

#### Scenario: Defaults
- **WHEN** the hero is spawned with the default tuning
- **THEN** its weapon cooldown is shorter than the data's and its range reaches at least 300 px

#### Scenario: Out of range
- **WHEN** the game is started with `--fire-rate 5`
- **THEN** it refuses to start and says the value must be 10..1000

#### Scenario: A Marine hero among Marines
- **WHEN** a mission's hero is a Marine and the enemy has Marines
- **THEN** the hero reaches twice the Gauss Rifle's range and the enemy Marines keep the Gauss Rifle's own range
