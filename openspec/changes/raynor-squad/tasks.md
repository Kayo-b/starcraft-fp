## 1. The squad in missions

- [x] 1.1 `Squads::set_auto_join`; `mission_squad` (units in "FP Squad" join Alpha, following)
- [x] 1.2 Session: the mission's squad; the menu's Squad page (key 4; A-D); its size and order on the HUD and in the menu
- [x] 1.3 Stim Packs by `unit_can_use_tech` (a hero Marine needs no research)

## 2. Raynor's Raiders

- [x] 2.1 The mission in `fp_missions.h`, written by `tools/missions.cpp`

## 3. Tests

- [x] 3.1 `fp_trigtest`: Raynor stronger than a Marine; the squad of 5 + 1 follows; hold and attack; the crossing grants the airstrike; the waves hunt; Victory; Raynor's death
- [x] 3.2 Window self-test: the squad through the menu (4, C Move here at the crosshair, A Follow me), G stim, Victory; in `tools/playtests.sh`

## 4. Wrap-up

- [x] 4.1 make test, `tools/playtests.sh`, golden views
- [x] 4.2 README and docs/PLAN.md (row 7.4)
