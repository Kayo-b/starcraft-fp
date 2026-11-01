# Proposal

## Why

In a mission, computer players do nothing but what their triggers say (there is no AI), and StarCraft's idle units only
shoot what wanders into range. A spec-ops mission needs enemies that guard their posts, notice the hero, raise the alarm
and lose track of it again, so that stealth, timing and support calls matter. It also needs a real mission to play from
insertion to evac: roadmap step 4, after which single player is playable end to end.

## What Changes

- Enemy behaviour for computer players' ground units in missions:
  - **Guard:** each unit keeps a post (where it starts, or where its trigger-given patrol starts) and stays there.
  - **Notice:** it notices the hero within its sight range, unless the hero is on higher ground. It also hears the hero's
    shots within 384 px, and a unit the hero damages always knows.
  - **Alert:** the alarm spreads to the same player's units within 320 px. Alerted units attack-move to where the hero was
    last seen.
  - **Search and return:** with no contact for 10 s they go back to their posts, and patrols resume.
- Two more directives, for the player whose trigger runs them: `fp: hunt LOCATION` (that player's units there always know
  where the hero is, and chase it) and `fp: hold LOCATION` (units there never leave their post; they fight from it).
- A HUD indicator: DETECTED while any enemy has seen or heard the hero in the last 3 s, UNDETECTED otherwise.
- "Outpost Raid", the first bundled mission (Bottleneck's terrain): insertion, a ridge to scout from (an airstrike is
  granted there), a relay turret to destroy (a drop is granted, and the outpost hunts you), an evac point. Patrols and
  guards use the behaviour above. `build/missions` writes it, and the demo mission, as `.scm` files. They open in
  StarEdit and StarCraft (where the comments do nothing).

## Capabilities

### New Capabilities

- `enemy-behavior`: how computer players' units guard, notice, alert, search and return in missions.
- `bundled-missions`: the missions this project ships as code (Outpost Raid, the demo), and the tool that writes them.

### Modified Capabilities

- `mission-directives`: the known directives gain `hunt` and `hold`.

## Impact

- New `src/fp_behavior.h`, `src/fp_missions.h`, `tools/missions.cpp`. Changed: `src/fp_support.h` (directives handed to
  the behaviour), `src/fp_fps.h` (the hero's shots heard), `src/fp_play.cpp` (behaviour in missions, the indicator, the
  self-test plan on the demo mission), `src/fp_parity.h` (the demo moves to `fp_missions.h`), `tools/parity_maps.cpp`,
  `src/fp_trigtest.cpp`, Makefile, README, `docs/PLAN.md`.
- `kProtocol` goes up (the behaviour changes the simulation in missions; missions are single player, but the rule holds).
