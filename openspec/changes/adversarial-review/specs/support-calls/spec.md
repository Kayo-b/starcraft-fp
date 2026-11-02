## ADDED Requirements

### Requirement: The airstrike picks what it can attack
The airstrike's Wraiths SHALL only be sent after enemy units they can attack: not loaded or hidden, not invincible,
and not undetected by the caller. Untested (OpenBW refuses such attacks on its own; the check keeps the Wraiths from
idling on them).

#### Scenario: Cloaked enemy at the point
- **WHEN** the only enemy within the strike radius is an undetected cloaked unit
- **THEN** the Wraiths are not ordered to attack it and leave once the strike finds nothing
