# command-menu Specification

## Purpose
The key-driven menu the hero commands through without leaving first person (decision G1, after the first play check):
support calls, production, research, squads, defences and expansion, picked with a few keys while still aiming.

## Requirements

### Requirement: Opening the menu
Pressing C in the hero's first-person view SHALL open the command menu at its first page. It SHALL be drawn beside the
crosshair, not over it. While it is open, the mouse still aims, LMB still fires and walk keys already held stay held.
Other keys go to the menu. Verified by the mission and skirmish window self-tests.

#### Scenario: Open while aiming
- **WHEN** the player presses C and then moves the mouse
- **THEN** the menu is drawn and the camera turns with the mouse

### Requirement: Keys pick entries
The first page's entries SHALL be numbered 1-9. The entries of every page below it SHALL be lettered A-Z. Pressing an
entry's key opens it if it is a page, or does it if it is an action, and the menu then closes. Keys that pick nothing
do nothing. Verified by `fp_dirtest` and the skirmish window self-test.

#### Scenario: A squad order
- **WHEN** in a skirmish the player presses C, the Squads number, B (Alpha), then A (attack here)
- **THEN** Alpha attack-moves to the floor point under the crosshair and the menu closes

### Requirement: The pages
In a mission the first page SHALL be the support calls: 1 scan, 2 supply drop, 3 airstrike, the same numbers as the
direct keys. A mission with a squad SHALL add 4 Squad, a lettered page: A Follow me, B Attack here, C Move here, D Hold.
In skirmish and multiplayer games the first page SHALL be Produce, Research, Upgrades, Squads, Build and Expand, with
Support last when the game has support calls. Verified by the mission and skirmish window self-tests.

#### Scenario: Airstrike from the menu
- **WHEN** in a mission the player presses C, then 3
- **THEN** an airstrike is called at the floor point under the crosshair

#### Scenario: The squad moves where the crosshair is
- **WHEN** in Raynor's Raiders the player presses C, 4, then C with the crosshair on the floor
- **THEN** the squad's order is "move" to that point, and the menu closes

### Requirement: Aim at the moment of the pick
An entry aimed at a spot (a squad's attack or move, a support call) SHALL use the floor point under the crosshair when
its key is pressed. With the crosshair off the floor it SHALL be refused with a message and the menu SHALL stay open.
Verified by the skirmish window self-test.

#### Scenario: Aiming after opening
- **WHEN** the player opens the menu, turns to another spot, then picks Alpha's "attack here"
- **THEN** Alpha attack-moves to the spot under the crosshair at the pick, not where it was at the opening

### Requirement: Counts for production
Picking a unit in Produce SHALL ask how many: 1-9, or 0 for 10. Shift held with the digit SHALL make it a maintain
entry. The entry goes to the end of the production list for the squad chosen under Squads ("new units join", Bravo by
default). Produce SHALL list every combat unit of the player's race the director can make, plus "remove the last
entry". Verified by `fp_dirtest` and the skirmish window self-tests.

#### Scenario: Marines for Alpha
- **WHEN** the player chooses "new units join Alpha", then presses C, 1 (Produce), A (Marine) and 6
- **THEN** the list ends with "Marine x6" for Alpha

#### Scenario: Keep Medics
- **WHEN** the player picks Medic and presses Shift+4
- **THEN** the list ends with a maintain entry of 4 Medics

#### Scenario: Zerglings for a Zerg player
- **WHEN** a Zerg player presses C, 1, A and 4
- **THEN** the list ends with "Zergling x4"

### Requirement: Research and upgrades
Research SHALL list every research of the player's race, and Upgrades every upgrade of it. Picking one adds it to the
production list. For an upgrade, that is the level after the player's current or listed one. A research that is
researched or listed, or an upgrade whose last level is reached or listed, SHALL be shown as not available and SHALL
NOT be added. Verified by the skirmish window self-tests.

#### Scenario: Stim Packs twice
- **WHEN** the player picks Stim Packs, then picks it again
- **THEN** the list holds one Stim Packs entry and a message says it is researched or listed already

#### Scenario: Infantry Weapons twice
- **WHEN** the player picks Infantry Weapons twice
- **THEN** the list holds Infantry Weapons level 1, then level 2

### Requirement: Going back and closing
Backspace or RMB SHALL go back one page, or cancel the count; on the first page it closes the menu. Esc and C on the
first page SHALL close it. Nothing is done. Verified by the mission window self-test.

#### Scenario: Cancel
- **WHEN** the player opens the menu in a mission and presses Backspace
- **THEN** the menu closes and no support call is made

### Requirement: Entries show their icon and state
Each entry SHALL show its key, its original command icon when the icon files are in the data directory, its name, and
its cost or its charges and cooldown. An entry that cannot be done now is drawn grey. Without the icon files the menu
SHALL work as text. Verified by `fp_dirtest` (decoding) and the window self-tests.

#### Scenario: Original icons
- **WHEN** `unit/cmdicons/cmdicons.grp` and `game/ticon.pcx` are in the data directory and the player opens Produce
- **THEN** each unit is shown with its own icon from that file, in the game's yellow tint

#### Scenario: A spent support call
- **WHEN** the airstrike has no charge left
- **THEN** its entry is drawn grey with "x0"
