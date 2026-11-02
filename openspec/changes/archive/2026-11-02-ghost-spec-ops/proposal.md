## Why

The user asked that the single-player spec-ops missions be played as the Ghost class, with cloak and a sniper rifle.
Until now the spec-ops hero was a Marine with Stim Packs, and its only tools were its gun and the support calls.

## What Changes

- A mission hero that is a Ghost (Terran_Ghost, Kerrigan, Stukov or Duran) gets the Ghost class:
  - **G** cloaks and decloaks it with Personnel Cloaking, StarCraft's own rule: it needs the research (heroes do not),
    costs 25 energy and drains energy while it lasts. Only detectors see it then.
  - **Z** raises and lowers a sniper scope. Scoped, the hero's shots deal 300% damage at 150% range and cool down 200%
    as long, and it walks at 50% speed. The view zooms in three times (a third of the field of view, the mouse turning
    as finely) behind a round scope mask.
  - G stays Stim Packs for a Marine or Firebat hero.
- Enemy behaviour respects the cloak. A hero that no detector of a player sees is not seen by that player's soldiers,
  and its shots are not heard. A unit it hits still notices it, and the alarm spreads to where the hero was. Hunters
  follow the hero only while they can see it.
- The HUD shows the Ghost's energy bar, CLOAKED and SCOPE. Mission messages wrap to 70% of the width and sit above the
  HP block, and command feedback moves below the crosshair (the play test's screenshot showed both overlapping).
- Outpost Raid becomes the Ghost's mission: a Ghost with Personnel Cloaking researched. The briefing names the keys,
  and the relay turret is a detector that sees through the cloak.
- `kProtocol` 11 (new commands: cloak, scope).

## Capabilities

### New Capabilities
None.

### Modified Capabilities
- `hero-kit`: the Ghost class (cloak, sniper scope); Stim Packs stay the Marine's G.
- `enemy-behavior`: a cloaked hero is neither seen nor heard by soldiers that cannot detect it.
- `bundled-missions`: Outpost Raid is played as a Ghost.
- `mission-mode`: messages wrap and stay clear of the HP block.

## Impact

`src/fp_fps.h`, `src/fp_behavior.h`, `src/fp_play.cpp`, `src/fp_render.h` (`set_fov`), `src/fp_missions.h`; tests in
`fp_fpstest`, `fp_trigtest` and the mission window self-test (a Ghost plan on Outpost Raid, in `tools/playtests.sh`).
