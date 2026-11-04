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
Entries SHALL be served in list order. An entry that could go ahead but lacks the minerals stops the entries below it
from spending. One that lacks only gas holds the gas back from them, and they may still spend minerals. One waiting for
a building does not stop them. A research or upgrade that costs gas has a gas building built, as a unit does. Verified
by `fp_dirtest` and `fp_aitest`.

#### Scenario: Two entries on one Barracks
- **WHEN** the list is "Marine x3", then "Firebat x3", with a Barracks and an Academy
- **THEN** the third Marine starts no later than the first Firebat

#### Scenario: Short of gas
- **WHEN** a Zerg list is "Metabolic Boost", then "Zergling x12", and there is no gas yet
- **THEN** an Extractor is built and Zerglings are made while the gas comes in

### Requirement: The tech path is built
For an entry whose requirements are missing, the director SHALL build them: producers, required buildings, add-ons,
morphs (Lair, Hive, Greater Spire) and a gas building when the entry costs gas. Each race's tech graph SHALL agree with
OpenBW's rules for every unit, research and upgrade in it. Verified by `fp_dirtest` (each graph against
`unit_can_build`, `unit_can_research`, `unit_can_upgrade` with and without each requirement; a goal from a bare base).

#### Scenario: Siege Tanks from scratch
- **WHEN** a new base with a Command Center and four SCVs gets "Siege Tank x2" and "Siege Mode"
- **THEN** within 12 game minutes it has built a Barracks, a Refinery, a Factory and a Machine Shop, two Siege Tanks,
  and Siege Mode is researched

#### Scenario: Dragoons from scratch
- **WHEN** a new Protoss base gets "Dragoon x2" and "Singularity Charge"
- **THEN** it builds a Pylon, a Gateway, an Assimilator and a Cybernetics Core, two Dragoons, and researches it

#### Scenario: A Lurker from scratch
- **WHEN** a new Zerg base gets "Lurker x1"
- **THEN** it builds a Spawning Pool, an Extractor, a Hydralisk Den and a Lair, researches Lurker Aspect, and a
  Hydralisk morphs into a Lurker

### Requirement: Buildings are placed for the player
The director SHALL place each building near the main base with a tile of space around it, away from the mineral line,
with room for an add-on where it takes one: Protoss ones in a Pylon's power (another Pylon when none has room), Zerg
ones on creep. It sends the nearest mining worker. It SHALL add a producer (a Hatchery for Zerg) when all are busy and
it has 400 minerals (300 Zerg). Verified by `fp_dirtest`.

#### Scenario: Room to walk
- **WHEN** the director has built five buildings at the main base
- **THEN** none of them touches another, and none stands within 160 px of a mineral field

### Requirement: The economy runs itself
The director SHALL make workers (SCVs, Probes, Drones from larvae) up to two and a half per mineral field at its bases
(at most 60), plus three per gas building, send idle workers to the nearest minerals, staff each gas building with
three, and add supply (Supply Depots, Pylons, Overlords) so the player is not supply blocked for long. Verified by
`fp_dirtest`.

#### Scenario: Six minutes in
- **WHEN** the director runs six game minutes from the melee start with an empty list
- **THEN** the base has at least 16 SCVs, and it was supply blocked for less than 20 s in all

#### Scenario: Protoss and Zerg six minutes in
- **WHEN** the director runs six game minutes from a Protoss or a Zerg melee start
- **THEN** the base has at least 14 workers, and it was supply blocked for less than 30 s in all

### Requirement: Expanding
An expand order SHALL send a worker to the nearest base location (a mineral field cluster) without a town hall, and
build the race's town hall there (Command Center, Nexus, Hatchery). The HUD SHALL prompt "expand" once the main base's
minerals are 75% gone. Verified by `fp_dirtest` (the expansion); the prompt is a play check.

#### Scenario: Expand
- **WHEN** the player orders an expansion with 400 minerals
- **THEN** a second Command Center goes up at the nearest free base, more than 600 px from the main

### Requirement: Commands only
The director SHALL act only through the player's ordinary StarCraft commands (select, build, train, morph, building
morph, train fighter, research, upgrade, orders), from the player's own game. It SHALL put the player's selection back
after acting. Verified by `fp_dirtest` (selection restored) and `fp_nettest` (two games stay in step with a director
running in each).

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
The director SHALL take a defence and a tile from the player (Bunker, Missile Turret; Photon Cannon, Shield Battery,
with a Pylon beside it first when unpowered; Sunken or Spore Colony, a Creep Colony there that then morphs), build its
requirements first, then have a worker build it on that tile. A placement that cannot go there any more is dropped
with a message. Verified by `fp_dirtest`.

#### Scenario: A Bunker on the ramp
- **WHEN** the player places a Bunker on a buildable tile and has a Barracks
- **THEN** a Bunker goes up on that tile

#### Scenario: A Photon Cannon and a Sunken Colony
- **WHEN** a Protoss player places a Photon Cannon on an unpowered tile, or a Zerg player a Sunken Colony on creep
- **THEN** a Pylon goes up beside it, then the cannon; or a Creep Colony goes up there and becomes a Sunken Colony

### Requirement: Larvae, morphs and fighters
For Zerg the director SHALL make units from larvae and Overlords for supply, morph Lurkers from Hydralisks and
Guardians or Devourers from Mutalisks, and morph buildings (Lair, Hive, Greater Spire, Sunken and Spore Colony). For
Protoss it SHALL keep every Carrier's Interceptors and Reaver's Scarabs filled to their capacity. Verified by
`fp_dirtest`.

#### Scenario: Zerglings from larvae
- **WHEN** a Zerg base with a Spawning Pool gets "Zergling x4"
- **THEN** larvae morph into Zerglings (two per egg) until four are made

#### Scenario: A Carrier is armed
- **WHEN** the player has a Carrier with no Interceptors and the money for them
- **THEN** the director has Interceptors built until it holds four
