# mission-mode Specification

## Purpose
Plays a Use Map Settings map as a first-person mission: the map's own setup and triggers, the player as one hero, and
the HUD that shows the mission's messages, objectives and timer until it ends.

## Requirements

### Requirement: Mission setup
`--game MAP --mission` SHALL start a Use Map Settings game: the map's units for every player, its forces, locations,
strings and triggers. The local player takes the first human slot. Other human slots are closed. Computer slots are
computer players, which act only through their triggers (there is no AI). A race set to "user select" or "random" is
Terran. Verified by `fp_trigtest`.

#### Scenario: A map with a computer enemy
- **WHEN** a mission map has player 1 human and player 8 computer with pre-placed units each
- **THEN** both players' units are on the map, player 1 is the local player, and player 8's triggers run

### Requirement: The mission hero
The hero SHALL be the local player's unit standing in a location named "FP Hero", if there is one. Otherwise it is the
local player's first ground unit with a ground weapon, in map order. The player fights as this unit with the FPS
controls. A map that gives the player no such unit SHALL refuse to start with a message. Verified by `fp_trigtest`.

#### Scenario: Named location
- **WHEN** player 1 has two Marines and one stands in location "FP Hero"
- **THEN** that Marine is the hero

#### Scenario: No armed unit
- **WHEN** player 1 owns only a Supply Depot
- **THEN** the mission does not start, and the message says the map gives the player no unit to play

### Requirement: Mission messages, objectives and timer on the HUD
Text from Display Text Message and Transmission run by the local player's triggers SHALL show on the HUD for about 8
seconds each, newest last, word-wrapped to 70% of the view's width, at most 6 lines, above the HP block. Set Mission
Objectives SHALL replace the objectives panel and show it; O shows and hides it. A running countdown timer SHALL show as
minutes and seconds. StarCraft's colour and formatting codes are removed. Verified by the mission window self-tests.

#### Scenario: A message
- **WHEN** a trigger of player 1 displays "Reach the evac point"
- **THEN** the HUD shows "Reach the evac point" for about 8 seconds

#### Scenario: Objectives
- **WHEN** a trigger sets the mission objectives to "Destroy the Hatchery"
- **THEN** the objectives panel shows "Destroy the Hatchery"

#### Scenario: A long message
- **WHEN** a message is wider than 70% of the view
- **THEN** it is shown on as many lines as it needs, and none overlaps the HP block

#### Scenario: Command feedback
- **WHEN** a key gives feedback (e.g. "Scope up") while a message shows
- **THEN** the feedback shows below the crosshair, clear of the messages

### Requirement: How a mission ends
Victory or Defeat for the local player by a trigger SHALL end the mission with "MISSION COMPLETE" or "MISSION FAILED". A
draw ends it as a draw. The hero's death SHALL end it as "MISSION FAILED" (your hero died). The game stops, and R
restarts the mission. Verified by `fp_trigtest` (the end states) and the mission window self-test (restart).

#### Scenario: Victory trigger
- **WHEN** player 1's trigger runs Victory
- **THEN** the HUD shows "MISSION COMPLETE" and the simulation stops

#### Scenario: Hero killed
- **WHEN** the hero dies
- **THEN** the HUD shows "MISSION FAILED" and R starts the mission again

### Requirement: The map's races
A mission SHALL give each player the race its map sets (Zerg, Terran or Protoss). Only "user select" and "random"
SHALL become Terran. Verified by `fp_trigtest` (Fenix's Vanguard's player is Protoss and its calls are Protoss).

#### Scenario: A Protoss mission
- **WHEN** a map sets player 1 to Protoss and player 8 to Zerg
- **THEN** in the mission player 1 is Protoss and player 8 Zerg
