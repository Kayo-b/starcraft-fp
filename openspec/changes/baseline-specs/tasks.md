# Tasks

## 1. Branch and baseline run

- [x] 1.1 Create branch `fp-specs-baseline` off `main`; verify with `git branch --show-current`.
- [x] 1.2 Run `make test DATA_DIR=... MAP=".../(2)Bottleneck.scm" MOD_DIR=...` and the window self-tests (`SDL_AUDIODRIVER=dummy`: `fp_play --game MAP --fps --weapons MOD_DIR --selftest-input`, `--game MAP --selftest-input`, `--replay` default with `--selftest-input`, a multiplayer `--selftest-input` and its `--watch` playback, `--autotest`) on `main`'s code; verify every test passes. Record any failure in design.md's findings: the specs cite these tests as evidence, so a red test means the spec it backs is not yet true.

## 2. Check the specs against their evidence

- [x] 2.1 For every requirement in `specs/world-rendering`, `fog-of-war` and `topdown-view`, find the cited assertion in the named test (`fp_terraintest`, `fp_fpstest`, `fp_fogtest`, `fp_topdowntest`, the window self-tests) by its check text; correct the citation or mark the requirement "play check" / "untested" where none exists. Verify: each "Verified by" names a check that exists in that file.
- [x] 2.2 Do the same for `hero-movement`, `fp-combat` and `fp-wave-mode` (`fp_fpstest`, `fp_nettest`, the FPS self-test). Check the stated numbers against the code: 192 px/s, 2000 px/s², 4.5% aim assist, 420-760 px, 72 px, 8 s, and the wave formulas. Verify: each number matches its source line, and each citation exists.
- [x] 2.3 Do the same for `multiplayer-lockstep`, `game-recording` and `viewer-modes` (`fp_nettest`, `fp_gametest`, the multiplayer, recording, replay and sandbox self-tests). Check the latency formula, the waiting-indicator thresholds and the 240-frame flush against the code. Verify: as in 2.1.
- [x] 2.4 Re-run `openspec validate baseline-specs --strict` after the corrections; verify it reports the change valid.

## 3. Project constraints in OpenSpec config

- [x] 3.1 Add a `context` to `openspec/config.yaml` with constraints an agent cannot read from the code: Blizzard data, SC Evo models and anything extracted are local use only and never committed; the 1.16.1 executable is reference only, and decompiled code never enters the repo (clean-room behaviour notes in specs, P1); OpenBW is the simulation authority; one branch per change off `main`, nothing pushed unless asked; pushed features get a blog post (PLAN locked decision 8); feel needs a person's play check. Verify: `openspec instructions proposal --change baseline-specs --json` returns the context, and the YAML parses.
- [x] 3.2 Add `rules` to `openspec/config.yaml`: `specs`: each requirement names the test that verifies it, or says "play check" or "untested"; `design`: changes touching game data, models or the 1.16.1 reference restate the licence constraint; `tasks`: each change ends with `make test`, the window self-tests, golden views reviewed and README / `docs/PLAN.md` updated. Verify: `openspec instructions specs --change baseline-specs --json` shows the specs rule.

## 4. Roadmap into docs/PLAN.md

- [x] 4.1 Replace `docs/PLAN.md`'s "Phase 3 — commander mode" sketch (C1-C6) with the roadmap from proposal.md: changes 1-9 with one line each, a pointer to `openspec/changes/` and to this change's design for decisions G1-G11, S1-S6, P1-P2. Note under the plan's title that new work is tracked as OpenSpec changes, and that the milestone log stays as history. Verify: no C1-C6 entries remain, and the roadmap table lists all nine changes.
- [x] 4.2 Update locked decision 6 (`--commander` as a separate mode) to point at G1-G11 instead. Add finding F1 to M7's entry (the free-movement default is not built yet). Verify: decision 6 references the design, and M7 mentions F1.

## 5. Memory

- [x] 5.1 Update the `starcraft-fp-process` memory: work now goes through OpenSpec changes (`/opsx:propose`, then `/opsx:apply`, then `/opsx:archive`), one branch per change. Record the order chosen on 2026-11-01 (spec-ops, then the multiplayer command layer, then the campaign) in place of "commander mode last". Add a project memory for the game direction pointing at this change's design. Verify: `MEMORY.md` lists both, and no memory still says commander mode is a `--commander` mode.

## 6. Integration

- [ ] 6.1 Commit the change on `fp-specs-baseline` and merge to `main` (no push); verify `git log main` shows the merge, and `make test` still builds (no source touched).

## Workflow follow-up

- Archive the change with `/opsx:archive` after review. This creates the nine main specs under `openspec/specs/`; verify `openspec list --specs` shows them.
- Start roadmap change 1 (`fp-feel`) with `/opsx:propose`. Its `hero-movement` delta resolves F1.
