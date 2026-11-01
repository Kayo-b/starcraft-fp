# Tasks

## 1. Branch

- [x] 1.1 Create branch `fp-squads` off `main`; verify with `git branch --show-current`.

## 2. Squads and placement

- [x] 2.1 `src/fp_squads.h` (D1) and the director's entry squads and produced-unit callback; verify `fp_dirtest`: Marines listed for Alpha join Alpha, attack here reaches every member, 16 Marines all hold, Escort keeps up with a walking hero, Bravo defends the base, the selection is kept.
- [x] 2.2 `Director::place` (D3); verify `fp_dirtest`: a Bunker on a chosen tile goes up there; a Missile Turret without an Engineering Bay gets one first.

## 3. Wheel and skirmish

- [x] 3.1 `src/fp_wheel.h` (D2) and the wheel in `fp_play` with all branches, Produce count/maintain/squad, Research, Expand; missions keep their support ring; verify the mission self-test still passes.
- [x] 3.2 Placement mode drawing and input (D3).
- [x] 3.3 `--skirmish` (D4) and its self-test: hero and base, a squad order through two rings, Marines x6 for Alpha added through Produce, a Bunker placed, Expand ordered; verify it passes.

## 4. Docs and integration

- [x] 4.1 README (skirmish, squads, the wheel, placement), `docs/PLAN.md` roadmap row 6; verify the commands shown run.
- [x] 4.2 `make test`, every window self-test, `--autotest`, golden views; verify all pass and the golden views are unchanged.
- [ ] 4.3 Commit on `fp-squads`, merge to `main`; verify `git log main`.
