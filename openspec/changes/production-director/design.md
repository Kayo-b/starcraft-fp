# Design

## Context

See proposal.md. Commands: `Game::select`, `train`, `build(order, type, tile)`, `smart_order`, and (new here)
`research`/`upgrade`. OpenBW's `action_build` takes the builder from the selection: an SCV (`PlaceBuilding`) or a
building for its add-on (`PlaceAddon`, the add-on's tile derived from the building's position). `can_place_building`
refuses tiles the player has not explored. OpenBW's rules for what can be built are hand-written switches
(`unit_can_build`, `unit_can_research`, `unit_can_upgrade`).

## Goals / Non-Goals

**Goals:** a director that gets from a bare base to any Terran goal; one implementation for the player and, in change
7, the AI; correct by OpenBW's rules.

**Non-Goals:** Protoss and Zerg (G10); walling, build-order optimisation, scouting; using the army (squads, change 6).

## Decisions

**D1. The tech graph is a table (`fp_techtree.h`):** for each Terran unit, its producer, required add-on and required
buildings; for each building, its builder and requirements; for each research and upgrade, where it is done and what
it needs (upgrade levels 2-3 need a Science Facility). `fp_dirtest` checks it against OpenBW: in a game with everything,
all are buildable; without each requirement, the ones that need it are not.

**D2. The director acts every 12 frames, from the state as it is.** Commands land a few frames later in multiplayer,
so whatever it ordered is remembered: per producer "busy until", per building plan "pending until", and money spent
this tick. The same thing is not ordered twice before the first could have taken effect. Plans that did not take (a
site got blocked) expire after 20 s and are made again.

**D3. Order of work each tick:** idle workers to minerals; Refineries staffed; supply; SCVs; expansion if ordered; then
the entries in list order. An entry that could produce but cannot afford it stops the walk (G4). Missing requirements
are planned in a fixed order (producer, required buildings, add-on, Refinery), one building of a kind at a time.

**D4. Placement:** tiles in rings around the main Command Center, from 3 to 24 tiles out. A site needs the building's
footprint, plus one tile around it (and the add-on's 2x2 to the right where the building takes one), to be buildable,
free of buildings and resources, and 160 px from any mineral field or geyser. OpenBW's `can_place_building` has the
last word for the footprint itself.

**D5. Expansion sites:** mineral fields grouped by distance (within 320 px). For each group, the nearest tile from its
centre where a Command Center's footprint is buildable and three tiles clear of resources (StarCraft's rule). Checked
from the tile flags, so it works before the site is explored. The SCV is sent there first, and the build command
follows once the site is explored. The nearest group without a town hall within 400 px is taken.

**D6. Batch counting:** an entry remembers the ids of the units of its type that existed when it was added. Every new
id of that type seen afterwards counts as produced.

**D7. Selection:** before acting, the director notes the player's selection; after issuing commands, it selects it
again (the hero, typically).

## Risks / Trade-offs

- [Stale state in multiplayer: units not yet trained when the next tick looks] → D2's memory of what was ordered.
- [Placement can fail on cramped maps] → Rings out to 24 tiles, then the entry reports "no room to build X" in its
  status.
- [The director competes with the player's own manual orders in the sandbox] → It only orders idle workers, its own
  builders and production buildings.

## Migration Plan

Opt-in (`--director`) in this change.
