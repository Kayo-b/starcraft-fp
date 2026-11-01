# production-director Specification

## Purpose
Builds what a player asks for, by type and count, without the player selecting or placing anything: the whole tech
path, the buildings' placement, and the economy that pays for it, through ordinary StarCraft commands.

## Requirements

### Requirement: The production list
The director SHALL keep an ordered list of entries. Each is a unit type, a research, or an upgrade level, with a count
and a mode. A batch entry (the default) finishes and leaves the list once that many units of its type have been
started since it was added. A maintain entry keeps that many alive, replacing losses, and stays. Verified by
`fp_dirtest`.

#### Scenario: Batch
- **WHEN** "Siege Tank x2" is added as a batch
- **THEN** two Siege Tanks are produced and the entry leaves the list

#### Scenario: Maintain
- **WHEN** "Marine x3 maintain" has its three Marines and one of them dies
- **THEN** a Marine is trained to replace it, and the entry stays

### Requirement: List order is funding priority
Entries SHALL be served in list order. An entry that could produce but lacks the money stops the entries below it
from spending. One that is waiting for a building does not. Verified by `fp_dirtest`.

#### Scenario: Two entries on one Barracks
- **WHEN** the list is "Marine x3", then "Firebat x3", with a Barracks and an Academy
- **THEN** the third Marine starts no later than the first Firebat

### Requirement: The tech path is built
For an entry whose requirements are missing, the director SHALL build them: producer buildings, required buildings,
add-ons on their producer, and a Refinery when the entry costs gas. Its Terran tech graph SHALL agree with OpenBW's own
rules for every unit, research and upgrade in it. Verified by `fp_dirtest` (the graph against `unit_can_build`,
`unit_can_research` and `unit_can_upgrade`, with and without each requirement; a Siege Tank goal from a bare base).

#### Scenario: Siege Tanks from scratch
- **WHEN** a new base with a Command Center and four SCVs gets "Siege Tank x2" and "Siege Mode"
- **THEN** within 12 game minutes it has built a Barracks, a Refinery, a Factory and a Machine Shop, two Siege Tanks,
  and Siege Mode is researched

### Requirement: Buildings are placed for the player
The director SHALL place each building on buildable ground near the main base, with a tile of space around it, away
from the mineral line, and with room for an add-on where the building takes one. It sends the nearest mining SCV. It
SHALL add a second, then third, producer of a type when every one is busy and the player has 400 minerals or more.
Verified by `fp_dirtest`.

#### Scenario: Room to walk
- **WHEN** the director has built five buildings at the main base
- **THEN** none of them touches another, and none stands within 160 px of a mineral field

### Requirement: The economy runs itself
The director SHALL train SCVs up to two and a half per mineral field at its bases (at most 60), plus three per
Refinery, send idle workers to the nearest minerals, staff each Refinery with three, and build Supply Depots so the
player is not supply blocked for long. Verified by `fp_dirtest`.

#### Scenario: Six minutes in
- **WHEN** the director runs six game minutes from the melee start with an empty list
- **THEN** the base has at least 16 SCVs, and it was supply blocked for less than 20 s in all

### Requirement: Expanding
An expand order SHALL send an SCV to the nearest base location (a mineral field cluster) without a town hall, and
build a Command Center there. The HUD SHALL prompt "expand" once the main base's minerals are 75% gone. Verified by
`fp_dirtest` (the expansion); the prompt is a play check.

#### Scenario: Expand
- **WHEN** the player orders an expansion with 400 minerals
- **THEN** a second Command Center goes up at the nearest free base, more than 600 px from the main

### Requirement: Commands only
The director SHALL act only through the player's ordinary StarCraft commands (select, build, train, research,
upgrade, orders), from the player's own game. It SHALL put the player's selection back after acting. Verified by
`fp_dirtest` (selection restored) and `fp_nettest` (two games stay in step with a director running in each).

#### Scenario: The hero stays selected
- **WHEN** the director trains a Marine while the player has the hero selected
- **THEN** the hero is selected again afterwards

### Requirement: Entries name a squad
Each entry SHALL name a squad (Escort, Alpha or Bravo; Bravo by default), and units made for it join that squad.
Verified by `fp_dirtest`.

#### Scenario: Tanks for Alpha
- **WHEN** "Siege Tank x2" is listed for Alpha
- **THEN** both tanks join Alpha

### Requirement: Placements by hand
The director SHALL take a building and a tile from the player (Bunker or Missile Turret), build its requirements first,
then have an SCV build it on that tile. A placement that cannot go there any more is dropped with a message. Verified by
`fp_dirtest`.

#### Scenario: A Bunker on the ramp
- **WHEN** the player places a Bunker on a buildable tile and has a Barracks
- **THEN** a Bunker goes up on that tile
