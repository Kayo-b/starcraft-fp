# ai-opponent Specification

## Purpose
An opponent for the skirmish built from the same parts as the player's command: a production director and squads, with
a simple script of what to build and when to attack (decision G9).

## Requirements

### Requirement: The AI builds in steps
The AI SHALL run a director for its player with a list that grows in steps, by its race. Terran: Marines (kept up);
at 3 minutes an Academy, Stim Packs, Medics, Firebats; at 7 Siege Tanks, Siege Mode; at 9 upgrades. Protoss: Zealots;
Dragoons, Singularity Charge; Reavers, an Observer; upgrades. Zerg: Zerglings; Hydralisks, Metabolic Boost; Lurkers;
upgrades. Verified by `fp_aitest`.

#### Scenario: Ten minutes in
- **WHEN** a skirmish runs 10 minutes with a passive player
- **THEN** the AI has at least one Barracks, eight Marines, an Academy and a Factory

#### Scenario: Protoss and Zerg ten minutes in
- **WHEN** a Protoss or a Zerg AI runs 10 minutes with a passive player
- **THEN** it has its first producer and at least eight combat units, and its 7-minute step's buildings: a Robotics
  Facility, or a Hydralisk Den and a Lair

### Requirement: Attack waves
The AI SHALL send its Alpha squad to attack-move to the player's base when Alpha has enough units, the first wave no
earlier than a set time and then at a set interval. A wave returns to defend its base when it is down to a quarter of its
size, or after 120 s. Its hero goes with the waves. Verified by `fp_aitest` (a wave reaches the player's base by 10
minutes on normal).

#### Scenario: The first wave
- **WHEN** a skirmish runs with a passive player on normal
- **THEN** by 10 minutes AI units have been within 600 px of the player's base

### Requirement: Difficulty
`--ai easy|normal|hard` SHALL set the first wave's earliest time (8 / 6 / 4 minutes), the interval (4 / 3 / 2 minutes)
and the wave size (6 / 8 / 12 units), normal by default, and nothing else. Verified by `fp_aitest` (the three settings).

#### Scenario: Hard
- **WHEN** a skirmish starts with `--ai hard`
- **THEN** waves of 12 come from 4 minutes on, every 2 minutes

### Requirement: Acting for its player
The AI SHALL act only for its own player, through StarCraft actions as that player, and SHALL NOT touch the local
player's selection. A skirmish with the AI SHALL run the same way twice. Verified by `fp_aitest`.

#### Scenario: The player's selection
- **WHEN** the AI trains and orders units while the player has the hero selected
- **THEN** the player's selection is still the hero
