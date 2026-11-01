# fp-wave-mode Specification

## Purpose
The single-player survival game: the player's hero alone on a map while waves of the enemy race hunt it, growing
in size and mix until the hero dies.

## Requirements

### Requirement: The arena
`--game MAP --fps` SHALL start with the player owning exactly one unit, the hero, at a start location, and the enemy
owning nothing. The map's neutral units (mineral fields, scenery) SHALL be kept. Verified by `fp_fpstest`.

#### Scenario: Start
- **WHEN** FPS mode starts on Bottleneck
- **THEN** the player has one unit, the enemy has none, and the map's neutral units are present

### Requirement: The hero per race
The hero SHALL be Jim Raynor's Marine for Terran (the default `--race`), Fenix's Dragoon for Protoss, and the
Hunter-Killer for Zerg. Verified by `fp_fpstest` (Terran).

#### Scenario: Default race
- **WHEN** FPS mode starts without `--race`
- **THEN** the player's unit is Jim Raynor's Marine

### Requirement: Wave composition
Waves SHALL be of the enemy race (`--enemy`, default Protoss). Wave w SHALL have min(6, 1 + (w+1)/2) lead units
(Zealots, Zerglings or Marines) and, from wave 3, min(3, 1 + (w-3)/2) extra units (Dragoons, Hydralisks or Firebats),
mixed through the wave. Verified by `fp_fpstest` (wave 1).

#### Scenario: Wave 1 against Protoss
- **WHEN** the first wave spawns with the default enemy
- **THEN** it is 2 Zealots and no Dragoons

#### Scenario: Wave 3 against Terran
- **WHEN** the third wave spawns with `--enemy terran`
- **THEN** it is 3 Marines and 1 Firebat

### Requirement: Wave spawning
A wave SHALL spawn once the previous one is cleared and at least 8 s have passed (the first after a 2 s grace). Its
units SHALL spawn 420-760 px from the hero, on walkable ground reachable from the hero, at least 72 px apart, and away
from the map border. `fp_fpstest` checks wave 1's timing and reachability; the 8 s gap and the spacing are untested.

#### Scenario: The next wave waits
- **WHEN** the last enemy of a wave dies 3 s after the wave spawned
- **THEN** the next wave spawns 8 s after the previous one spawned, not at once

#### Scenario: Reachable spawns
- **WHEN** a wave spawns
- **THEN** every enemy stands where it can walk to the hero

### Requirement: Enemies hunt the hero
Every enemy of a wave SHALL be kept attacking the hero: an enemy found with another order is re-ordered to attack it,
checked every 6 frames. There is no other enemy AI. Verified by `fp_fpstest`.

#### Scenario: All enemies attack
- **WHEN** a wave has spawned
- **THEN** every enemy has an attack order on the hero

### Requirement: Death ends the run
The hero's death SHALL end the run ("YOU DIED"), and R SHALL restart it. There is no respawn in wave mode. Verified by
`fp_fpstest` (death detected) and the FPS window self-test (restart).

#### Scenario: Overrun
- **WHEN** 40 Zerglings attack the hero
- **THEN** the hero's death is detected and the run ends

### Requirement: Wave HUD
The HUD SHALL show the wave number, kills (enemies killed) and enemies alive. Play check.

#### Scenario: A kill
- **WHEN** the hero kills an enemy
- **THEN** the kill count rises by one and enemies alive falls by one

### Requirement: Wave mode is deterministic
Two runs with the same map, options and input SHALL end the same way. Verified by `fp_fpstest` ("two identical fights
end the same way").

#### Scenario: Two identical fights
- **WHEN** the same scripted fight runs twice
- **THEN** both end with the same kills, HP and state
