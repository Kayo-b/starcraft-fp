# Design

## Context

See proposal.md for the why.

**Fog.** In free movement the simulation itself places the hero with OpenBW's `move_unit` (`Fps::steer`, in every
game of a match). Unlike a unit's own movement (`execute_movement` → `refresh_unit_vision` when the tile changes),
`move_unit` does not reveal anything. Vision therefore came only from OpenBW's refresh every 100 frames, which clears
every tile and lets each unit add its sight again.

**The wheel.**
- `fp_wheel.h` holds the tree of entries. `fp_play.cpp` builds the tree, does its actions (`wheel_do`), draws it and
  drives it in the mission and skirmish self-tests.
- What an action does stays as it was: support calls, director entries, squad orders, placement, expanding. Only the way
  of picking changes.

**Data.**
- `unit\cmdicons\cmdicons.grp` is a classic GRP: 390 frames of 36x34. Each pixel is a shade from 1 (light) to 15
  (dark); a few pixels are 16 or more.
- `game\ticon.pcx` is a 96x1 image. It holds six ramps of 16 palette indices: 0 yellow, 1 grey, 2 white, 3-5 variants.
  Its own 256-colour palette gives the colours.
- The frame numbers:
  - units: the unit id (0 Marine, 125 Bunker);
  - research and upgrades: OpenBW's `tech_type_t::icon` and `upgrade_type_t::icon`;
  - orders: 228 move, 229 stop, 230 attack, 236 cancel, 255 hold.
- These files are extracted from the user's own install into the data directory. They are local use only and never
  committed, like all game data. The decoder reads the published formats (GRP frames with their RLE rows, PCX RLE);
  nothing comes from the game's code.

## Goals / Non-Goals

**Goals:**
- the fog clears as the hero walks;
- one keyed menu for every mode, with the same actions as before;
- the original icons.

**Non-Goals:**
- clicking menu entries with the mouse, since the mouse aims;
- BW's own hotkey letters (M Marine, F Firebat): the letters follow the list order;
- the other races' entries, since the director is Terran only;
- HD icons.

## Decisions

**D1. Refresh the hero's vision on a tile change, in the simulation.**
- In `Fps::steer`, when `move_unit` puts the hero on another tile, call OpenBW's `refresh_unit_vision`. This is the rule
  OpenBW applies to a unit moving on its own.
- It runs in the simulation step, the same in every game and in playback, so lockstep holds.
- It changes the simulation state (tile visibility), so `kProtocol` goes to 9. Older recordings and peers are refused
  with the existing message.
- *Alternative:* refresh in the renderer, from the predicted camera position. Rejected: the fog is game state, and
  targeting, the `detected` status and the remembered buildings read it.

**D2. A menu model like the wheel's (`fp_menu.h`), keyed instead of steered.**
- `MenuItem`: a label, an action and argument, an icon frame, a `counted` flag, and its children. An entry with
  children is a page.
- `Menu` holds the page stack and an entry waiting for a count. It also maps a key to an entry: digits on the first
  page, letters below.
- `press(key, shift)` returns the action to do with its count and keep flag, or nothing. `back()` and `close()` move
  through the pages.
- It is a pure model, so `fp_dirtest` checks it without a window.
- `fp_play.cpp` keeps the tree building and the action switch it had (renamed). It sends the keys to the menu before its
  own key bindings, and draws the menu.
- *Alternative:* letters on every page, including the first. Rejected: the first page doubles as the mission's support
  page, and 1/2/3 are already those calls.

**D3. The menu takes keys, not the mouse.**
- Key-down events go to the menu while it is open. Key-up events still update the held-key table, so a walk key held
  before opening keeps walking until released, and a key pressed while open does not start a walk.
- Mouse motion and LMB keep aiming and firing. RMB goes back one page, since "move here" and the menu's back can't both
  have it.
- Esc closes the menu instead of releasing the mouse. C on the first page closes it; below the first page C is the
  letter C.
- *Alternative:* skip W, A, S and D in the letters so walking continues. Rejected: the letters would no longer be a plain
  index.

**D4. The aim is taken when the entry is picked**, from the current crosshair pick (`Pick`). The wheel had to note it at
opening because the mouse steered the wheel; here the mouse is free.

**D5. Icons (`fp_icons.h`).**
- A decoder of the GRP and the PCX: bounds-checked, and it refuses malformed files.
- `rgba(frame, ramp)` gives 36x34 ARGB pixels. Shades 1-15 map through the ramp to the PCX palette, 16 and up are black,
  and transparent pixels stay transparent.
- `Assets::icons()` loads the pair once from the data directory. Without them it returns nullptr and the menu is text
  only.
- `fp_play.cpp` caches one SDL texture per frame and ramp it draws.
- Ramps:
  - 0 (yellow): can be done;
  - 1 (grey): cannot be done now (no charge, cooling down, researched, last level);
  - 2 (white): the entry waiting for a count.

**D6. The pages** (director games):
1. Produce: the 12 Terran units the director makes, then "remove the last entry";
2. Research: 11 researches;
3. Upgrades: 15 upgrades;
4. Squads: Escort, Alpha and Bravo, each with its orders and "new units join";
5. Build: Bunker and Missile Turret;
6. Expand: an action;
7. Support: only when the game has support calls.

In a mission without a director, the first page is the three support calls. A long page is drawn in columns so it fits
below the minimap.

## Risks / Trade-offs

- [A menu key pressed while open does not walk] → The menu is open for a few key presses, and walk keys held from before
  still walk.
- [Esc no longer releases the mouse while the menu is open] → Esc closes the menu first, and a second Esc releases the
  mouse.
- [Old recordings no longer play] → They were made with the late fog. The message names both protocol numbers, and
  the recordings stay on disk.
- [Ramp meanings are inferred from the colours, not from documentation] → Only the yellow, grey and white rows are used,
  and each is checked by eye in the self-test screenshots.

## Migration Plan

- Nothing to migrate: the wheel's actions are the menu's.
- The README tells the user how to extract the two icon files. Without them the menu is plain text.
