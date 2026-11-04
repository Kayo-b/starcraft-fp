## MODIFIED Requirements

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
