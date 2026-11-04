# squads Specification

## Purpose
Lets the hero lead an army without leaving first person: three squads that the player's production fills and that
take simple orders aimed with the crosshair.

## Requirements

### Requirement: Three squads
The player's army SHALL be divided into Escort, Alpha and Bravo. A unit made for a production entry joins that entry's
squad. Any other combat unit of the player (not workers, buildings, the hero, larvae, eggs, cocoons or Overlords) joins
Bravo when first seen, and a member that becomes a worker or a building leaves its squad. Verified by `fp_dirtest` and
`fp_aitest` (a Zerg AI's Drones keep mining).

#### Scenario: Production fills a squad
- **WHEN** "Marine x4" is listed for Alpha
- **THEN** the four Marines are in Alpha

#### Scenario: A larva becomes a Drone
- **WHEN** a Zerg player's larva morphs into a Drone
- **THEN** the Drone is in no squad and is sent to mine, not with Bravo

### Requirement: Squad orders
Escort SHALL follow the hero (re-ordered every 2 s when more than 192 px away). Alpha and Bravo SHALL take: attack here
(attack-move to the point), move here, hold (Hold Position where they are), follow me (as Escort), and defend the base
(attack-move back to the main base and stay there). Bravo starts on defend the base. Verified by `fp_dirtest`.

#### Scenario: Attack here
- **WHEN** Alpha is ordered to attack a point 800 px away
- **THEN** every Alpha unit gets an attack-move order to that point

#### Scenario: Escort keeps up
- **WHEN** the hero walks 600 px away from its Escort
- **THEN** within 15 s every Escort unit is within 256 px of the hero

### Requirement: Large squads
An order to a squad of more than 12 units SHALL reach all of them, sent as several selections of up to 12 each.
Verified by `fp_dirtest` (16 Marines).

#### Scenario: Sixteen Marines
- **WHEN** a squad of 16 Marines is told to hold
- **THEN** all 16 have a Hold Position order

### Requirement: Commands only
Squad orders SHALL be the player's ordinary commands, from the player's own game, and the selection SHALL be put back
afterwards. Verified by `fp_dirtest`.

#### Scenario: Selection kept
- **WHEN** a squad order goes out while the hero is selected
- **THEN** the hero is selected again afterwards

### Requirement: A mission's squad
In a mission, the local player's combat units standing in a location named "FP Squad" when it starts SHALL form the
hero's squad (Alpha). It follows the hero from the start and takes follow me, attack here, move here and hold. No other
unit SHALL join it on its own. A mission without "FP Squad", or with nobody of the player's in it, has no squad.
Verified by `fp_trigtest` and the squad mission's window self-test.

#### Scenario: Following
- **WHEN** Raynor walks 450 px away from his squad of five Marines and a Medic
- **THEN** within 12 s at least five of them are within 260 px of him

#### Scenario: Orders
- **WHEN** the squad is ordered to hold, then to attack the crossing
- **THEN** its members hold position, then attack-move until they reach the crossing
