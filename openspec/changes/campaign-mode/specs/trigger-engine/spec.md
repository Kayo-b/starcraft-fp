## MODIFIED Requirements

### Requirement: Actions without effect in first person
Center View, Play WAV, Talking Portrait, Mute Unit Speech, Unmute Unit Speech, Pause Game, Unpause Game and the
leaderboard actions SHALL be accepted and do nothing (they are not reported as unsupported). Set Next Scenario SHALL
record the target scenario string in `Mission::next_scenario()` for campaign progression. Verified by `fp_trigtest` and
`fp_campaigntest`.

#### Scenario: Center View
- **WHEN** a trigger runs Center View and then Set Switch 5
- **THEN** switch 5 is set and nothing is reported

#### Scenario: Set Next Scenario
- **WHEN** a trigger runs Set Next Scenario with "Terran05b.scx"
- **THEN** `Mission::next_scenario()` returns "Terran05b.scx"
