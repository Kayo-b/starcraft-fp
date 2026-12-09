## MODIFIED Requirements

### Requirement: Unsupported triggers are reported, not fatal
A map using a condition or action this engine does not support SHALL load and play. Each unsupported kind is listed
once when the map loads (on the console and the HUD). Such a condition is false, and such an action is skipped (Set
Doodad State among them: OpenBW runs no traps or doors). When `CampaignAi` is attached, scripts present in its loaded
table SHALL run and not be reported as unsupported. Verified by `fp_trigtest`.

#### Scenario: Unsupported action
- **WHEN** a trigger has "Run AI Script" with an unknown script id (or a town script when no `CampaignAi` is attached)
  followed by "Set Switch 3"
- **THEN** the map loads, the AI script is reported as unsupported, and switch 3 is set

### Requirement: Trigger state is part of the game state
Switches, death and kill counts, the countdown timer, each trigger's progress, active trigger AI script state and
attached `CampaignAi` state SHALL be included in the per-frame state hash, so two runs given the same input agree and
differences are caught. Verified by `fp_trigtest`.

#### Scenario: Determinism
- **WHEN** a parity map or campaign-AI mission runs twice headless
- **THEN** both runs have the same state hash on every frame
