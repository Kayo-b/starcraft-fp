# Spec Delta

## MODIFIED Requirements

### Requirement: Known directives
The directives SHALL be: `grant CALL [N]` (N charges, default 1), `cooldown CALL SECONDS`, `fire_rate PERCENT`,
`range PERCENT`, `damage PERCENT`, `heal`, `hunt LOCATION` and `hold LOCATION`, where CALL is `scan`, `drop` or
`airstrike` and LOCATION a location's name (case ignored). Verified by `fp_trigtest`.

#### Scenario: Kit
- **WHEN** a trigger runs "fp: damage 150"
- **THEN** the hero's shots deal one and a half times their weapon's damage

#### Scenario: Unknown location
- **WHEN** a trigger runs "fp: hunt Nowhere" and the map has no location "Nowhere"
- **THEN** the directive is reported and nothing else changes
