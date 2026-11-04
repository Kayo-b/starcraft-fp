## 1. Tech tables

- [x] 1.1 `fp_techtree.h`: Protoss and Zerg tables (`table(race)`), `needs_l3`, `satisfies` (Lair/Hive, Greater Spire), lookups across races, producer kinds (placed, larva, unit morph, building morph)
- [x] 1.2 `fp_dirtest`: each race's table against OpenBW (all possible with every building; without each requirement, its dependents impossible), levels 2 and 3

## 2. Commands and the director

- [x] 2.1 `Game`: morph (35), building morph (53), train fighter (39), and their `_as` forms
- [x] 2.2 `Director::Kit` per race: worker, town halls, gas building, supply, build order; workers trained or morphed; supply built or morphed
- [x] 2.3 Protoss power: Pylon first, another when no powered site; Zerg creep sites, larva production, another Hatchery when larvae run out
- [x] 2.4 Morphs: Lair, Hive, Greater Spire, Lurker, Guardian, Devourer; Carrier Interceptors and Reaver Scarabs kept full
- [x] 2.5 Placements by hand: Photon Cannon / Shield Battery (a Pylon first if unpowered), Sunken / Spore Colony (a Creep Colony, then morphed); expansion with the race's town hall

## 3. Menu and setup

- [x] 3.1 The command menu by race: Produce, Research, Upgrades, Build, Expand icons, Squads icons
- [x] 3.2 `fp_play.cpp`: the "Terran only" gate removed; the skirmish's player plays `--race`

## 4. Tests

- [x] 4.1 `fp_dirtest`: Protoss and Zerg economy (six minutes), Dragoons and Singularity Charge, a Lurker, Zerglings, a Carrier armed, a Photon Cannon and a Sunken Colony by hand
- [x] 4.2 Skirmish window self-test per race (`--race protoss`, `--race zerg`): the race's Produce page, an entry produced; in `tools/playtests.sh`
- [x] 4.3 `make test`, `tools/playtests.sh`, golden views

## 5. Wrap-up

- [x] 5.1 README, `docs/PLAN.md` (7.6 done, 7.10 AI of each race), the user's play check owed
