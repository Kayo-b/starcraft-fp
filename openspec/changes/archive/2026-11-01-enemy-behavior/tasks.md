# Tasks

## 1. Branch

- [x] 1.1 Create branch `fp-enemy-behavior` off `main`; verify with `git branch --show-current`.

## 2. Behaviour

- [x] 2.1 `src/fp_behavior.h` (D1-D4): posts, senses, alarm, orders, returning, state hash; ticked in missions; verify `fp_trigtest`: calm squad stays, seen, heard, from below, squad alerted while a far post stays calm, return after lost contact, patrol resumes.
- [x] 2.2 `hunt` and `hold` directives (D5); verify `fp_trigtest`: hunted units head for the hero, held units stay at their posts while alert, an unknown location is reported.
- [x] 2.3 Determinism and `kProtocol` 8; verify two runs of a behaviour scenario agree on every frame.

## 3. Missions

- [x] 3.1 `src/fp_missions.h`: Outpost Raid and the demo (moved), `tools/missions.cpp`, Makefile; verify `build/missions` writes both and `fp_trigtest` loads both with every defined unit present.
- [x] 3.2 Outpost Raid playthrough in `fp_trigtest`: ridge (airstrike granted, message), evac too early (no victory), turret destroyed (drop granted, hero healed, hunt), evac (Victory); a run where the hero dies fails.

## 4. In first person

- [x] 4.1 `fp_play`: behaviour in missions, the DETECTED indicator; the mission self-test checks UNDETECTED at the start and DETECTED after the hero shows itself; verify it passes on the demo mission.

## 5. Docs and integration

- [x] 5.1 README (enemy behaviour, directives, missions), `docs/PLAN.md` (roadmap row 4: single player playable); verify the README's commands run.
- [x] 5.2 `make test`, every window self-test, `--autotest`, golden views; verify all pass and the golden views are unchanged.
- [x] 5.3 Commit on `fp-enemy-behavior`, merge to `main`; verify `git log main`.

## Workflow follow-up

- Archive with `/opsx:archive`. Ask the user to play Outpost Raid (feel, difficulty, the alarm).
