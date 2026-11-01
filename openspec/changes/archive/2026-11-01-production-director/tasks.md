# Tasks

## 1. Branch

- [x] 1.1 Create branch `fp-director` off `main`; verify with `git branch --show-current`.

## 2. Tech graph and commands

- [x] 2.1 `Game::research`/`upgrade` commands and `src/fp_techtree.h` (D1); verify `fp_dirtest`: every unit, research and upgrade in the table agrees with OpenBW with all requirements present and with each missing.

## 3. The director

- [x] 3.1 `src/fp_director.h`: list, modes, priority, tick (D2, D3, D6), selection kept (D7); verify `fp_dirtest`: batch finishes and leaves, maintain replaces a loss, Marines before Firebats, selection restored.
- [x] 3.2 Placement (D4) and the tech path built; verify `fp_dirtest`: Siege Tanks and Siege Mode from a bare base within 12 minutes; five buildings apart and away from minerals.
- [x] 3.3 Economy; verify `fp_dirtest`: six minutes from the melee start give 16+ SCVs and under 20 s supply blocked.
- [x] 3.4 Expansion (D5); verify `fp_dirtest`: a second Command Center more than 600 px from the main.

## 4. In the game

- [x] 4.1 `fp_play`: `--director`, `--produce`, the production panel, the expand prompt; a director in a multiplayer game; verify the sandbox self-test with `--director --produce marine:2` sees two Marines, and `fp_nettest` still passes.

## 5. Docs and integration

- [x] 5.1 README, `docs/PLAN.md` (roadmap row 5); verify the commands shown run.
- [x] 5.2 `make test` (with `fp_dirtest`), every window self-test, `--autotest`, golden views; verify all pass and the golden views are unchanged.
- [x] 5.3 Commit on `fp-director`, merge to `main`; verify `git log main`.
