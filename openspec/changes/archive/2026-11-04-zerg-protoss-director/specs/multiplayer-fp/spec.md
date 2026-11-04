## RENAMED Requirements

- FROM: `### Requirement: Terran against Terran`
- TO: `### Requirement: Any race`

## MODIFIED Requirements

### Requirement: Any race
Terran SHALL be the default race. A player of another race (`--race protoss|zerg`) SHALL have the director, squads and
command menu of that race, and their hero (Fenix, the Hunter Killer). Verified by the multiplayer self-test (default
Terran) and the Protoss and Zerg skirmish window self-tests; a Protoss or Zerg network game is a play check.

#### Scenario: A Protoss player
- **WHEN** a player joins with `--race protoss`
- **THEN** that player has the director, squads and menu, and Produce lists the Zealot first
