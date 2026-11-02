## ADDED Requirements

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
