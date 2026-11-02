## 1. Race perspective

- [x] 1.1 Support calls by race (eye, carrier, striker; titles, icons); the eye as a detector for 15 s; a drop restores shields
- [x] 1.2 Burrow (`kMsgBurrow`; held mover, no shots; come up once down); G and Z in every hero mode; `kProtocol` 12
- [x] 1.3 HUD: shields, BURROWED; help names the race's calls
- [x] 1.4 `Game::open_mission` keeps the map's races

## 2. Missions

- [x] 2.1 `squad_mission` from a description; Raynor's Raiders, Fenix's Vanguard, Hunter Killer

## 3. Tests

- [x] 3.1 `fp_fpstest`: burrow (undetected, no walking or shooting; up again, walking)
- [x] 3.2 `fp_trigtest`: the three squad missions played through; each race's scan and airstrike units
- [x] 3.3 Window self-test per race (calls, squad, G: stim / burrow / shields, Victory); in `tools/playtests.sh`
- [x] 3.4 The FPS self-test's far Zergling holds position (the order-mode run once showed a hit marker on a miss under load; 6 runs green since)

## 4. Wrap-up

- [x] 4.1 make test, `tools/playtests.sh`, golden views
- [x] 4.2 README and docs/PLAN.md (row 7.5; the Protoss and Zerg directors as the next row)
