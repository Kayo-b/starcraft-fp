## MODIFIED Requirements

### Requirement: Outpost Raid
The mission SHALL play as the Ghost's spec-ops mission: insertion on the plains (a Ghost with Personnel Cloaking and
one scan, the briefing naming cloak (G) and scope (Z)), the ridge on the plateau (an airstrike granted; the relay turret
is a detector that sees through the cloak), the outpost's relay turret destroyed (a drop granted, the hero healed, the
outpost hunting it), then the evac point for Victory. The hero's death fails it. Verified by `fp_trigtest` (a scripted
playthrough) and the Ghost window self-test.

#### Scenario: Played through
- **WHEN** the hero reaches the ridge, the turret is destroyed, and the hero reaches the evac point
- **THEN** each step's message appears, the airstrike and the drop are granted, and the mission ends in Victory

#### Scenario: Evac too early
- **WHEN** the hero reaches the evac point before the turret is destroyed
- **THEN** the mission goes on

#### Scenario: A Ghost
- **WHEN** the mission starts
- **THEN** the hero is a Ghost that can cloak
