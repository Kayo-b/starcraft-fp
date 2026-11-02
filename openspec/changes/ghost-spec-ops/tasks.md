## 1. The Ghost class

- [x] 1.1 `Fps`: `ghost`, `can_cloak`, `cloaked`, energy; `kMsgCloak` (StarCraft's Personnel Cloaking on the hero)
- [x] 1.2 `Fps`: the scope (`kMsgScope`, hashed): damage, range, cooldown, top speed
- [x] 1.3 `fp_play`: G by class, Z, the zoom and finer turning, the scope mask, energy/CLOAKED/SCOPE on the HUD, help
- [x] 1.4 Behaviour: an undetected hero is neither seen nor heard; hunters need to see it
- [x] 1.5 Outpost Raid as the Ghost's mission; `kProtocol` 11

## 2. Tests

- [x] 2.1 `fp_fpstest`: cloak (energy, drain, a Marine cannot shoot it, a turret detects it), decloak; scope (×3 damage, ×2 cooldown, half speed)
- [x] 2.2 `fp_trigtest`: a cloaked hero not seen, its shot not heard, its victim alert; Outpost Raid with a Ghost
- [x] 2.3 Window self-test: the Ghost plan on Outpost Raid (in `tools/playtests.sh`); mission messages wrapped (screenshot)

## 3. Wrap-up

- [x] 3.1 make test, `tools/playtests.sh`, golden views
- [x] 3.2 README and docs/PLAN.md (row 7.3)
