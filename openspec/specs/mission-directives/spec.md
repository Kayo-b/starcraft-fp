# mission-directives Specification

## Purpose
Lets a mission author configure the first-person layer from inside a StarEdit map, through trigger Comment actions
that StarEdit and StarCraft itself ignore, so one map file holds the whole mission.

## Requirements

### Requirement: Directive syntax
A Comment action whose text starts with `fp:` (ignoring case and leading spaces) SHALL be read as directives when its
trigger runs. Directives are separated by `;` or line breaks, and each is a name followed by space-separated
arguments. A comment without `fp:` SHALL do nothing. Verified by `fp_trigtest`.

#### Scenario: Two directives in one comment
- **WHEN** a trigger runs a comment "fp: grant scan 2; cooldown scan 5"
- **THEN** the player has 2 scan charges and the scan cooldown is 5 seconds

#### Scenario: A plain comment
- **WHEN** a trigger runs a comment "remember to add a briefing"
- **THEN** nothing changes and nothing is reported

### Requirement: Directives apply to the trigger's player
Directives SHALL apply to the player whose trigger ran the comment, and to that player's hero. They take effect in the
trigger pass that runs them, so a trigger can grant support when an objective is done. Verified by `fp_trigtest`.

#### Scenario: Support for an objective
- **WHEN** a trigger "Bring the hero to Outpost" runs "fp: grant airstrike"
- **THEN** the player has an airstrike charge from that pass on, and none before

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

### Requirement: Unknown directives are reported
A directive with an unknown name or bad arguments SHALL be skipped and reported once (on the console and the HUD). The
other directives in the same comment still apply. Verified by `fp_trigtest`.

#### Scenario: A typo
- **WHEN** a trigger runs "fp: grnat scan; grant drop"
- **THEN** "grnat scan" is reported and the player has 1 drop charge
