## MODIFIED Requirements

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

### Requirement: Unit actions
The engine SHALL run Create Unit, Create Unit with Properties, Kill Unit, Kill Unit at Location, Remove Unit, Remove Unit
at Location, Move Unit, Move Location, Order, Give Units to Player, Set Invincibility, Set Doodad State (traps; doors are
reported), Modify Unit Hangar Count and Modify Unit Hit Points, Energy, Shield Points and Resource Amount. Verified by
`fp_trigtest`.

#### Scenario: Create and order
- **WHEN** a trigger creates 3 Zerglings for player 8 at location A and orders them to attack-move to location B
- **THEN** 3 Zerglings stand in A for player 8 and have attack-move orders toward B's centre

#### Scenario: Remove does not count as a death
- **WHEN** a trigger removes a unit
- **THEN** its owner's death count for that type does not change, while Kill Unit does change it

#### Scenario: A trap switched off
- **WHEN** a trigger sets the doodad state of a trap at location A to disabled
- **THEN** the trap is disabled, and toggling it again enables it

#### Scenario: A Carrier's hangar
- **WHEN** a trigger adds 4 to the hangar count of player 1's Carrier at A
- **THEN** the Carrier holds 4 Interceptors and launches them when it attacks

### Requirement: Actions without effect in first person
Center View, Play WAV, Talking Portrait, Mute Unit Speech, Unmute Unit Speech, Pause Game, Unpause Game, the leaderboard
actions and Set Next Scenario SHALL be accepted and do nothing (they are not reported as unsupported). Verified by
`fp_trigtest`.

#### Scenario: Center View
- **WHEN** a trigger runs Center View and then Set Switch 5
- **THEN** switch 5 is set and nothing is reported

### Requirement: Unsupported triggers are reported, not fatal
A map using a condition or action this engine does not support SHALL load and play. Each unsupported kind is listed
once when the map loads (on the console and the HUD). Such a condition is false, and such an action is skipped. Verified
by `fp_trigtest` (a map with an unsupported condition and action loads, and its supported triggers run).

#### Scenario: Unsupported action
- **WHEN** a trigger has "Run AI Script" (not a shared-vision script) followed by "Set Switch 3"
- **THEN** the map loads, the AI script is reported as unsupported, and switch 3 is set
