## ADDED Requirements

### Requirement: Trigger utility AI scripts
The engine SHALL run all 34 trigger utility AI scripts in Run AI Script and Run AI Script At Location: shared vision
on/off (`+Vi0`..`+Vi7`, `-Vi0`..`-Vi7`), suicide (`Suic`, `SuiR`), rescue passive (`Rscu`), diplomacy (`Enmy`, `Ally`),
bunkers and transports (`EnBk`, `EnTr`, `ExTr`), patrol (`StTg`, `StPt`), Junk Yard Dog (`JYDg`), Dark Templar move and
harass (`MvTe`, `HaHe`), spells (`NuHe`, `DWHe`, `ReHe`), and AI hints (`ClrC`, `VluA`). Verified by `fp_trigtest` and
the parity maps.

#### Scenario: Suicide mission
- **WHEN** player 8 runs `Suic` with a Zergling at B and player 1 has a Marine at A
- **THEN** the Zergling attack-moves to A and engages the Marine

#### Scenario: Rescue passive
- **WHEN** player 8 runs `Rscu` with a Marine at B and player 1 walks a Marine to B
- **THEN** player 8 does not attack and player 1 takes control of player 8's Marine

#### Scenario: Bunker and transport
- **WHEN** player 8 runs `EnBk` at A with a Bunker at B, or `EnTr` at A and `ExTr` at B with a Dropship
- **THEN** the infantry enter the Bunker or board the Dropship and unload at B

#### Scenario: Patrol target and order
- **WHEN** a trigger runs `StPt` at A and `StTg` at B (in either order)
- **THEN** player 8's units at A patrol between A and B

#### Scenario: Spells
- **WHEN** player 8 runs `NuHe`, `DWHe` or `ReHe` at a location with a ready Ghost/Silo, Corsair or Arbiter
- **THEN** the caster launches the nuke, casts Disruption Web, or recalls friendly units from the location

## MODIFIED Requirements

### Requirement: Unit actions
The engine SHALL run Create Unit, Create Unit with Properties, Kill Unit, Kill Unit at Location, Remove Unit, Remove Unit
at Location, Move Unit, Move Location, Order, Give Units to Player, Set Invincibility, Modify Unit Hangar Count (Carriers,
Reavers and Nuclear Silos) and Modify Unit Hit Points, Energy, Shield Points and Resource Amount. Verified by
`fp_trigtest`.

#### Scenario: Create and order
- **WHEN** a trigger creates 3 Zerglings for player 8 at location A and orders them to attack-move to location B
- **THEN** 3 Zerglings stand in A for player 8 and have attack-move orders toward B's centre

#### Scenario: Remove does not count as a death
- **WHEN** a trigger removes a unit
- **THEN** its owner's death count for that type does not change, while Kill Unit does change it

#### Scenario: A Carrier's hangar
- **WHEN** a trigger adds 4 to the hangar count of player 1's Carrier at A
- **THEN** the Carrier holds 4 Interceptors and launches them when it attacks

#### Scenario: A Nuclear Silo's hangar
- **WHEN** a trigger adds 1 to the hangar count of player 8's Nuclear Silo at A
- **THEN** the Silo holds a ready Nuclear Missile that a Ghost can launch

### Requirement: Unsupported triggers are reported, not fatal
A map using a condition or action this engine does not support SHALL load and play. Each unsupported kind is listed
once when the map loads (on the console and the HUD). Such a condition is false, and such an action is skipped (Set
Doodad State among them: OpenBW runs no traps or doors). Verified by `fp_trigtest` (a map with an unsupported condition
and action loads, and its supported triggers run).

#### Scenario: Unsupported action
- **WHEN** a trigger has "Run AI Script" with a campaign or melee script (such as `TMCu`) followed by "Set Switch 3"
- **THEN** the map loads, the AI script is reported as unsupported, and switch 3 is set

### Requirement: Trigger state is part of the game state
Switches, death and kill counts, the countdown timer, each trigger's progress and active trigger AI script state
(suicide mode, rescue passive, patrol targets and Junk Yard Dog units) SHALL be included in the per-frame state hash, so
two runs given the same input agree and differences are caught. Verified by `fp_trigtest`.

#### Scenario: Determinism
- **WHEN** a parity map runs twice headless
- **THEN** both runs have the same state hash on every frame
