# Proposal

## Why

The user's first play check of changes 0-7 (2026-11-02) found two problems:
- **The fog clears late.** The hero has to walk well into a fogged area before it clears.
- **The command wheel does not work well.** The user asked for a plain menu instead: letter and number indexes, with the
  game's original icons for units, buildings and tech.

## What Changes

- **The hero's sight follows it.** In free movement the hero now reveals the fog as soon as it enters a new tile, as
  OpenBW does for units walking on orders. Before, only OpenBW's vision refresh every 100 frames (about 4 s) cleared it.
- **The command menu replaces the command wheel.** **BREAKING:** the wheel, held on C and steered with the mouse, is
  removed.
  - C opens a key-driven menu:
    - the first page's entries are numbered (Produce, Research, Upgrades, Squads, Build, Expand, Support);
    - the pages below are lettered (A Marine, B Firebat...);
    - production then asks how many: a digit, or Shift+digit to keep that many.
  - Each entry shows the original command icon (`unit\cmdicons\cmdicons.grp`), tinted with the game's own ramps
    (`game\ticon.pcx`): yellow when it can be done, grey when not. Entries also show the cost, or the charges and
    cooldown.
  - Without the icon files the menu works as text only.
  - The mouse keeps aiming and LMB keeps firing while the menu is open. Orders aimed at a spot use the crosshair at the
    moment the entry is picked.
  - Backspace or RMB goes back one page, Esc closes.
  - Produce lists every Terran unit. Research and the upgrades have a page each.
- **Protocol 9:** the hero's vision is part of the simulation, so recordings and peers of protocol 8 are refused.

## Capabilities

### New Capabilities

- `command-menu`: the key-driven menu the hero commands through from first person: pages, keys, counts, icons, aiming.

### Modified Capabilities

- `command-wheel`: removed, replaced by `command-menu`.
- `fog-of-war`: the hero's sight is applied when it enters a new tile.
- `building-placement`: Bunker and Missile Turret are chosen in the menu's Build page.
- `multiplayer-fp`: each player commands through the menu.
- `skirmish-mode`: the player has the menu.

## Impact

- **New files:** `src/fp_menu.h` (the menu model) and `src/fp_icons.h` (the GRP and PCX icon decoder).
- **Removed:** `src/fp_wheel.h`.
- **Changed sources:**
  - `src/fp_fps.h`: the vision refresh.
  - `src/fp_game.h`: `kProtocol` 9.
  - `src/fp_assets.h`: loads the icons.
  - `src/fp_play.cpp`: the menu's input, drawing and self-tests.
- **Tests:** `src/fp_fpstest.cpp` (the fog check), `src/fp_dirtest.cpp` (menu model and icon checks).
- **Build and docs:** the Makefile, README and `docs/PLAN.md` (decision G1).
- **Data:** two more files to extract from the user's own install (230 KB and 1 KB), local only, as before.
