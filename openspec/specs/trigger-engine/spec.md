# trigger-engine Specification

## Purpose
Runs a map's StarCraft triggers in a mission game the way StarCraft 1.16.1 does, for every player in the game, so
missions authored in StarEdit play as written.

## Requirements

### Requirement: The trigger loop
Each frame after the simulation step, the engine SHALL run triggers when its trigger timer is due (every 31 frames, as
OpenBW's loop does) or a wait has just ended. It runs players 1 to 8 in order, and each player's triggers in map order.
A trigger whose conditions all hold runs its actions in order. Verified by `fp_trigtest`.

#### Scenario: Order across triggers
- **WHEN** player 1's first trigger sets switch 1 and its second requires switch 1
- **THEN** both run in the same pass

### Requirement: Triggers run for computer players too
Triggers assigned to a computer player, to its force or to all players SHALL run for that player, with "current
player" meaning it. Verified by `fp_trigtest` (a computer player's trigger sets a switch that player 1's victory
trigger needs).

#### Scenario: A computer player's trigger
- **WHEN** player 8 is a computer player with a trigger "Always: set switch 2"
- **THEN** switch 2 is set after the first pass

### Requirement: Preserve, wait and completion
A trigger without Preserve Trigger SHALL run once. With it, it runs every time its conditions hold. Wait SHALL pause
that player's trigger loop for the given milliseconds of game time (42 ms per frame), and the trigger resumes after
the wait. Verified by `fp_trigtest`.

#### Scenario: Run once
- **WHEN** a trigger without Preserve Trigger adds 1 to a death counter on "Always"
- **THEN** the counter is 1 after several passes

#### Scenario: Wait
- **WHEN** a trigger waits 2000 ms between two actions
- **THEN** the second action runs about 48 frames after the first, not in the same pass

### Requirement: Conditions
The engine SHALL evaluate every condition of the scenario format but Mission Briefing, with StarCraft's player groups,
unit groups and comparisons: "most" and "least" ones compare the current player with every other player in the game
(strictly: a tie is false), Score and Highest or Lowest Score read the player's scores. Verified by `fp_trigtest` and
the parity maps.

#### Scenario: Bring at a location
- **WHEN** a condition requires "current player brings exactly 1 Marine to location A" and one Marine stands in A
- **THEN** it holds

#### Scenario: Deaths of a type
- **WHEN** two of player 8's Zerglings have died
- **THEN** "Player 8 has suffered at least 2 deaths of Zerg Zergling" holds

#### Scenario: Command the Most
- **WHEN** player 1 has two Marines and player 8 one Zergling
- **THEN** "Current player commands the most men" holds for player 1, and "commands the least men" for player 8

#### Scenario: A tie
- **WHEN** player 1 and player 8 have one man each
- **THEN** "Current player commands the most men" holds for neither

### Requirement: Game-flow actions
The engine SHALL run Victory, Defeat, Draw, Preserve Trigger, Wait, Transmission, Display Text Message, Set Mission
Objectives, Set Switch (set, clear, toggle, randomize), Set Countdown Timer, Pause Timer, Unpause Timer, Minimap Ping and
Comment (which does nothing here). Verified by `fp_trigtest`.

#### Scenario: Toggle a switch
- **WHEN** a trigger toggles switch 4 twice
- **THEN** switch 4 is as it was before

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

