## 1. Engine

- [x] 1.1 Scores: the eight types (OpenBW's unit and building scores, kills and razings from the kill table, custom), adjustments per type (hashed), Set Score
- [x] 1.2 Conditions: Command the Most / Least (and At), Most / Least Kills, Highest / Lowest Score, Most / Least Resources, Score (ties false)
- [x] 1.3 Modify Unit Hangar Count, Pause / Unpause Game accepted; Set Doodad State reported (found: OpenBW runs no traps or doors)
- [x] 1.4 The report: supported kinds updated; Run AI Script and Mission Briefing as the unsupported examples; `kProtocol` 13

## 2. Tests

- [x] 2.1 `fp_trigtest`: each new condition and action headless (a Carrier given four Interceptors that it launches; Set Doodad State reported), the unsupported example
- [x] 2.2 Parity maps: most-least, most-tie, most-at, resources-most, score, kills-score; in `fp_trigtest` (Victory) and `docs/PARITY.md` (not checked)
- [x] 2.3 `make test`, `tools/playtests.sh`

## 3. Wrap-up

- [x] 3.1 README (missions), `docs/PLAN.md` row 8
