## Context

Support, the hero kit and the bundled missions were written for Terran. OpenBW already runs every race's rules:
Burrowing, shields, detectors. This change only uses OpenBW's rules and the game's own unit data and icons (local use
only, never committed); nothing comes from the 1.16.1 executable.

## Goals / Non-Goals

**Goals:** a Zerg or Protoss hero that plays as its race in first person, in missions and wherever a hero is played,
with support from its own race; missions to play it.

**Non-Goals (next):** a Protoss and a Zerg production director, so the multiplayer command layer works for them. Zerg
production goes through larvae and drones that become buildings, and Protoss through power; each is its own change.
Race abilities beyond burrow (Protoss heroes have none on G yet).

## Decisions

**D1. One call set, three kits.** The calls and their directives stay race-neutral (scan, drop, airstrike). A table
(`Support::kit`) gives each race its eye, carrier and striker. The Protoss and Zerg "scan" is a real detector flying
over the point. It is invincible and removed after 15 s without counting as a death, like the other support units. A
drop restores shields as well as life.

**D2. Burrow is StarCraft's, on the hero alone.** A command (`kMsgBurrow`) issues the Burrowing order or unburrows,
under `unit_can_use_tech(Burrowing)`. While the hero is underground (burrowing, burrowed or coming up), free movement
leaves it to OpenBW: its mover is held on the unit and shots are refused. A "come up" asked for while it is still
digging in is remembered (hashed) and done once it is down. That fixes the feel problem the play test found.

**D3. G and Z wherever a hero is played.** They are commands like the stim already was, applied in both games.

**D4. The map's races.** `Game::open_mission` reads the map's SIDE section itself and keeps fixed races.

**D5. Missions from one layout.** `squad_mission(SquadMission)` builds Raynor's Raiders, Fenix's Vanguard and Hunter
Killer from a description: hero, squad, the crossing's pack, the base, its defence and guards, the waves' unit, and the
texts.

## Risks / Trade-offs

- Mission maps that set computer players to a race but relied on our Terran default now get that race. Only supply and
  race checks differ; the bundled missions were checked.
