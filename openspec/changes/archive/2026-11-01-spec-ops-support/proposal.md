# Proposal

## Why

A mission's hero is one Marine against the world (decision S3). Spec-ops play needs the limited support the player can
call in, and a way for the mission author to grant it and to set up the hero's kit. All of it has to work from the
StarEdit map itself, which can only hold StarCraft's own trigger actions (S1, S2).

## What Changes

- `fp:` directives: a trigger's Comment action whose text starts with `fp:` is read as directives when the trigger runs,
  for the player whose trigger it is. StarEdit and real StarCraft ignore comments, so the map stays valid in both.
  Directives grant support charges, set cooldowns and set the hero's kit. Unknown directives are reported.
- Support calls, charge-based with a cooldown each (S3): **Comsat scan** (reveals an area, as a Comsat Station does),
  **supply drop** (a Dropship flies in and heals your units at the point), **airstrike** (three Wraiths fly in, fight at
  the point for a while, and leave). The support units are real simulated units, so OpenBW decides the fighting. They are
  invincible and leave the map afterwards without counting as deaths. Every call is a command, so recordings and
  multiplayer stay in step.
- Hero kit: directives scale the hero's fire rate, range and damage, and heal it. G uses Stim Packs where the hero's
  player has researched them (StarCraft's own ability: 10 HP for faster fire, and faster free movement while it lasts).
- A command wheel: hold C to open it at the crosshair, move the mouse to pick a support call, release (or LMB) to call
  it at the floor point the crosshair was on, RMB to cancel. Keys 1, 2 and 3 call scan, drop and airstrike directly. The
  wheel has the support branch only; squads and production come in change 6.
- HUD: each call's charges and cooldown, and the wheel.

## Capabilities

### New Capabilities

- `mission-directives`: `fp:` directives in trigger comments: syntax, the directives, when they apply, reporting.
- `support-calls`: the three calls, their charges and cooldowns, what each does in the game, and their HUD.
- `hero-kit`: the hero's tuning from directives, healing, and Stim Packs.
- `command-wheel`: the radial menu held on C: opening, picking, confirming, cancelling, and its target.

### Modified Capabilities

None. The mission HUD gains a panel through `support-calls`, and `mission-mode`'s requirements are unchanged.

## Impact

- New `src/fp_support.h` (directives, calls, kit). `src/fp_fps.h` (support and stim messages, kit tuning, stim
  effects), `src/fp_mission.h` (comments to directives, support units' removal not counting as deaths),
  `src/fp_play.cpp` (keys, wheel, HUD, self-test), `src/fp_parity.h` (the demo mission grants support),
  `src/fp_trigtest.cpp` (support tests), README, `docs/PLAN.md`.
- `kProtocol` goes up: new command kinds.
