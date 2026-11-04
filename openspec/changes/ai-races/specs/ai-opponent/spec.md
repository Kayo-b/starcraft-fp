## MODIFIED Requirements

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
