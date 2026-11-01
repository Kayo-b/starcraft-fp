# fp-combat Specification

## Purpose
Lets the player fight from the hero's eyes: aiming with the crosshair, firing only while the trigger is held, with
OpenBW deciding range, cooldown and damage, and the feedback the player gets from shooting and being hit.

## Requirements

### Requirement: The hero fires only while the trigger is held
The hero SHALL fire at the enemy under the crosshair only while LMB is held. With the trigger up it SHALL NOT
auto-attack enemies in range, as StarCraft units otherwise do. Verified by `fp_fpstest`.

#### Scenario: Trigger up
- **WHEN** an enemy stands inside the hero's weapon range and the player does not hold LMB
- **THEN** the hero does not fire and the enemy's HP is unchanged

#### Scenario: Trigger held
- **WHEN** the player holds LMB with the crosshair on an enemy in range
- **THEN** the hero fires at it and damages it

### Requirement: Combat resolution is OpenBW's
Range, cooldown, damage and projectiles SHALL be OpenBW's own weapon rules for the hero's unit type, scaled by the
tuning options. Verified by `fp_fpstest`.

#### Scenario: Kills come from OpenBW damage
- **WHEN** the hero fires at an enemy until it dies
- **THEN** its HP falls with OpenBW's damage on each hit until it dies, and the kill is counted

### Requirement: Weapon tuning
`--fire-rate N` SHALL scale the hero's weapon cooldown down and `--range N` its range up, in percent of the StarCraft
data (default 200 each; values below 10 are raised to 10, and there is no upper limit), applied once per weapon
type. Verified by `fp_fpstest`.

#### Scenario: Defaults
- **WHEN** the hero is spawned with the default tuning
- **THEN** its weapon cooldown is shorter than the data's and its range reaches at least 300 px

### Requirement: Aim assist
When the crosshair is not on an enemy, the target SHALL be the enemy nearest the crosshair within 4.5% of the render
width, if it is not hidden behind a wall. Play check; the self-tests aim directly.

#### Scenario: Slightly off target
- **WHEN** the crosshair is a few pixels beside a visible enemy
- **THEN** that enemy is the target

### Requirement: Crosshair shows range
The crosshair SHALL be green on an enemy in weapon range, red on an enemy out of range, and white otherwise.
Verified by the FPS window self-test.

#### Scenario: Enemy in range
- **WHEN** the crosshair is on an enemy inside weapon range
- **THEN** the crosshair is green

### Requirement: Firing out of range always misses
Firing at an enemy out of range SHALL take the shot (animation and sound, plus an impact sound) and always miss: no
damage, and no attack order to the hero. Verified by `fp_fpstest` and the FPS window self-test.

#### Scenario: Out-of-range shot
- **WHEN** the player fires at an enemy beyond weapon range
- **THEN** a miss is counted, the enemy's HP is unchanged, and the hero is given no attack order

### Requirement: No shooting through walls
An enemy hidden behind terrain at the crosshair SHALL NOT be a target. Verified by `fp_fpstest` through the cliff-edge
scenarios, which hold line of sight across a level change.

#### Scenario: Behind a cliff
- **WHEN** an enemy stands far back from a cliff edge and the hero is below
- **THEN** the enemy is not drawn there and is not a target

### Requirement: Shots counted once
Each shot SHALL be counted, animated and sounded exactly once, in both movement modes. Verified by `fp_fpstest`.

#### Scenario: A duel in free movement
- **WHEN** the hero fires N times while walking
- **THEN** N shots are counted and N gun animations and sounds play

### Requirement: Dead targets are no targets
A unit that died since it was picked SHALL NOT be a target, in range, or fired at. Verified by `fp_fpstest`.

#### Scenario: Target dies before the shot
- **WHEN** the picked enemy dies before the next shot
- **THEN** the shot is not fired at it and nothing crashes

### Requirement: Combat HUD
The HUD SHALL show the hero's HP bar, and the name, owner and HP of the unit under the crosshair. Being hit SHALL
flash the screen red and play a pain sound, at most every 0.6 s. Death SHALL show "YOU DIED". Gun art and sounds come
from `--weapons MOD_DIR`; without it there is neither. The FPS window self-test checks the pain and death voices and
the gun animation and sound per shot; the red flash and HP bar are play checks; `fp_assettest` checks the art and sound
decoding.

#### Scenario: Hit
- **WHEN** the hero loses HP and survives
- **THEN** the screen flashes red and a pain sound plays

#### Scenario: Death
- **WHEN** the hero dies
- **THEN** "YOU DIED" is shown and a death sound plays
