# enemy-behavior Specification

## Purpose
Gives a mission's computer players believable soldiers without an AI: units that hold their posts, notice and hear the
hero, call their comrades, search, and give up, so a lone hero can sneak, strike and escape.

## Requirements

### Requirement: Posts
In a mission, every ground unit of a computer player that can attack (not buildings, workers or flyers) SHALL have a
post: where it stands when the mission starts or the unit is created. A unit with a trigger-given Patrol order keeps it.
Calm units are left to StarCraft's own idle behaviour. Verified by `fp_trigtest`.

#### Scenario: Calm
- **WHEN** the hero stays far from an enemy squad for 30 s
- **THEN** none of its units has moved more than 32 px from its post

### Requirement: Noticing the hero
A calm unit SHALL become alert when the hero is within its sight range and not on higher ground than the unit, or when
the hero fires within 384 px of it, or when the hero damages it. The checks run every 6 frames. Verified by `fp_trigtest`.

#### Scenario: Seen
- **WHEN** the hero walks within 200 px of an enemy Marine on the same level
- **THEN** the Marine becomes alert

#### Scenario: Heard
- **WHEN** the hero fires at a target 300 px from an enemy squad that cannot see it
- **THEN** the squad becomes alert

#### Scenario: From below
- **WHEN** an enemy on low ground is within sight range of the hero standing on a plateau above it
- **THEN** it does not notice the hero by sight

### Requirement: The alarm spreads
A unit that becomes alert SHALL alert its player's units within 320 px, and those theirs in turn. Alerted units
attack-move to the hero's last known position, which is updated while any of them sees the hero. Verified by
`fp_trigtest`.

#### Scenario: A squad and a far post
- **WHEN** one Marine of a squad of four notices the hero, and another post of the same player stands 900 px away
- **THEN** the whole squad is alert and the far post stays calm

### Requirement: Searching and returning
Alerted units that have not seen or heard the hero for 10 s SHALL return to their posts, and become calm when they reach
them. Patrols resume their patrol. Verified by `fp_trigtest`.

#### Scenario: Lost contact
- **WHEN** the hero gets out of sight of an alerted squad and stays hidden
- **THEN** about 10 s later the squad walks back to its posts and is calm again

### Requirement: Hunt and hold
Units under `fp: hunt` SHALL always be alert and attack-move to the hero's actual position, re-ordered every second.
Units under `fp: hold` SHALL take a Hold Position order and never leave their post, alert or not. Verified by
`fp_trigtest`.

#### Scenario: Hunted
- **WHEN** a trigger runs "fp: hunt Outpost" for player 8
- **THEN** player 8's units in location Outpost head for the hero wherever it is

### Requirement: Detection indicator
The HUD SHALL show DETECTED while any enemy unit has seen, heard or been hit by the hero in the last 3 s, and
UNDETECTED otherwise. Verified by the mission window self-test.

#### Scenario: Spotted
- **WHEN** an enemy notices the hero
- **THEN** the HUD shows DETECTED

### Requirement: Behaviour is simulation
The behaviour SHALL run in the simulation step from simulation state only, with its state in the state hash. Verified
by `fp_trigtest` (two runs agree on every frame).

#### Scenario: Same mission, same enemies
- **WHEN** the same mission runs twice with the same input
- **THEN** the enemies move the same way in both

### Requirement: Allies leave the hero alone
Only units of computer players hostile to the hero's player SHALL notice, search for or hunt the hero. A unit whose
player is allied with the hero's player SHALL stay calm, and a hunt SHALL end, with the unit walking back to its post,
when its player becomes allied. Verified by `fp_trigtest`.

#### Scenario: Allied squad
- **WHEN** player 8's trigger sets it allied to player 1 and the hero stands within the squad's sight
- **THEN** no unit of the squad becomes alert and the HUD stays UNDETECTED

### Requirement: The cloak hides the hero
A soldier SHALL NOT see or hear the hero while the hero is cloaked and undetected by the soldier's player (no detector
of theirs sees it). A unit the hero damages SHALL still notice it, and the alarm SHALL spread to where the hero was.
Hunting units SHALL re-aim at the hero only while they can see it. Verified by `fp_trigtest`.

#### Scenario: Unseen
- **WHEN** a cloaked Ghost hero stands within an enemy squad's sight
- **THEN** no unit of the squad becomes alert, and the HUD stays UNDETECTED

#### Scenario: Silent shot
- **WHEN** the cloaked hero shoots a Zergling 300 px from the squad
- **THEN** the squad stays calm and the Zergling becomes alert
