## 1. The AI by race

- [ ] 1.1 `fp_ai.h`: the build script per race (Terran unchanged; Protoss; Zerg), its steps at 0, 3, 7 and 9 minutes
- [ ] 1.2 `fp_play.cpp`: `--enemy` sets the skirmish AI's race (Terran when not given)

## 2. Tests

- [ ] 2.1 `fp_aitest`: a Protoss and a Zerg AI ten minutes against a passive player (steps built, a wave at the base)
- [ ] 2.2 The skirmish self-test checks the AI in its own race; `tools/playtests.sh`: a Protoss player against a Zerg AI
- [ ] 2.3 `make test`, `tools/playtests.sh`

## 3. Wrap-up

- [ ] 3.1 README, `docs/PLAN.md` row 7.10
