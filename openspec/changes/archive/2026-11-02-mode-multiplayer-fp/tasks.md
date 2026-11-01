# Tasks

## 1. Branch

- [x] 1.1 Create branch `fp-multiplayer-fp` off `main`; verify with `git branch --show-current`.

## 2. Acting as a player

- [x] 2.1 `Game`'s commands as a player and per-player supply (D1); `Director` and `Squads` act for their player; verify `fp_dirtest` still passes unchanged.

## 3. The AI

- [x] 3.1 `src/fp_ai.h` (D2, D4), `Fps::set_free`; `src/fp_aitest.cpp`: by 10 minutes Barracks, eight Marines, an Academy and a Factory; a wave within 600 px of the player's base on normal; the player's selection untouched; two runs agree; verify it passes and is in `make test`.

## 4. In the game

- [x] 4.1 `--skirmish` with the AI, `--ai`; multiplayer defaults and `--no-director` (D3); verify the skirmish self-test checks the AI is building, the multiplayer self-test checks each player's director and squads, and `fp_nettest` passes.

## 5. Docs and integration

- [x] 5.1 README (multiplayer and skirmish as played now, the AI), `docs/PLAN.md` (roadmap row 7: multiplayer playable); verify the commands shown run.
- [x] 5.2 `make test`, every window self-test, `--autotest`, golden views; verify all pass and the golden views are unchanged.
- [x] 5.3 Commit on `fp-multiplayer-fp`, merge to `main`; verify `git log main`.
