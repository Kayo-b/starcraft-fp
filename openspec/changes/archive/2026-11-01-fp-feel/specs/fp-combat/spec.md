# Spec Delta

## ADDED Requirements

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

## MODIFIED Requirements

### Requirement: Weapon tuning
`--fire-rate N` SHALL scale the hero's weapon cooldown down and `--range N` its range up, in percent of the StarCraft
data (10..1000, default 200 each; other values are refused at start), applied once per weapon type. Verified by
`fp_fpstest`.

#### Scenario: Defaults
- **WHEN** the hero is spawned with the default tuning
- **THEN** its weapon cooldown is shorter than the data's and its range reaches at least 300 px

#### Scenario: Out of range
- **WHEN** the game is started with `--fire-rate 5`
- **THEN** it refuses to start and says the value must be 10..1000
