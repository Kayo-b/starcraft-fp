# Design

## Context

See proposal.md for why. Relevant current state:

- `openspec/` was initialised with an empty `specs/` and the template `config.yaml`. The project's knowledge is in
  `docs/PLAN.md` (locked decisions, a milestone log with what each milestone did and how it was tested) and `README.md`
  (modes and controls).
- Every human command goes through `Game::command()` / `custom()` as OpenBW replay-format actions
  (`src/fp_game.h:193`): select (at most 12 units), train, build, orders. Single player applies them at once,
  multiplayer sends them for the same frame in both games, recordings store them.
- OpenBW's trigger runtime covers melee only: 5 conditions (command, bring, elapsed time, opponents, always) and 13
  actions (victory, defeat, preserve, wait, AI script, kill/remove unit, remove at location, set resources, move
  location, create unit, order, set unit resources; `bwgame.h:18887`, `19041`). Unknown types are errors. There is
  no computer player and no `aiscript.bin` interpreter. The map loader already reads `MRGN`, `TRIG` and `STR `.
- OpenBW's tech requirements are hand-written checks (`unit_can_build`, `unit_can_research`, `unit_can_upgrade`,
  `bwgame.h:17324` and on), not a data graph. `can_place_building` (`bwgame.h:2508`) checks a placement.
- Remastered's `StarCraft.exe` is encrypted at rest (`.text` entropy 8.0, `casc-scratch/FINDINGS.md`). A classic
  1.16.1 install is at `~/.wine/drive_c/GOG Games/Starcraft`. Its `StarCraft.exe` is plain code (`.text` entropy
  6.76), and `StarEdit.exe`, `StarDat.mpq` and `BrooDat.mpq` are there too.

## Goals / Non-Goals

**Goals:**
- Specs that describe the built behaviour accurately enough for later changes to write deltas against, each
  requirement traced to the test that checks it, or marked untested.
- One decision record for the game direction, so changes 1-9 start from settled choices instead of re-deciding them.

**Non-Goals:**
- No behaviour changes, refactors or new tests in this change. Gaps found while writing specs become items in the
  relevant later change (or a new one), not fixes here.
- Specs for planned capabilities (command wheel, director, trigger engine, ...). Each is written in its own change.
- Rendering internals (raycaster structure, thread split, caches) beyond what is observable: frame budgets and what
  is drawn are behaviour; how the columns are split is not.

## Decisions

### Backfill approach

**B1. Specs describe observed behaviour, with evidence.** Each requirement comes from `docs/PLAN.md`, the README, or the
code, and its scenarios cite the existing check (`fp_terraintest`, `fp_fpstest`, `fp_nettest`, `fp_fogtest`,
`fp_topdowntest`, `fp_gametest`, the window `--selftest-input` plans, `tools/golden.sh`). Where only a person's play
check covers something (feel), the spec says so. *Alternative:* aspirational specs that also cover what should
happen. Rejected: it mixes this change with later ones, and a baseline that is wrong in places is worse than no
baseline.

**B2. Capability boundaries follow behaviour, not files.** Nine capabilities (proposal.md). The replay viewer, map view,
live sandbox and inspect camera share `viewer-modes`: they share controls and none has a hero. `fog-of-war` is its own
capability, not part of `world-rendering`, because it carries a simulation rule (shots at undetected units) and both
views use it. Recordings are separate from lockstep because single player records too. *Alternative:* one spec per
source file. Rejected: `fp_play.cpp` spans every mode.

**B3. Numbers that are tuning, not contract, are stated as current defaults.** Wave sizes, speeds, latency margins and
frame budgets are written as "currently N (option `--x`)", so a later tuning change is a small delta rather than a
contradiction.

### Game direction (decision record for changes 1-9)

Status: **confirmed** by the user during exploration (2026-11-01), or **proposed** (a default not yet confirmed; the
owning change confirms or revises it).

