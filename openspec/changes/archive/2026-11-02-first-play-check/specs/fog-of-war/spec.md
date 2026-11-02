# Spec Delta

## ADDED Requirements

### Requirement: The hero's sight follows it
In free movement the hero's sight SHALL be applied in the simulation frame it enters a new tile, as OpenBW does for
units walking on orders. It SHALL NOT wait for OpenBW's vision refresh every 100 frames. The fog in front of a walking
hero then clears as it comes into the hero's sight range, in both games of a multiplayer match. Verified by
`fp_fpstest`.

#### Scenario: Walking into the fog
- **WHEN** the hero walks three tiles toward a tile just out of its sight range, with no vision refresh in between
- **THEN** that tile is visible to the hero's player in the frame the hero enters the tile that brings it in range
