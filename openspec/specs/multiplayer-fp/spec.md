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

### Requirement: Any race
Terran SHALL be the default race. A player of another race (`--race protoss|zerg`) SHALL have the director, squads and
command menu of that race, and their hero (Fenix, the Hunter Killer). Verified by the multiplayer self-test (default
Terran) and the Protoss and Zerg skirmish window self-tests; a Protoss or Zerg network game is a play check.

#### Scenario: A Protoss player
- **WHEN** a player joins with `--race protoss`
- **THEN** that player has the director, squads and menu, and Produce lists the Zealot first
