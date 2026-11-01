# Proposal

## Why

In the first-person multiplayer game you play the hero; you don't select buildings or place them (decisions G2-G6). You
say what you want and how many ("Siege Tank x4"), and the game builds whatever that needs: buildings, add-ons, research,
supply, gas, and the workers to pay for it. This is the engine behind the wheel's Produce branch (change 6) and the AI
opponent (change 7).

## What Changes

- A production director for one player (Terran first, G10):
  - It keeps a production list. Each entry is a unit type, a research or an upgrade, with a count and a mode: batch
    (default; the entry finishes when that many have been produced) or maintain (losses are replaced).
  - List order is funding priority (G4): an entry waiting for money holds back the entries below it. An entry waiting
    for a building does not.
  - It resolves each entry's tech path from its own Terran tech graph (G11), which is checked against OpenBW's own
    build/research/upgrade rules. It places buildings itself near the main base (and add-ons on their buildings),
    sends an SCV, and adds a second or third production building when one cannot keep up and money piles up.
  - Automatic economy (G5): it trains SCVs up to what the bases can use, sends idle workers to minerals, builds supply
    ahead of need, and builds and staffs a Refinery when something on the list needs gas.
  - An expand order (G6): an SCV takes the nearest free base with a Command Center. The HUD prompts it when the main
    base's minerals are 75% gone.
- Everything goes out as ordinary StarCraft commands from the player's own game (G8), so multiplayer, recordings and
  the opponent's view are unchanged. The director puts the player's selection back after acting.
- `--director` turns it on in the sandbox and in multiplayer games (change 7 makes it the default there).
  `--produce "siege_tank:4,marine:12:maintain"` fills its list from the command line. A panel lists the entries and
  their state.

## Capabilities

### New Capabilities

- `production-director`: the list, its modes and priority, the tech graph, building placement, the automatic economy,
  expansion, and how it acts through commands.

### Modified Capabilities

None.

## Impact

- New `src/fp_director.h`, `src/fp_techtree.h`, `src/fp_dirtest.cpp`. `src/fp_game.h` (research and upgrade
  commands), `src/fp_play.cpp` (options, the panel, the prompt), Makefile (`fp_dirtest` in `make test`), README,
  `docs/PLAN.md`.