### Requirement: Player-state actions
The engine SHALL run Set Deaths, Set Resources, Set Score and Set Alliance Status. A player's scores SHALL be Units and
Buildings (OpenBW's build scores), Kills and Razings (the destroy score of what it killed), Custom, and the sums Units
and Buildings, Kills and Razings, and Total; Set Score adds to, subtracts from or sets any of them. Verified by
`fp_trigtest`.

#### Scenario: Resources
- **WHEN** a trigger adds 500 minerals for player 1
- **THEN** player 1 has 500 more minerals

#### Scenario: Custom score
- **WHEN** a trigger adds 100 to player 1's custom score
- **THEN** "Current player's custom score is at least 100" holds, and its Total score has gone up by 100

### Requirement: Actions without effect in first person
Center View, Play WAV, Talking Portrait, Mute Unit Speech, Unmute Unit Speech, Pause Game, Unpause Game and the
leaderboard actions SHALL be accepted and do nothing (they are not reported as unsupported). Set Next Scenario SHALL
record the target scenario string in `Mission::next_scenario()` for campaign progression. Verified by `fp_trigtest` and
`fp_campaigntest`.

#### Scenario: Center View
- **WHEN** a trigger runs Center View and then Set Switch 5
- **THEN** switch 5 is set and nothing is reported

#### Scenario: Set Next Scenario
- **WHEN** a trigger runs Set Next Scenario with "Terran05b.scx"
- **THEN** `Mission::next_scenario()` returns "Terran05b.scx"

### Requirement: Death and kill counts
For every player and unit type the engine SHALL count deaths (units that died, not removed) and kills (credited to the
player whose unit last attacked the dying unit). Set Deaths sets, adds to or subtracts from a death count. Verified by
`fp_trigtest`.

#### Scenario: Kill credit
- **WHEN** player 1's Marine kills player 8's Zergling
- **THEN** player 1 has 1 kill of Zerg Zergling and player 8 has 1 death of it

### Requirement: Game time
Elapsed Time and the countdown timer SHALL count game seconds of 15 frames (StarCraft's "normal" speed). The countdown
timer is shared by all players, counts down while not paused, and stops at 0. Verified by `fp_trigtest`. 1.16.1
agreement is checked by the parity maps P-time and P-countdown.

#### Scenario: Elapsed time
- **WHEN** a condition requires "Elapsed Time at least 10"
- **THEN** it first holds in the pass at or after frame 150

### Requirement: Unsupported triggers are reported, not fatal
A map using a condition or action this engine does not support SHALL load and play. Each unsupported kind is listed
once when the map loads (on the console and the HUD). Such a condition is false, and such an action is skipped (Set
Doodad State among them: OpenBW runs no traps or doors). When `CampaignAi` is attached, scripts present in its loaded
table SHALL run and not be reported as unsupported. Verified by `fp_trigtest`.

#### Scenario: Unsupported action
- **WHEN** a trigger has "Run AI Script" with an unknown script id (or a town script when no `CampaignAi` is attached)
  followed by "Set Switch 3"
- **THEN** the map loads, the AI script is reported as unsupported, and switch 3 is set

### Requirement: Trigger state is part of the game state
Switches, death and kill counts, the countdown timer, each trigger's progress, active trigger AI script state and
attached `CampaignAi` state SHALL be included in the per-frame state hash, so two runs given the same input agree and
differences are caught. Verified by `fp_trigtest`.

#### Scenario: Determinism
- **WHEN** a parity map or campaign-AI mission runs twice headless
- **THEN** both runs have the same state hash on every frame

### Requirement: Parity maps
`tools/parity_maps` SHALL write the parity maps as `.scm` files built on a stock map's terrain, for the 1.16.1
install's Maps folder. Each one ends in Victory for player 1 if its trigger semantics hold and in Defeat on a timeout
otherwise. `fp_trigtest` SHALL play every parity map headless and require Victory. Whether 1.16.1 also gives Victory is
recorded by hand in `docs/PARITY.md`; until it is, that map's 1.16.1 agreement is "not checked".

#### Scenario: Headless parity
- **WHEN** `fp_trigtest` runs the parity set
- **THEN** every map ends in Victory for player 1 in our engine

#### Scenario: In StarCraft 1.16.1
- **WHEN** a person plays a parity map in 1.16.1 (single player, Use Map Settings)
- **THEN** the result they see (Victory or Defeat) is recorded against that map in `docs/PARITY.md`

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
