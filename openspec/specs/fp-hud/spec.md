# fp-hud Specification

## Purpose
What the first-person view shows around the scene so the player can find their way and learn the controls: a
minimap with a view cone, a compass, a help overlay, and the field of view and mouse sensitivity.

## Requirements

### Requirement: First-person minimap
In first person with a hero, the view SHALL show a minimap in a corner: the map's terrain colours (dimmed by the
viewer's fog of war), unit dots (only units the viewer may see), and the camera's position with its view cone. The
FPS window self-test checks the cone at the hero's position; the dots use the same fog-filtered units as the view
(`fog-of-war`), untested on the minimap itself.

#### Scenario: The cone follows the view
- **WHEN** the player turns the camera
- **THEN** the minimap's cone turns with it, from the hero's position

#### Scenario: Fog on the minimap
- **WHEN** the other player's base is out of the viewer's sight in a multiplayer game
- **THEN** none of its units show as dots

### Requirement: Compass
In first person, a compass strip at the top of the view SHALL show the camera's heading, with N, E, S and W marks
and ticks every 15 degrees. North is the map's top. Verified by the FPS window self-test (the heading shown).

#### Scenario: Facing east
- **WHEN** the camera faces the map's right edge
- **THEN** E is at the compass's centre

### Requirement: Help overlay
H SHALL show and hide an overlay listing the controls of the current mode, in every mode. Verified by the FPS and
sandbox window self-tests.

#### Scenario: Toggle
- **WHEN** the player presses H, then H again
- **THEN** the controls are listed, then hidden

### Requirement: Field of view and sensitivity
`--fov DEG` SHALL set the horizontal field of view (default 66, limited to 40..120). `--sens X` SHALL scale the mouse
turn and look rates (default 1, limited to 0.1..10). The FPS window self-test (run with `--fov 90`) checks the field
of view; the sensitivity is a play check.

#### Scenario: Wider view
- **WHEN** the game runs with `--fov 90`
- **THEN** the view shows 90 degrees across
