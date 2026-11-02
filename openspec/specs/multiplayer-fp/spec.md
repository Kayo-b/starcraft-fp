# multiplayer-fp Specification

## Purpose
The first-person commander game between two people: each plays a hero and commands a base through the director, squads
and the command menu, Terran against Terran, over the network.

## Requirements

### Requirement: Each player commands through the menu
A multiplayer game SHALL start each player with the production director, the three squads and the command menu, without
extra options. `--no-director` SHALL turn them off for that player. Verified by the multiplayer window self-test (the
director and squads exist, a production entry added).

#### Scenario: Two players
- **WHEN** two players start a game with only `--host` and `--join`
- **THEN** each has the director, squads and menu, and their games stay in step

### Requirement: Terran against Terran
Terran SHALL be the default race. A player of another race SHALL play without the director (it is Terran only), with a
message saying so; their base is theirs to command from above (F). Verified by the multiplayer self-test (default
Terran); the other-race message is a play check.

#### Scenario: A Protoss player
- **WHEN** a player joins with `--race protoss`
- **THEN** that player has no director and is told the director is Terran only