| # | Decision | Status |
|---|----------|--------|
| G1 | Multiplayer control model A: you play the hero; squads and production are commanded from a first-person wheel; a top-down tactical map while TAB is held is optional. (Over B, today's F mode switch, and C, strict first person without any map.) | confirmed |
| G2 | You never select or place buildings. A production goal ("Siege Tank x4") pulls in its whole tech path: buildings, add-ons, research, supply, gas. Exception: bunkers and turrets, placed by hand at the crosshair with a footprint preview. | confirmed |
| G3 | Each production entry is a batch or a "maintain" entry (losses replaced); batch by default. | confirmed |
| G4 | List order is funding priority. | proposed |
| G5 | Workers, supply and gas are automatic. | proposed |
| G6 | Expanding is a wheel order (an SCV takes the nearest free base), with a HUD prompt when the main base runs low. | confirmed |
| G7 | Three fixed squads: Escort (follows you), Alpha, Bravo (unassigned units default to Bravo, which guards the base). Each production entry names its squad. Squads may exceed 12 units; the director splits selects. | confirmed |
| G8 | The director runs on the player's own machine and emits ordinary StarCraft commands (lockstep and recordings unchanged; no need for the planner to be deterministic). | proposed |
| G9 | The enemy AI uses the same director (Phase 3's C5 becomes goals submitted by the AI). | proposed |
| G10 | Terran only at first (Protoss power fields and Zerg drones-into-buildings need their own placement). | proposed |
| G11 | Our own tech graph table, checked against OpenBW's `unit_can_build` / `unit_can_research` / `unit_can_upgrade` for every type. | proposed |
| S1 | Missions use StarCraft's own triggers, authored in StarEdit (option D). Over C, our own mission file: StarEdit is a visual editor, Use Map Settings maps are an existing library of single-hero missions, and the campaign needs the same engine. | confirmed |
| S2 | First-person extensions are `fp:` directives in trigger Comment actions (`fp: grant airstrike 2`). Maps stay valid in StarEdit and real StarCraft, and directives fire with their trigger. Comment's action number (believed 47) is to be verified. | proposed |
| S3 | Support calls are charges granted by the mission, with a short cooldown between uses. (Over cooldowns only, and points earned in play; points may come later as a directive.) | confirmed |
| S4 | First support set: Comsat scan, supply drop (stim or healing, by dropship), Wraith airstrike, all real simulated units or abilities. | proposed |
| S5 | The hero's kit comes from the map's tech and upgrade settings plus directives; Stim Packs are the Marine's own ability. Progression between missions comes later. | confirmed |
| S6 | Playing the original campaigns in first person is a goal (after spec-ops), with the Model A layer against the campaign AI. That needs an `aiscript.bin` interpreter (`campaign-ai`). | confirmed |
| P1 | The 1.16.1 executable is reference only. Behaviour learned from it is written up in specs as clean-room notes; decompiled code is never copied into the repo. Acceptance is differential: the same test map in real 1.16.1 under Wine and in our engine. | confirmed |
| P2 | Order of work: spec-ops first, then the multiplayer command layer, then the campaign (proposal.md roadmap). | confirmed |

## Risks / Trade-offs

- [The baseline encodes a bug as behaviour] → B1 cites tests, not hopes. Anything that looks wrong while writing is
  listed as a finding for a later change; it is not specified as correct, and not fixed here.
- [Specs drift from `docs/PLAN.md`] → After this change, `docs/PLAN.md` keeps the locked decisions and the history of
  done milestones. New work is tracked as OpenSpec changes, and the plan points to them.
- [Decompile use widens the licence problem] → P1, plus a `config.yaml` rule so every later change's design repeats
  the constraint.
- [Differential testing against 1.16.1 may need BWAPI-style injection to read state] → Decided in
  `trigger-engine-core`. Outcome-level comparisons (victory frame, units at locations) work without it.
- [Campaign maps may not be readable from the MPQs as expected] → Verified in `trigger-engine-core` (OpenBW has an
  MPQ reader, `data_loading.h:1164`). The spec-ops path does not depend on it.

### Findings while writing the specs

- **F1. The movement default is behind the plan.** `docs/PLAN.md` locked decision 5 says free movement is the `--fps`
  default and `--fps-order-move` keeps the order-driven mode. The code still defaults to order-driven movement:
  `--fps-move-shoot` turns free movement on, and `--fps-order-move` does not exist. That is M7, still `todo`. The
  `hero-movement` spec states the current behaviour. The `fp-feel` change (roadmap 1) changes it with a MODIFIED
  delta.
- **F2. Several requirements have no automated check.** The spec says so in each case (play check, golden views or
  untested): aim assist, the wave HUD, the 8 s wave gap and spawn spacing, start-check mismatch messages, the
  crash-flush of recordings, the free-movement shot rule for undetected units, `--map` and `--inspect`. The autotest's
  render time is printed but not enforced.
- **F3. A Jungle doodad sprite has no HD art.** The demo replay (Jungle tileset) reports image 651 (`5_6_Jungle`)
  "missing HD sprites (drawn as flat boxes)". Units are not affected. `world-rendering` therefore requires HD art for
  every unit, not every image. Doodad sprites belong to M4/M5.
- **F4. Two games on one computer share a recording name.** Host and joiner started in the same second with the same
  user name write the same `replays/<time>_<name>-vs-<name>.fpr`, so one recording overwrites the other (seen in the
  2026-11-01 baseline run: two games, one file). Players on separate computers are not affected.
- Baseline run (task 1.2, 2026-11-01, `main` at 07d31ff): `make test` 164 checks, 0 failures; window self-tests
  (replay, sandbox, FPS, inspect, host, joiner, watch) passed; `--autotest` passed, render 3.7 ms average, 7.4 ms max at 640x400.

## Migration Plan

Documentation only: no deployment. Rollback is reverting the commit.

## Open Questions

- Whether the classic install's `.mpq` campaign maps load in OpenBW as-is (deferred to `trigger-engine-core`; the
  baseline does not depend on it).
