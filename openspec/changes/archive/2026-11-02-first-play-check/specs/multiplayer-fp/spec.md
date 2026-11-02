# Spec Delta

## RENAMED Requirements

- FROM: `### Requirement: Each player commands through the wheel`
- TO: `### Requirement: Each player commands through the menu`

## MODIFIED Requirements

### Requirement: Each player commands through the menu
A multiplayer game SHALL start each player with the production director, the three squads and the command menu, without
extra options. `--no-director` SHALL turn them off for that player. Verified by the multiplayer window self-test (the
director and squads exist, a production entry added).

#### Scenario: Two players
- **WHEN** two players start a game with only `--host` and `--join`
- **THEN** each has the director, squads and menu, and their games stay in step
