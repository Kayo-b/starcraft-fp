# Proposal

## Why

Spec-ops missions (roadmap changes 2-4) put one Marine against the world, and the hero does not feel like an FPS
character yet. It walks through units and buildings, free movement is opt-in although the plan locked it as the
default (finding F1 of `baseline-specs`), a shot gives no sign that it hit, being hit gives no direction, and there is
no map, compass or help in first person. This is PLAN milestones M7-M9.

## What Changes

- **BREAKING (default):** free movement becomes the `--fps` default. `--fps-order-move` selects the order-driven
  mode; `--fps-move-shoot` stays accepted (a no-op alias). This applies in multiplayer as well, where both players must
  use the same mode, as before.
- `--speed` also scales the free-movement top speed: 192 px/s at the default 90, in proportion.
- A free-moving hero collides with buildings (any owner, mineral fields and geysers included) and with other players'
  ground units, sliding along them. The hero's own player's units do not block it.
- Combat feedback in first person: a tracer for every shot, an impact puff where a shot lands, a hit marker on the
  crosshair (red on a kill), a directional damage indicator toward the attacker, and a low-HP effect.
- First-person HUD: a minimap (terrain, unit dots, the view cone), a compass strip, a help overlay (H), `--fov DEG` and
  `--sens X`.
- Not in this change: enemy projectiles and impacts drawn in the world (M4: sprites as the original draws them); the
  wave mode's game loop (M10: difficulty curve, score, best wave) is dropped from the plan, since spec-ops missions
  replace the wave mode as the single-player game. The wave mode stays as it is.

## Capabilities

### New Capabilities

- `fp-hud`: what the first-person view shows around the scene: minimap, compass, help overlay, field of view and mouse
  sensitivity.

### Modified Capabilities

- `hero-movement`: free movement is the default; `--speed` scales it; the hero collides with buildings and other
  players' ground units; the camera's prediction may differ from the simulation when a moving unit blocks the hero.
- `fp-combat`: shot tracers, impact puffs, hit marker, directional damage indicator and low-HP effect.

## Impact

- `src/fp_fps.h` (collision, speed scaling), `src/fp_play.cpp` (defaults and options, feedback, HUD, self-tests),
  `src/fp_render.h` (a world-to-screen projection for effects), `src/fp_topdown.h` (a minimap into any frame, with a
  view cone), `src/fp_fpstest.cpp` (collision tests), README, `docs/PLAN.md`.
- Multiplayer: the start check already compares the movement mode and `--speed`. The default flips for both players
  alike. `kProtocol` goes up, because a hero now moves differently given the same commands.
