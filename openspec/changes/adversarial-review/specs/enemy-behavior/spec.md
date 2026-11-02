## ADDED Requirements

### Requirement: Allies leave the hero alone
Only units of computer players hostile to the hero's player SHALL notice, search for or hunt the hero. A unit whose
player is allied with the hero's player SHALL stay calm, and a hunt SHALL end, with the unit walking back to its post,
when its player becomes allied. Verified by `fp_trigtest`.

#### Scenario: Allied squad
- **WHEN** player 8's trigger sets it allied to player 1 and the hero stands within the squad's sight
- **THEN** no unit of the squad becomes alert and the HUD stays UNDETECTED
