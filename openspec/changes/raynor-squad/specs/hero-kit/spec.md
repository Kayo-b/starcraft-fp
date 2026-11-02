## MODIFIED Requirements

### Requirement: Stim Packs
G SHALL use Stim Packs on the hero when its unit can (a Marine or Firebat), under StarCraft's rule: the player has
researched Stim Packs or the hero is a hero unit, and it has more than 10 HP. It costs 10 HP and lasts as long as
StarCraft's stim. While stimmed, the hero's shots cool down in half the time and its free-movement top speed is 1.5
times its normal one. G without the research says so. For a Ghost hero, G cloaks instead. Verified by `fp_trigtest`
and the squad mission's window self-test.

#### Scenario: Stimmed
- **WHEN** a Marine hero with Stim Packs researched and 40 HP presses G
- **THEN** it has 30 HP, it is stimmed, and its top speed and fire rate go up while the stim lasts

#### Scenario: Not researched
- **WHEN** the player has not researched Stim Packs and the hero is a plain Marine pressing G
- **THEN** nothing happens and the HUD says Stim Packs are not researched

#### Scenario: A hero needs no research
- **WHEN** Jim Raynor presses G in a mission without the research
- **THEN** he is stimmed
