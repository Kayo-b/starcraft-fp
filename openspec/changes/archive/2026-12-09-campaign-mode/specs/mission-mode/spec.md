## MODIFIED Requirements

### Requirement: Mission setup
`--game MAP --mission` SHALL start a Use Map Settings game: the map's units for every player, its forces, locations,
strings and triggers. The local player takes the first human slot. Other human slots are closed. Computer slots are
computer players, and `OWNR` Rescue Passive slots SHALL start passive and mutually allied, transferring units to the
human player within rescue range. A race set to "user select" or "random" is Terran. Verified by `fp_trigtest` and
`fp_campaigntest`.

#### Scenario: A map with a computer enemy
- **WHEN** a mission map has player 1 human and player 8 computer with pre-placed units each
- **THEN** both players' units are on the map, player 1 is the local player, and player 8's triggers run

#### Scenario: A map with a Rescue Passive player
- **WHEN** a mission map has a Rescue Passive player (OWNR controller 3) with units at B and player 1 walks there
- **THEN** the map loads without error and player 1 rescues those units

### Requirement: The mission hero
The hero SHALL be the local player's unit standing in a location named "FP Hero", if there is one. Otherwise it SHALL
prefer an armed ground hero unit (`ut_hero`), then an armed ground non-worker combat unit, then a worker, in map order.
A map that gives the player no armed ground unit SHALL refuse to start in `--mission` (in `--campaign`, a race hero is
spawned instead). Verified by `fp_trigtest` and `fp_campaigntest`.

#### Scenario: Named location
- **WHEN** player 1 has two Marines and one stands in location "FP Hero"
- **THEN** that Marine is the hero

#### Scenario: Story hero over regular troops
- **WHEN** player 1 has a Zergling and Infested Kerrigan without an "FP Hero" location
- **THEN** Infested Kerrigan is selected as the hero

#### Scenario: No armed unit
- **WHEN** player 1 owns only a Supply Depot in `--mission`
- **THEN** the mission does not start, and the message says the map gives the player no unit to play
