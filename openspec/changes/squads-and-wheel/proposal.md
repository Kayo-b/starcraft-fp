# Proposal

## Why

With the production director (change 5) the base builds what you ask for, but the army it makes is not yours to lead
yet, and asking still means a command line. Decision G1 puts everything in a first-person wheel; G7 gives the army
three squads. Bunkers and turrets are the one thing placed by hand (G2).

## What Changes

- **Squads** (G7): Escort follows you; Alpha and Bravo take orders (attack here, move here, hold, follow me, defend
  the base). Every production entry names the squad its units join, and units without a squad join Bravo, which
  defends the base. A squad can be larger than 12: orders go out in groups of 12. Commands only, from your own game.
- **The full command wheel** (hold C): Support (missions), Squads, Produce, Research, Build, Expand. Picking a branch
  opens its ring; RMB steps back. Produce adds a list entry: the mouse wheel sets the count, Shift makes it "maintain",
  and the entry's squad is the one chosen under Squads ("new units join"). Research adds a research or upgrade.
  Expand orders an expansion.
- **Bunker and turret placement:** Build → Bunker or Missile Turret shows the building's footprint at the crosshair,
  green where it can go and red where not. LMB places it (the director builds what it needs first, then sends an SCV),
  RMB cancels.
- **`--skirmish`:** a single-player game with your hero and a melee base (Command Center and SCVs), the director, the
  squads and the wheel. The enemy base is idle until change 7 gives it an AI.

## Capabilities

### New Capabilities

- `squads`: the three squads, membership, orders, and how they go out.
- `building-placement`: placing a Bunker or Missile Turret from first person.
- `skirmish-mode`: the single-player hero-and-base game.

### Modified Capabilities

- `command-wheel`: the wheel gains its branches (and keeps the support ring in missions).
- `production-director`: entries name a squad, and placements by hand go through the director.

## Impact

- New `src/fp_squads.h`, `src/fp_wheel.h`. `src/fp_director.h` (squads, placement), `src/fp_play.cpp` (the wheel's
  branches, the footprint, `--skirmish`, the self-test), `src/fp_dirtest.cpp` (squad and placement tests), README,
  `docs/PLAN.md`.
