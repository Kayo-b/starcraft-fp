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
data (10..1000, default 200 each; other values are refused at start). In wave and multiplayer games the hero's own
weapon entry is tuned, once per weapon type. In a mission, where other units share the hero's weapon, the tuning applies
to the hero's shots alone and the weapon data stays unchanged. Verified by `fp_fpstest` and `fp_trigtest`.

#### Scenario: Defaults
- **WHEN** the hero is spawned with the default tuning
- **THEN** its weapon cooldown is shorter than the data's and its range reaches at least 300 px

#### Scenario: Out of range
- **WHEN** the game is started with `--fire-rate 5`
- **THEN** it refuses to start and says the value must be 10..1000

#### Scenario: A Marine hero among Marines
- **WHEN** a mission's hero is a Marine and the enemy has Marines
- **THEN** the hero reaches twice the Gauss Rifle's range and the enemy Marines keep the Gauss Rifle's own range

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

### Requirement: Shot tracers
Every shot the local hero takes SHALL draw a short tracer from the gun toward the aimed point, fading within about 0.1
s. Misses SHALL draw one too, ending short of the target. Verified by the FPS window self-test (a tracer is drawn for
each shot).

#### Scenario: A shot
- **WHEN** the hero fires at an enemy
- **THEN** a tracer is drawn from the gun toward the enemy for about a tenth of a second

### Requirement: Impact puffs
A shot that damages its target SHALL show a small puff at the target, anchored in the world, for about 0.25 s.
Verified by the FPS window self-test.

#### Scenario: Hit
- **WHEN** a shot damages an enemy
- **THEN** a puff is drawn where the enemy stands and stays there while the camera turns

### Requirement: Hit marker
When the target of a shot taken in the last 0.5 s loses HP or shields, the crosshair SHALL show a hit marker for about
0.2 s: white on a hit, red when the target died. A miss SHALL NOT show one. Verified by the FPS window self-test.

#### Scenario: Kill
- **WHEN** the hero's shot kills a Zergling
- **THEN** a red hit marker shows on the crosshair

#### Scenario: Miss
- **WHEN** the hero fires at an enemy out of range
- **THEN** no hit marker shows

### Requirement: Directional damage indicator
When the hero loses HP, an indicator SHALL show at the edge of the view toward the attacker for about 1 s: the nearest
enemy targeting the hero, relative to where the camera faces. Verified by the FPS window self-test.

#### Scenario: Hit from behind
- **WHEN** an enemy behind the hero damages it
- **THEN** the indicator shows at the bottom edge of the view

### Requirement: Low-HP effect
While the hero's HP is below 30% of its maximum, the view's edges SHALL pulse red. Verified by the FPS window
self-test.

#### Scenario: Badly hurt
- **WHEN** the hero is at 20% HP
- **THEN** the view's edges pulse red until it heals or dies

### Requirement: Every hostile player's units are targets
The hero's targets SHALL be the units of every player its player is not allied with (StarCraft's alliance table, which
Set Alliance Status changes), not only the game's first enemy. Units of allied players and neutral units SHALL NOT be
targets, and a shot command at one SHALL do nothing in the simulation. The HUD SHALL call an allied player's unit
"allied". Verified by `fp_fpstest`.

#### Scenario: A second enemy player
- **WHEN** a unit of a third player, not the game's first enemy, stands in range and the hero fires at it
- **THEN** it is a target and takes the damage

#### Scenario: An ally
- **WHEN** the hero's player is allied with the enemy player
- **THEN** that player's units are no targets and `fire()` takes no shot

### Requirement: The weapon fits the target
The hero SHALL fire its air weapon at flyers and its ground weapon at everything else, with that weapon's range. A
target its unit has no weapon for SHALL NOT be a target. One cooldown SHALL cover both weapons, and the weapon tuning
SHALL scale both. Verified by `fp_fpstest`.

#### Scenario: No air weapon
- **WHEN** the hero is a Zealot (Fenix) and a Mutalisk and a Zergling stand near it
- **THEN** the Mutalisk is no target and the Zergling is one
