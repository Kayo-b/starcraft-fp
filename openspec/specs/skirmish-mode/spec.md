# skirmish-mode Specification

## Purpose
The single-player form of the first-person commander game: the player's hero and a melee base against an opponent,
with the director, squads and the command wheel.

## Requirements

### Requirement: Skirmish setup
`--game MAP --skirmish` SHALL start a melee game (each side a town hall and four workers) with a hero for each side next
to its base, as in multiplayer. The player's director, squads and command wheel are on. The other side is played by the
AI opponent (`--ai easy|normal|hard`, normal by default). Free movement and the FPS controls apply. Melee rules decide
the end. Verified by the skirmish window self-test.

#### Scenario: Start
- **WHEN** a skirmish starts on Bottleneck
- **THEN** the player has a Command Center, four SCVs and the hero, the camera is on the hero, the director is running,
  and the AI is building on the other side
