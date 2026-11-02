## 1. Fixes

- [x] 1.1 `Game::hostile`; `Fps::is_enemy` and the shot message use it; HUD owner label and damage indicator too
- [x] 1.2 `Fps::weapon_for`: the weapon per target in range, aim and shot; one cooldown for both weapons; tuning both
- [x] 1.3 Behaviour: only hostile players sense and chase; a hunt ends on an alliance
- [x] 1.4 Airstrike targets: not hidden, invincible or undetected
- [x] 1.5 Recording setup and slots validated; `ActionWriter` overflow; stale hash records skipped
- [x] 1.6 `kProtocol` 10

## 2. Tests

- [x] 2.1 `fp_fpstest`: a third player's unit is a target; an ally's is not; a flyer with and without an air weapon
- [x] 2.2 `fp_trigtest`: an allied computer player's squad does not notice the hero
- [x] 2.3 `fp_gametest`: a recording naming slot 9 is refused

## 3. Play tests and wrap-up

- [x] 3.1 make test; every window self-test (replay, sandbox, FPS, inspect, director, skirmish, mission, host/join, watch)
- [x] 3.2 Golden views unchanged
- [x] 3.3 README and docs/PLAN.md (row 7.2)
