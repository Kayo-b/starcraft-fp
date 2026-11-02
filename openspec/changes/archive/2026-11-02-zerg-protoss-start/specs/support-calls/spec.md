## ADDED Requirements

### Requirement: Calls bring the race's units
The support calls SHALL bring the caller's race's units. Terran: a Comsat scan, a Dropship, three Wraiths. Protoss: an
Observer, a Shuttle, three Scouts. Zerg: an Overlord, an Overlord, three Mutalisks. The call names and directives stay
scan, drop and airstrike. The HUD and the command menu SHALL show the race's titles and the units' icons. Verified by
`fp_trigtest` and the squad window self-tests.

#### Scenario: Protoss
- **WHEN** the player of Fenix's Vanguard calls the airstrike
- **THEN** three Scouts of theirs come, and the menu calls it "Scout strike"

### Requirement: An eye over the point
For Protoss and Zerg, the scan SHALL be an Observer or Overlord of the caller's over the point: invincible, a detector,
removed after 15 s (`Support::kEyeSeconds`) without counting as a death. A drop of any race SHALL restore the shields of
the ground units it heals. Verified by `fp_trigtest`.

#### Scenario: Overlord
- **WHEN** the player of Hunter Killer calls the scan beside the hero
- **THEN** an Overlord of theirs is there, and 16 s later it is gone
