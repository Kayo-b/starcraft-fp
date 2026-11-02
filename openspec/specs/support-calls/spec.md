# support-calls Specification

## Purpose
The limited support a mission's hero can call in (a Comsat scan, a supply drop, an airstrike), granted by the mission
as charges, so the author paces how much help the player gets.

## Requirements

### Requirement: Charges and cooldowns
Each call SHALL have a number of charges (0 until granted) and a cooldown between uses (currently scan 10 s, drop 20 s,
airstrike 30 s, unless a directive sets it). A call SHALL be refused, with a message saying why, when it has no
charges, is cooling down, the hero is dead, or the crosshair is not on visible floor. Otherwise it uses one charge and
starts its cooldown. Verified by `fp_trigtest`.

#### Scenario: No charges
- **WHEN** the player calls an airstrike with 0 airstrike charges
- **THEN** nothing happens and the HUD says there are no airstrikes left

#### Scenario: Cooling down
- **WHEN** the player calls a second scan 3 s after the first, with a cooldown of 10 s and charges left
- **THEN** it is refused, and the HUD shows the seconds left

### Requirement: Comsat scan
A scan SHALL reveal the area around the target point for the hero's player, as a Comsat Station's Scanner Sweep does
(the same unit, the same radius and duration). Verified by `fp_trigtest`.

#### Scenario: Scouting
- **WHEN** the player scans a point out of sight
- **THEN** a Scanner Sweep of the player's stands there and the player sees what is there

### Requirement: Supply drop
A drop SHALL send one Dropship of the hero's player, invincible, from about 480 px beyond the target point to it. On
arrival (or after 10 s) it heals every one of the player's ground units within 128 px of the point to full hit points.
It then flies back and leaves the map. Verified by `fp_trigtest`.

#### Scenario: Patched up
- **WHEN** the hero at half HP calls a drop at its own position
- **THEN** a Dropship flies in, the hero is at full HP once it arrives, and the Dropship flies off and is gone

### Requirement: Airstrike
An airstrike SHALL send three Wraiths of the hero's player, invincible, from about 640 px beyond the target point,
attack-moving to it. For 10 s after arriving they fight the enemies within 320 px of the point under OpenBW's own rules
(going for the nearest one when idle), sooner done if none is left there. Then they fly back and leave the map. Kills by
the Wraiths count for the player. Verified by `fp_trigtest`.

#### Scenario: Clearing a nest
- **WHEN** the player calls an airstrike on two enemy Zerglings
- **THEN** Wraiths fly in, kill them, and leave, and the player's kill count rises by 2

### Requirement: Support units leave without a trace
The Dropship and Wraiths SHALL be removed when they leave. They count neither as the player's units in trigger
conditions after they are gone nor as deaths, and nobody can kill them. Verified by `fp_trigtest`.

#### Scenario: After the airstrike
- **WHEN** the Wraiths have left the map
- **THEN** the player owns no Wraiths and has no Wraith deaths

### Requirement: Calls are commands
A call SHALL go out as a command and take effect in the simulation, so a recording replays it and two games stay in
step. The charges, cooldowns and calls in progress are part of the state hash. Verified by `fp_trigtest` (two runs with
the same calls agree on every frame).

#### Scenario: Same calls, same game
- **WHEN** the same mission is run twice with the same calls on the same frames
- **THEN** both runs hold the same state on every frame

### Requirement: Support HUD
In a mission with any support granted, the HUD SHALL list each call with its key (1 scan, 2 drop, 3 airstrike), its
charges, and its cooldown seconds when cooling down. Keys 1-3 SHALL make the call at the crosshair. Verified by the
mission window self-test.

#### Scenario: Calling by key
- **WHEN** the player presses 1 with the crosshair on the floor and a scan charge left
- **THEN** a scan is made there and the HUD shows one charge fewer

### Requirement: The airstrike picks what it can attack
The airstrike's Wraiths SHALL only be sent after enemy units they can attack: not loaded or hidden, not invincible,
and not undetected by the caller. Untested (OpenBW refuses such attacks on its own; the check keeps the Wraiths from
idling on them).

#### Scenario: Cloaked enemy at the point
- **WHEN** the only enemy within the strike radius is an undetected cloaked unit
- **THEN** the Wraiths are not ordered to attack it and leave once the strike finds nothing

### Requirement: Calls bring the race's units
The support calls SHALL bring the caller's race's units. Terran: a Comsat scan, a Dropship, three Wraiths. Protoss: an
Observer, a Shuttle, three Scouts. Zerg: an Overlord, an Overlord, three Mutalisks. The call names and directives stay
scan, drop and airstrike. The HUD and the command menu SHALL show the race's titles and the units' icons. Verified by
`fp_trigtest` and the squad window self-tests.

#### Scenario: Protoss
- **WHEN** the player of Fenix's Vanguard calls the airstrike
- **THEN** three Scouts of theirs come, and the menu calls it "Scout strike"

### Requirement: An eye over the point
For Protoss and Zerg, the scan SHALL be an Observer or Overlord of the caller's over the point: invincible, a detector,
removed after 15 s (`Support::kEyeSeconds`) without counting as a death. A drop of any race SHALL restore the shields of
the ground units it heals. Verified by `fp_trigtest`.

#### Scenario: Overlord
- **WHEN** the player of Hunter Killer calls the scan beside the hero
- **THEN** an Overlord of theirs is there, and 16 s later it is gone
