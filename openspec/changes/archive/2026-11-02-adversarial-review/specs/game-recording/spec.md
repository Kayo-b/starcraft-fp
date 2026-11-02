## ADDED Requirements

### Requirement: Damaged recordings are refused
Loading a recording SHALL fail with a message when its setup is impossible: a mode other than 0-2, or player slots
not two different ones below 8. A command record from a slot past 11 SHALL end the part that plays, as a file cut
short does. Verified by `fp_gametest`.

#### Scenario: Slot 9
- **WHEN** a recording names player slot 9 as its owner
- **THEN** loading it fails with "impossible setup" and nothing is played
