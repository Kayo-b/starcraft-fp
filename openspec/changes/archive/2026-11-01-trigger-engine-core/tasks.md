# Tasks

## 1. Branch

- [x] 1.1 Create branch `fp-trigger-engine` off `main`; verify with `git branch --show-current`.

## 2. Scenario files

- [x] 2.1 Write `src/fp_chk.h`: read a map's scenario (from `.scm`/`.scx` via OpenBW's MPQ reader), list and replace sections, build OWNR/SIDE/FORC/MRGN/STR/UNIT/TRIG from a small description (players, locations, strings, units, triggers), write raw CHK and a one-file MPQ; verify with `fp_trigtest`'s first checks: a rebuilt Bottleneck loads through `load_map_data` and, written as `.scm`, through `load_map_file`, with the units and locations put in.

## 3. Mission setup and engine

- [x] 3.1 Add `Game::open_mission` (D4), the after-frame hook and a combined state hash; verify a mission map loads with player 1 human, player 8 computer, both players' units present (`fp_trigtest`).
- [x] 3.2 Write `src/fp_mission.h`: the trigger loop (D1), timers and waits, the conditions and actions in the spec, unsupported ones reported (D2); verify `fp_trigtest` checks for the loop order, computer-player triggers, preserve, wait, each condition and the create/order/remove/kill actions.
- [x] 3.3 Death and kill counts (D3) and Set Deaths; verify `fp_trigtest`: a kill by player 1 counts for both players, a removed unit counts for no one.
- [x] 3.4 Messages, objectives, countdown timer state for the HUD (D7); verify `fp_trigtest` reads the text a trigger displayed with the control codes removed.
- [x] 3.5 Hash the engine's state; verify two runs of a parity map agree frame by frame.

## 4. The mission in first person

- [x] 4.1 `Fps` mission mode (D5): the hero rule, no waves or respawn, per-hero tuning without changing weapon data; verify `fp_trigtest` (the "FP Hero" location wins, a map with no armed unit is refused, the hero's range is twice the Gauss Rifle's while an enemy Marine's is unchanged).
- [x] 4.2 `fp_play --mission`: setup, HUD messages, objectives panel (O), countdown timer, the end states and R; add a mission window self-test plan on a generated demo mission (message shown, objectives shown, victory after the scripted goal, restart); verify it passes.

## 5. Parity maps

- [x] 5.1 Build the parity set (one map per supported condition plus wait, preserve, order, create, remove-not-death, kill credit, computer-player triggers, elapsed time, countdown) in `fp_trigtest`; verify every map ends in Victory in our engine.
- [x] 5.2 `tools/parity_maps` writes the set as `.scm` into a given folder (default the 1.16.1 install's `Maps/fp-parity/`); write `docs/PARITY.md` with the procedure and a results table marked "not checked"; verify the files are written and load back through `load_map_file`.

## 6. Docs and integration

- [x] 6.1 README (mission mode, parity maps), `docs/PLAN.md` (roadmap row 2); verify the commands shown run.
- [x] 6.2 `make test` (now with `fp_trigtest`), every window self-test including the mission one, `--autotest`, golden views; verify all pass and the golden views are unchanged.
- [x] 6.3 Commit on `fp-trigger-engine`, merge to `main`; verify `git log main`.

## Workflow follow-up

- Archive with `/opsx:archive`. Ask the user to play the parity maps in 1.16.1 and fill `docs/PARITY.md`.
