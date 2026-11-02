# fog-of-war Specification

## Purpose
Shows the world as one player knows it: what their units see now, what they saw before, and what they never saw,
including remembered buildings and hidden (cloaked or burrowed) units, in both the first-person and the top-down view.

## Requirements

### Requirement: Fog applies only with a viewer
The fog of war SHALL be drawn only when the view belongs to a player: multiplayer games and recordings watched through
a player's eyes. Without a viewer (replays, watching all, golden views) everything SHALL be drawn at full brightness and
cloaked units see-through. Verified by `fp_fogtest`.

#### Scenario: No viewer
- **WHEN** the world is drawn without a viewer
- **THEN** no terrain is dimmed, no building is remembered, and a cloaked unit is drawn see-through

### Requirement: Terrain brightness by knowledge
For the viewer, terrain and what stands on it SHALL be drawn at full brightness where their units see, about 0.55 where
they have seen, and about 0.3 where they never have, blended between tile centres. Verified by `fp_fogtest` and
`fp_topdowntest`.

#### Scenario: An unexplored base
- **WHEN** the viewer looks at the other player's base, which none of their units has seen
- **THEN** it is drawn at about 0.3 of its full brightness, and its buildings are neither drawn nor remembered

### Requirement: Fog changes fade
A change in what the viewer sees SHALL fade over about 0.25 s rather than jump, including OpenBW's periodic vision
refresh. Verified by `fp_fogtest`.

#### Scenario: The scout leaves
- **WHEN** the viewer's only unit near a base dies or leaves
- **THEN** the base fades from lit to fogged over about a quarter second, passing through intermediate brightness

### Requirement: Enemy units are drawn and targetable only where seen
Units of other players SHALL be drawn, and can be targeted or picked, only where the viewer's units see them.
Neutral units SHALL always be drawn. Verified by `fp_fogtest` and the multiplayer self-test.

#### Scenario: The other base from a distance
- **WHEN** the viewer looks toward the other player's base out of sight
- **THEN** none of that player's units are drawn or pickable there

### Requirement: Enemy buildings are remembered where last seen
An enemy building the viewer has seen SHALL stay drawn, dimmed, where it was last seen, even if destroyed since. It
SHALL NOT be pickable or targetable. It SHALL be forgotten once a tile of its footprint is in sight and it is not
there. Verified by `fp_fogtest`.

#### Scenario: Destroyed out of sight
- **WHEN** a scouted Nexus is destroyed while no unit of the viewer sees it
- **THEN** the viewer still sees it, dimmed, at its place, and the crosshair on it picks nothing of the enemy's

#### Scenario: Seen again
- **WHEN** a unit of the viewer later sees the spot
- **THEN** the remembered Nexus is no longer drawn

### Requirement: Undetected cloaked enemies are a shimmer
An enemy's cloaked unit that the viewer does not detect SHALL be drawn as a shimmer that distorts what is behind it.
It SHALL NOT be pickable or targetable. Detected cloaked units, and the viewer's own, SHALL be drawn see-through and
can be targeted. Verified by `fp_fogtest` and `fp_topdowntest`.

#### Scenario: Undetected Dark Templar
- **WHEN** an enemy Dark Templar stands in sight of the viewer with no detector near
- **THEN** it is a shimmer, the crosshair on it picks nothing, and the FPS layer does not take it as a target

#### Scenario: Detected by a Missile Turret
- **WHEN** the viewer's Missile Turret is in detection range of the Dark Templar
- **THEN** it is drawn see-through and can be targeted

### Requirement: Undetected burrowed enemies are not drawn
An enemy's burrowed unit that the viewer does not detect SHALL NOT be drawn. Verified by `fp_fogtest`.

#### Scenario: Burrowed Zergling
- **WHEN** an enemy Zergling is burrowed undetected in the viewer's base
- **THEN** nothing is drawn at its place

### Requirement: Shots at undetected units do nothing
In free movement, a shot aimed at a unit that is undetected by the shooter's player SHALL be dropped by the simulation
in both games. Not covered by a test: only a modified client could send such a shot.

#### Scenario: A forged shot
- **WHEN** a free-movement shot command names an undetected enemy unit as its target
- **THEN** the shot deals no damage and is not counted

### Requirement: Fog cost stays small
Drawing a 640x400 first-person frame on one thread with the fog of war SHALL take less than 1.4 times as long as the
same frame without it. The current reference is about 3.1 ms with and 2.6 ms without. Verified by `fp_fogtest`.

#### Scenario: Timing
- **WHEN** `fp_fogtest` times the same view with and without the fog, fastest of 15 alternated runs
- **THEN** the time with the fog is under 1.4 times the time without

### Requirement: The hero's sight follows it
In free movement the hero's sight SHALL be applied in the simulation frame it enters a new tile, as OpenBW does for
units walking on orders. It SHALL NOT wait for OpenBW's vision refresh every 100 frames. The fog in front of a walking
hero then clears as it comes into the hero's sight range, in both games of a multiplayer match. Verified by
`fp_fpstest`.

#### Scenario: Walking into the fog
- **WHEN** the hero walks three tiles toward a tile just out of its sight range, with no vision refresh in between
- **THEN** that tile is visible to the hero's player in the frame the hero enters the tile that brings it in range
