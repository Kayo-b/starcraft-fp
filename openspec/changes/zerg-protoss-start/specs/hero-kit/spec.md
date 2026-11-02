## ADDED Requirements

### Requirement: Zerg burrow
For a Zerg hero that can burrow (StarCraft's Burrowing: the research or a hero unit), G SHALL burrow it and G again
unburrow it. Underground, it is hidden from all but detectors, and it SHALL neither move nor shoot. G pressed while it
is still burrowing SHALL bring it up once it is down. The HUD SHALL say BURROWED. Verified by `fp_fpstest` and the
Hunter Killer window self-test.

#### Scenario: Burrowed
- **WHEN** the Hunter Killer burrows beside an enemy Marine and the player walks and fires
- **THEN** the Marine does not see it, and it neither moves nor shoots

#### Scenario: Up again
- **WHEN** G is pressed again
- **THEN** it comes up and walks again

### Requirement: Protoss shields on the HUD
For a hero with shields, the HUD SHALL show them as a blue band over the HP bar and as "Shields N / M". Verified by
the Fenix's Vanguard window self-test.

#### Scenario: Fenix
- **WHEN** Fenix's Vanguard starts
- **THEN** the HUD shows Fenix's shields full

### Requirement: The ability key in every mode
G (the hero's ability) and Z (the Ghost's scope) SHALL work wherever a hero is played: missions, waves, skirmish and
multiplayer. Each is a command applied in both games of a match. A hero without an ability says so. Verified in single
player by `fp_fpstest`; untested over the network (the same command path as Stim Packs).

#### Scenario: Multiplayer Zerg
- **WHEN** a Zerg player's hero in a two-player game presses G
- **THEN** it burrows in both games
