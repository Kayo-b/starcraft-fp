## 1. The AI by race

- [x] 1.1 `fp_ai.h`: the build script per race (Terran unchanged; Protoss; Zerg), its steps at 0, 3, 7 and 9 minutes
- [x] 1.2 `fp_play.cpp`: `--enemy` sets the skirmish AI's race (Terran when not given)
- [x] 1.3 Found: the director's research and upgrade gas (a gas building; short of gas holds only the gas), squads without larvae, eggs, cocoons and Overlords (a member that becomes a worker or building leaves), building morphs under way seen

## 2. Tests

- [x] 2.1 `fp_aitest`: a Protoss and a Zerg AI ten minutes against a passive player that cannot lose (steps built, a wave at the base)
- [x] 2.2 The skirmish self-test checks the AI in its own race; `tools/playtests.sh`: a Protoss player against a Zerg AI
- [x] 2.3 `make test`, `tools/playtests.sh`

## 3. Wrap-up

- [x] 3.1 README, `docs/PLAN.md` row 7.10
