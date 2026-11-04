## MODIFIED Requirements

### Requirement: Skirmish setup
`--game MAP --skirmish` SHALL start a melee game (each side a town hall and four workers) with a hero for each side next
to its base, as in multiplayer. The player plays `--race` (Terran by default) with its director, squads and command
menu. The other side is played by the AI opponent (Terran; `--ai easy|normal|hard`, normal by default). Free movement
and the FPS controls apply. Melee rules decide the end. Verified by the skirmish window self-tests.

#### Scenario: Start
- **WHEN** a skirmish starts on Bottleneck
- **THEN** the player has a Command Center, four SCVs and the hero, the camera is on the hero, the director is running,
  and the AI is building on the other side

#### Scenario: A Zerg skirmish
- **WHEN** a skirmish starts with `--race zerg`
- **THEN** the player has a Hatchery, Drones and the Hunter Killer, and the director's first Overlord or Spawning Pool
  goes up
