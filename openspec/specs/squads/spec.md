# squads Specification

## Purpose
Lets the hero lead an army without leaving first person: three squads that the player's production fills and that
take simple orders aimed with the crosshair.

## Requirements

### Requirement: Three squads
The player's army SHALL be divided into Escort, Alpha and Bravo. A unit made for a production entry joins that entry's
squad. Any other combat unit of the player (not workers, buildings or the hero) joins Bravo when first seen. Verified by
`fp_dirtest`.

#### Scenario: Production fills a squad
- **WHEN** "Marine x4" is listed for Alpha
- **THEN** the four Marines are in Alpha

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
