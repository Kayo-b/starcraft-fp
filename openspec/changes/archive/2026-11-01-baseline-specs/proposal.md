# Proposal

## Why

The project's direction has grown past what `docs/PLAN.md` (a milestone log) can carry. Two game modes are now
planned on one engine (a first-person commander multiplayer and single-player spec-ops missions, later the original
campaigns), and they share pieces (a command wheel, a trigger engine, a production director). Before building any of
them, the behaviour that already exists needs to be written down as specs, so each later change is a delta against a
known baseline rather than against the code and a diary.

## What Changes

- Adopt spec-driven development: `openspec/specs/` becomes the statement of what the game does; each later milestone
  is an OpenSpec change (one branch per change, as `docs/PLAN.md` already does per milestone).
- Backfill specs for the capabilities already built (Phases 0-2 done items, Phase 4, Phase 5 of `docs/PLAN.md`),
  describing observed behaviour and the tests that check it. No code or behaviour changes.
- Record the game direction and the order of work (below) in this change's design and move the roadmap into
  `docs/PLAN.md`, replacing its unrevised Phase 3 ("commander mode") sketch, so it survives this change's archiving.
- Add the project's standing constraints to `openspec/config.yaml` (local-use Blizzard data and models, no decompiled
  code in the repo, clean-room behaviour notes, branch per change).

### Direction and roadmap (context for later changes)

StarCraft in first person. Multiplayer: you are the hero and command through a first-person wheel; a production
director builds whatever tech path the requested units need; three fixed squads. Single player: spec-ops missions
written with StarCraft's own triggers in StarEdit, extended by `fp:` comment directives (support calls, hero kit);
the original campaigns later. Decisions and their status are in `design.md`.

| # | Change | Delivers |
|---|--------|----------|
| 0 | `baseline-specs` (this) | specs for what is built; roadmap; config constraints |
| 1 | fp-feel | PLAN M7-M9: collision with units and buildings, combat feedback, HUD |
| 2 | trigger-engine-core | the spec-ops subset of trigger conditions and actions; parity harness against 1.16.1 |
| 3 | spec-ops-support | `fp:` directives, support calls, hero kit, command wheel (support branch only) |
| 4 | enemy-behavior | guard, patrol, alert; the first StarEdit mission (spec-ops playable end to end) |
| 5 | production-director | goals, tech graph, automatic economy, expand order |
| 6 | squads-and-wheel | three squads, the full wheel, bunker and turret placement |
| 7 | mode-multiplayer-fp | TvT rules, AI opponent through the director (multiplayer playable) |
| 8 | trigger-engine-full | Use Map Settings compatibility |
| 9 | campaign-ai, campaign-mode | `aiscript.bin` interpreter; the original campaigns in first person |

Phase 1 rendering leftovers (M3.6, M4, M5, M6) stay as their own changes, taken when something needs them (M8's hit
feedback likely needs M4's projectiles).

## Capabilities

### New Capabilities

The inventory below is from `docs/PLAN.md` and the README; it is confirmed against the code and tests while the specs
are written.

- `world-rendering`: the first-person world: minitile heightfield terrain, cliffs and ramps from the map's art, map
  edge, 3D models for buildings and minerals, unit sprites, model modes, eye height and grounding.
- `fog-of-war`: what one player sees: lit, seen and unexplored brightness, remembered buildings, cloaked and burrowed
  units, and the simulation rule that drops shots at undetected units.
- `hero-movement`: order-driven and free movement of the first-person hero: deterministic integer physics, wall
  slide, input as commands, predicted camera, drawing between simulation frames.
- `fp-combat`: shooting from first person: trigger-held fire, aim assist, range and line of sight, crosshair states,
  misses, weapon tuning, combat HUD.
- `fp-wave-mode`: the single-player wave survival game: wave composition per enemy race, spawning, enemy AI, restart.
- `topdown-view`: the classic top-down camera in every mode: drawing from the HD art, selection, orders, minimap,
  switching to and from first person.
- `multiplayer-lockstep`: 1v1 over TCP: lobby, start checks, latency from the round trip, one command path, state
  hash per frame, pacing, hero respawn, melee victory and defeat.
- `game-recording`: `.fpr` recordings of every game and their playback, frame for frame, through either player's
  eyes.
- `viewer-modes`: the non-FPS ways to be in the world: watching a StarCraft replay from inside it, a map with neutral
  units only, the live sandbox (select, order, possess, train and build from first person) and the inspect camera.

### Modified Capabilities

None: `openspec/specs/` is empty.

## Impact

- New files only: `openspec/specs/*/spec.md` (via this change's delta specs), `openspec/config.yaml` context and
  rules, and a revised `docs/PLAN.md` (Phase 3 replaced by the roadmap, a pointer to OpenSpec).
- No source, test or build changes. Existing tests (`make test`, the window self-tests, `tools/golden.sh`) are the
  evidence the specs cite; where a requirement has no test today, the spec says so rather than inventing one.
